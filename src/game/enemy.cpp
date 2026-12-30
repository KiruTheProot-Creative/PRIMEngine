// enemy.cpp : see enemy.h. The clips' numbers are Lorey's skeleton v2 notes: model pixels, 24 frames a second.
#include "enemy.h"
#include "combat.h"
#include "game.h"
#include "../core/vfs.h"
#include "../core/json.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>

namespace mc {

static const double WALK = 12, RUN = 42.4, GUARD = 12, SIDE = 10, F = 1 / 24.0;

const char* enemySoundName(int s) { static const char* n[] = { "Notices him", "A step", "Swings", "A heavy blow lands", "Is hit", "On his knee", "Falls apart", "Rises", "Shoves his skull back", "Vanishes in smoke", "Comes back elsewhere", "Dodges", "Burns away", "Howls", "Catches a blow", "His guard breaks" }; return s >= 0 && s < EnemyDef::SOUNDS ? n[s] : ""; }
static double lenOf(const MeshModel& m, const std::string& c) { int k = m.findClip(c); return k < 0 ? 0 : std::max(0.02, (double)m.clips[k].length); }
static bool has(const MeshModel& m, const std::string& c) { return m.findClip(c) >= 0; }
static bool bony(const std::string& prefix) { return prefix.rfind("skel", 0) == 0; }   // (skel_, skelshield_, skelgreat_: one skeleton, three ways to fight)

bool EnemyMoves::load(const std::string& text) {
    *this = EnemyMoves{}; if (text.find("\"forward_px\"") == std::string::npos) return false; Json j; if (!parseJson(text, j) || !j.has("forward_px")) return false;
    auto table = [](const Json& o, std::map<std::string, std::vector<float>>& to) { for (const auto& kv : o.o) { std::vector<float>& v = to[kv.first]; for (const Json& x : kv.second.a) v.push_back((float)x.num()); if (v.empty()) to.erase(kv.first); } };
    auto curveOf = [](const Json& a, std::vector<std::pair<float, float>>& to) { for (const Json& p : a.a) if (p.size() >= 2) to.push_back({ (float)p[0].num(), (float)p[1].num() }); };
    table(j["forward_px"], ahead); table(j["right_px"], side); for (const auto& kv : j["loop_speed_px_s"].o) speed[kv.first] = (float)kv.second.num();
    for (const auto& kv : j["strikes"].o) if (const Json& b = kv.second["blade_ahead_frames"]; b.size() >= 2) blade[kv.first] = { (float)b[0].num(), (float)b[1].num() };
    if (const Json& g = j["sword"]["grip_point"]; g.size() >= 3) { hasGrip = true; grip = { g[0].num(), g[1].num(), g[2].num() }; }
    curveOf(j["defeat"]["glow"], glow); curveOf(j["defeat"]["burnt_away"], burnt);
    if (ahead.empty()) return false; const std::string& c = ahead.begin()->first; const size_t u = c.find('_'); prefix = u == std::string::npos ? "" : c.substr(0, u + 1); return !prefix.empty();
}
double EnemyMoves::at(const std::vector<float>& t, double f) { if (t.empty()) return 0; f = std::clamp(f, 0.0, (double)t.size() - 1); const size_t i = std::min(t.size() - 1, (size_t)f), k = std::min(t.size() - 1, i + 1); return t[i] + (t[k] - t[i]) * (f - i); }
float EnemyMoves::curve(const std::vector<std::pair<float, float>>& c, double f) {
    if (c.empty()) return 0; if (f <= c[0].first) return c[0].second;
    for (size_t i = 1; i < c.size(); i++) if (f <= c[i].first) { const double w = std::max(1e-6f, c[i].first - c[i - 1].first); return (float)(c[i - 1].second + (c[i].second - c[i - 1].second) * (f - c[i - 1].first) / w); }
    return c.back().second;
}
double EnemyMoves::gone(const std::map<std::string, std::vector<float>>& t, const std::string& clip, double a, double b) const { auto it = t.find(clip); return it == t.end() ? 0 : at(it->second, b / F) - at(it->second, a / F); }

std::vector<std::string> enemyPieces(const MeshModel& m, const EnemyDef& d, const EnemyAttack& a) {
    const std::string b = d.prefix + a.clip; std::vector<std::string> v;
    if (has(m, b + "_windup")) v = { b + "_windup", b + "_strike", b + "_recover" };
    else for (int k = 1; k < 9; k++) { const std::string q = b + "_" + std::to_string(k); if (!has(m, q + "_windup")) break; v.push_back(q + "_windup"); v.push_back(q + "_strike"); if (!has(m, b + "_" + std::to_string(k + 1) + "_windup")) v.push_back(q + "_recover"); }
    for (const std::string& c : v) if (!has(m, c)) return {};
    return v;
}
bool looksLikeEnemy(const MeshModel& m, std::string* prefix) {
    for (const AnimClip& c : m.clips) {
        const std::string e = "guard"; if (c.name.size() <= e.size() || c.name.compare(c.name.size() - e.size(), e.size(), e)) continue;
        const std::string p = c.name.substr(0, c.name.size() - e.size()); if (!has(m, p + "idle") || !has(m, p + "run") || !has(m, p + "collapse")) continue;
        if (prefix) *prefix = p; return true;
    }
    return false;
}
static const float SKEL_SIZE = 1.276f, SKEL_SPEED = 0.8f;   // the skeleton: 2.5 blocks to the hero's 1.8 (the developer's; his finishers are made for it), still a little slower than the hero jogs
EnemyDef enemyFromModel(const MeshModel& m, const std::string& name) {
    EnemyDef d; d.name = name; d.model = m.name; looksLikeEnemy(m, &d.prefix);
    d.blood = !bony(d.prefix); if (bony(d.prefix)) { d.size = SKEL_SIZE; d.speed = SKEL_SPEED; }
    const bool shield = d.prefix == "skelshield_", great = d.prefix == "skelgreat_", wolf = d.prefix == "wolf_";   // (Lorey's numbers, 2026-12-29)
    if (shield) { d.health = 80; d.poise = 110; d.lumen = 14; } if (great) { d.health = 110; d.poise = 150; d.lumen = 20; d.pause0 = 0.8f; d.pause1 = 1.9f; }
    if (wolf) { const bool bone = has(m, "wolf_rise"); d.size = 1.25f; d.health = bone ? 40.f : 45.f; d.poise = 60; d.lumen = bone ? 7 : 5; d.kneel = 2.2f; d.sight = 18; d.hearing = 7; d.lose = 34; d.pause0 = 0.6f; d.pause1 = 1.8f; d.atOnce = 2; d.call = 16; d.blood = !bone; d.eyes = bone; d.howls = !bone; }
    if (d.prefix == "lord_") { d.boss = true; d.eyes = false; d.size = 1.3f; d.health = 2500; d.poise = 250; d.lumen = 750; d.kneel = 3.2f; d.sight = 18; d.hearing = 8; d.lose = 80; d.pause0 = 0.4f; d.pause1 = 1.2f; d.atOnce = 1; d.call = 0; }   // (the first boss)
    std::vector<std::string> names;
    for (const AnimClip& c : m.clips) {
        const std::string e = "_windup"; if (c.name.rfind(d.prefix, 0) != 0 || c.name.size() <= d.prefix.size() + e.size() || c.name.compare(c.name.size() - e.size(), e.size(), e)) continue;
        std::string n = c.name.substr(d.prefix.size(), c.name.size() - d.prefix.size() - e.size());
        if (n.size() > 2 && n[n.size() - 2] == '_' && n.back() >= '1' && n.back() <= '9') n.resize(n.size() - 2);
        if (std::find(names.begin(), names.end(), n) == names.end()) names.push_back(n);
    }
    for (const std::string& n : names) {
        EnemyAttack a; a.clip = n;
        if (n == "slash") { a.damage = 14; a.from = 3; a.to = 5; a.weight = 3; }
        else if (n == "double") { a.damage = 12; a.from = 3; a.to = 5; a.from2 = 2; a.to2 = 5; a.weight = 2; }
        else if (n == "slam") { a.damage = 26; a.nearPx = 16; a.farPx = 46; a.weight = 1.2f; a.heavy = true; }
        else if (n == "thrust") { a.damage = 17; a.nearPx = 23; a.farPx = 52; a.weight = 1.6f; }
        else if (n == "crush") { a.damage = 24; a.later = 36; a.nearPx = 14; a.farPx = 44; a.weight = 2; a.heavy = true; }
        else if (n == "reap") { a.damage = 18; a.later = 22; a.nearPx = 14; a.farPx = 42; a.weight = 2; }
        else if (n == "ram") { a.damage = 20; a.later = 26; a.nearPx = 20; a.farPx = 62; a.weight = 1.4f; a.from = 3; a.to = 8; a.body = "l_shoulder"; }
        auto set = [&](float dmg, float later, float lo, float hi, int f0, int f1, int g0, int g1, float w) { a.damage = dmg; a.later = later; a.nearPx = lo; a.farPx = hi; a.from = f0; a.to = f1; a.from2 = g0; a.to2 = g1; a.weight = w; };
        if (shield) { if (n == "slash") set(13, 0, 17, 44, 3, 5, 2, 5, 3); else if (n == "double") set(11, 0, 17, 44, 3, 5, 2, 5, 2); else if (n == "thrust") set(16, 0, 28, 52, 2, 5, 2, 5, 1.6f); else if (n == "bash") { set(8, 0, 12, 26, 2, 4, 2, 4, 3); a.feel = 3; a.body = "r_lower_arm"; } }
        if (great) { if (n == "sweep") set(24, 0, 19, 44, 3, 5, 3, 5, 2.5f); else if (n == "slam") { set(38, 0, 18, 51, 2, 6, 2, 6, 1.5f); a.heavy = true; } else if (n == "reap") set(20, 24, 19, 48, 3, 5, 3, 6, 2); }
        if (wolf) { if (n == "bite") set(12, 0, 12, 30, 3, 5, 3, 5, 3); else if (n == "snap") set(8, 0, 8, 22, 2, 4, 2, 4, 2); else if (n == "leap") set(18, 0, 34, 56, 4, 9, 4, 9, 1.5f); a.body = "head+jaw"; a.bodyAll = true; }
        if (!enemyPieces(m, d, a).empty()) d.attacks.push_back(a);
    }
    return d;
}
const char* EnemyDef::problem(const MeshModel* m) const {
    if (!m) return "no model"; if (!has(*m, prefix + "idle") || !has(*m, prefix + "run") || !has(*m, prefix + "guard")) return "the model has no idle, run and guard clips with this prefix";
    bool any = false; for (const EnemyAttack& a : attacks) any |= !enemyPieces(*m, *this, a).empty(); return any ? "" : "no attack whose clips are all there";
}

// ---- the book
const EnemyDef* EnemyBook::find(const std::string& id) const { for (auto* v : { &list, &extra }) for (const EnemyDef& e : *v) if (e.id == id) return &e; return nullptr; }
EnemyDef* EnemyBook::find(const std::string& id) { return const_cast<EnemyDef*>(static_cast<const EnemyBook*>(this)->find(id)); }
std::string EnemyBook::freeId(const std::string& name) const {
    std::string b; for (char c : name) b += (c >= 'A' && c <= 'Z') ? (char)(c + 32) : (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : '_'; if (b.empty()) b = "enemy";
    for (int k = 1;; k++) { std::string s = k == 1 ? b : b + "_" + std::to_string(k); if (!find(s)) return s; }
}
static std::string tok(const std::string& s) { return s.empty() ? "-" : escText(s); }
static std::string untok(const std::string& s) { return s == "-" ? std::string() : unescText(s); }
bool EnemyBook::save(const std::string& path) const {
    SafeOut f(path); if (!f) return false; f << "enemies 2\n" << shifter;
    for (const EnemyDef& e : list) {
        f << "enemy " << tok(e.id) << "\n name " << tok(e.name) << "\n model " << tok(e.model) << "\n prefix " << tok(e.prefix) << "\n weapon " << tok(e.weapon) << "\n body " << e.size << " " << e.health << " " << e.poise << " " << e.openDamage << " " << e.lumen << " " << e.rises
          << "\n mind " << e.sight << " " << e.hearing << " " << e.lose << " " << e.speed << " " << e.pause0 << " " << e.pause1 << "\n knee " << e.kneel << "\n blood " << (e.blood ? 1 : 0) << (e.boss ? "\n boss 1" : "") << "\n group " << e.atOnce << " " << e.call << "\n eyes " << (e.eyes ? 1 : 0) << " " << e.eyeColor << "\n";
        for (const EnemyAttack& a : e.attacks) f << " attack " << tok(a.clip) << " " << a.damage << " " << a.nearPx << " " << a.farPx << " " << a.from << " " << a.to << " " << a.from2 << " " << a.to2 << " " << a.weight << " " << (a.heavy ? 1 : 0) << "\n" << (a.later > 0 || !a.body.empty() ? " attackmore " + std::to_string(a.later) + " " + tok(a.body) + "\n" : std::string()) << (a.bodyAll || a.feel != 1 ? " attackplus " + std::to_string((int)a.bodyAll) + " " + std::to_string(a.feel) + "\n" : std::string());
        if (!e.codex.empty()) f << " codex " << tok(e.codex) << "\n"; if (!e.shield.empty()) f << " shield " << tok(e.shield) << "\n"; for (const std::string& u : e.furs) if (!u.empty()) f << " fur " << tok(u) << "\n"; if (e.howls) f << " howls 1\n"; if (!e.cape.empty()) f << " cape " << tok(e.cape) << "\n"; if (!e.leaves.empty()) f << " leaves " << tok(e.leaves) << "\n";
        if (!e.talkMusic.empty()) f << " talkmusic " << escText(soundUseText(e.talkMusic)) << "\n";
        if (!e.music.empty()) f << " music " << escText(soundUseText(e.music)) << "\n";
        for (int k = 0; k < EnemyDef::SOUNDS; k++) for (const SoundUse& u : e.sounds[k].sounds) if (!u.empty()) f << " sound " << k << " " << escText(soundUseText(u)) << "\n";   // (a line each)
        f << "end\n";
    }
    return f.done();
}
bool EnemyBook::load(const std::string& path) {
    list.clear(); shifter.clear(); VIn f(path); if (!f) return true; std::string line; EnemyDef* e = nullptr; int version = 1;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream l(line); std::string k, a; l >> k;
        if (k.rfind("shifter", 0) == 0) { shifter += line + "\n"; continue; }
        if (k == "enemies") { l >> version; continue; }
        if (k == "enemy") { l >> a; list.push_back(EnemyDef{}); e = &list.back(); e->id = untok(a); continue; }
        if (k == "end") { e = nullptr; continue; } if (!e) continue;
        if (k == "name") { l >> a; e->name = untok(a); } else if (k == "model") { l >> a; e->model = untok(a); } else if (k == "prefix") { l >> a; e->prefix = untok(a); e->blood = !bony(e->prefix); } else if (k == "weapon") { l >> a; e->weapon = untok(a); }
        else if (k == "body") l >> e->size >> e->health >> e->poise >> e->openDamage >> e->lumen >> e->rises;
        else if (k == "mind") l >> e->sight >> e->hearing >> e->lose >> e->speed >> e->pause0 >> e->pause1;
        else if (k == "blood") { int on = 0; l >> on; e->blood = on != 0; }
        else if (k == "boss") { int on = 0; l >> on; e->boss = on != 0; }
        else if (k == "knee") l >> e->kneel;
        else if (k == "group") l >> e->atOnce >> e->call;
        else if (k == "eyes") { int on = 1; l >> on >> e->eyeColor; e->eyes = on != 0; }
        else if (k == "attack") { EnemyAttack t; int hv = 0; if (l >> a >> t.damage >> t.nearPx >> t.farPx >> t.from >> t.to >> t.from2 >> t.to2 >> t.weight >> hv) { t.clip = untok(a); t.heavy = hv != 0; e->attacks.push_back(t); } }
        else if (k == "attackmore") { float v = 0; if (l >> v >> a && !e->attacks.empty()) { e->attacks.back().later = v; e->attacks.back().body = untok(a); } }
        else if (k == "attackplus") { int all = 0; float v = 1; if (l >> all >> v && !e->attacks.empty()) { e->attacks.back().bodyAll = all != 0; e->attacks.back().feel = std::clamp(v, 0.f, 20.f); } }
        else if (k == "shield") { l >> a; e->shield = untok(a); } else if (k == "fur") { l >> a; if (!untok(a).empty()) e->furs.push_back(untok(a)); } else if (k == "howls") { int on = 0; l >> on; e->howls = on != 0; }
        else if (k == "codex") { l >> a; e->codex = untok(a); }
        else if (k == "cape") { l >> a; e->cape = untok(a); } else if (k == "leaves") { l >> a; e->leaves = untok(a); }
        else if (k == "talkmusic") { SoundUse u; if (l >> a && soundUseFrom(unescText(a), u)) e->talkMusic = u; }
        else if (k == "music") { SoundUse u; if (l >> a && soundUseFrom(unescText(a), u)) e->music = u; }
        else if (k == "sound") { int i = -1; if (l >> i >> a && i >= 0 && i < EnemyDef::SOUNDS) { SoundUse u; if (soundUseFrom(unescText(a), u)) e->sounds[i].sounds.push_back(u); } }
    }
    for (EnemyDef& q : list) { q.size = std::clamp(q.size, 0.3f, 4.f); q.health = std::max(1.f, q.health); q.poise = std::max(1.f, q.poise); q.speed = std::clamp(q.speed, 0.2f, 4.f); q.rises = std::clamp(q.rises, 0, 9); q.atOnce = std::clamp(q.atOnce, 1, 9); q.kneel = std::clamp(q.kneel, 0.f, 30.f); if (version < 2 && q.prefix == "skel_" && q.size == 1) { q.size = SKEL_SIZE; if (q.speed == 1) q.speed = SKEL_SPEED; } q.call = std::clamp(q.call, 0.f, 60.f); }
    return true;
}

// ---- thinking
static void go(EnemyRun& r, EnemyState s) { r.st = s; r.t = 0; r.active = false; if (s != EnemyState::Attack) { r.atk = -1; r.part = r.piece = 0; } }
static void play(EnemyRun& r, const std::string& c, bool again = false) { if (r.clip != c || again) { r.clip = c; r.ct = 0; r.cut = true; } }
static bool passed(double was, double now, double frame) { return was < frame * F && now >= frame * F; }

void enemyStart(const EnemyDef& d, EnemyRun& r, bool heap, bool dead, uint32_t seed) {
    const float tough = r.tough, firm = r.firm; r = EnemyRun{}; r.tough = tough; r.firm = firm; r.rng = seed * 2654435761u | 1; r.hp = enemyHealth(d, r); r.risesLeft = d.rises; r.set = true; r.heap = heap; r.dead = dead; r.fidget = 4 + r.rnd() * 12; r.howlT = 12 + seed * 37 % 50;
    if (heap || dead) { r.st = EnemyState::Pile; r.eyes = 0; r.clip = d.prefix + "pile"; r.ct = r.rnd() * 3; } else { r.clip = d.prefix + "idle"; r.ct = r.rnd() * 3; }
    if (dead) r.hp = 0;
}

static int pickAttack(const EnemyDef& d, const MeshModel& m, EnemyRun& r, double px, bool any) {   // one whose blade reaches him from here (any: whichever, to walk up for)
    if (d.inOrder) {   // (the next one that is there)
        const int n = (int)d.attacks.size(); for (int k = 0; k < n; k++) { const int i = (r.order + k) % n; const EnemyAttack& a = d.attacks[i]; if (enemyPieces(m, d, a).empty()) continue; return any || px <= a.nearPx + (a.farPx - a.nearPx) * 0.62 ? i : -1; }
        return -1;
    }
    double sum = 0; std::vector<double> w(d.attacks.size(), 0);
    for (size_t i = 0; i < d.attacks.size(); i++) { const EnemyAttack& a = d.attacks[i]; if ((any || (px <= a.nearPx + (a.farPx - a.nearPx) * 0.62 && px >= a.nearPx - 8)) && !enemyPieces(m, d, a).empty()) sum += w[i] = std::max(0.f, a.weight); }
    double q = r.rnd() * sum; for (size_t i = 0; i < w.size(); i++) if (w[i] > 0 && (q -= w[i]) <= 0) return (int)i;
    return -1;
}

double enemyRing(const EnemyDef& d, double pxb) { double reach = 30; for (const EnemyAttack& a : d.attacks) reach = std::max(reach, (double)a.farPx); return reach * pxb + 0.4; }

void enemyStep(const EnemyDef& d, const MeshModel& m, EnemyRun& r, const EnemySenses& s, double pxb, double dt) {
    if (!r.set) enemyStart(d, r, false, false, r.rng);
    const std::string& P = d.prefix; const double sp = d.speed, before = r.ct; r.cut = false; r.sounds = 0; r.died = false; r.active = false; r.ahead = r.side = r.turn = 0; r.face = true; r.leap = r.back = false;
    const std::string clip0 = r.clip; const EnemyMoves* mv = s.moves; auto pace = [&](const char* c, double usual) { if (mv) { auto i = mv->speed.find(P + c); if (i != mv->speed.end()) return (double)i->second; } return usual; };
    const double RUNS = pace("run", RUN), WALKS = pace("walk", WALK), GUARDS = pace("guard_walk", GUARD), SIDES = pace("guard_left", SIDE), LR = mv && has(m, P + "run") ? lenOf(m, P + "run") : 17 * F, LG = mv && has(m, P + "guard_walk") ? lenOf(m, P + "guard_walk") * 0.5 : 0.5;
    r.dodgeWait = std::max(0.0, r.dodgeWait - dt); r.blinkWait = std::max(0.0, r.blinkWait - dt); r.blockWait = std::max(0.0, r.blockWait - dt);
    r.t += dt; r.ct += dt; r.sinceHit += dt; r.calm = std::max(0.0, r.calm - dt); if (r.calm <= 0 && r.sinceHit > 2.5) r.flinches = 0;
    if (r.sinceHit > 3 && r.st != EnemyState::Stagger) r.poise = std::max(0.f, r.poise - (float)dt * enemyPoise(d, r) * 0.25f);
    const double body = std::max(0.0, s.bodyR - 0.1) / pxb, px = std::max(0.0, s.dist / pxb - body);   // (to the near side of him, in his pixels)
    const bool level = std::fabs(s.up) < 1.6, spots = s.heroAlive && s.sees && std::fabs(s.up) < 6 && (s.dist < d.hearing * s.noise || (s.dist < d.sight && std::fabs(s.angle) < 75));
    if (s.sees && s.heroAlive) r.unseen = 0; else r.unseen += dt;
    auto sound = [&](int k) { r.sounds |= 1u << k; };
    double reach = 30; for (const EnemyAttack& a : d.attacks) reach = std::max(reach, (double)a.farPx);
    const bool lost = !s.heroAlive || r.unseen > (d.boss ? 25 : 6) || s.home > d.lose;
    if (!r.down()) r.eyes = std::min(1.f, r.eyes + (float)dt * 3);
    const bool ready = r.st == EnemyState::Guard || r.st == EnemyState::Chase;
    if (ready && s.swung && s.sees && px < 48 && std::fabs(s.angle) < 80 && has(m, P + "dodge_back") && ++r.threats >= r.dodgeAt && r.dodgeWait <= 0) {   // the hero begins a cut: every third or fourth time he sees it coming
        r.threats = 0; r.dodgeAt = 3 + (r.rnd() < 0.5f); r.dodgeWait = 2.5; const float q = r.rnd(); std::string c = q < 0.4f ? "dodge_back" : q < 0.7f ? "dodge_left" : "dodge_right"; if (!has(m, P + c)) c = "dodge_back";
        go(r, EnemyState::Dodge); play(r, P + c, true); sound(EnemyDef::Dodge); return;
    }
    if (ready && s.swung && s.sees && level && px < 62 && std::fabs(s.angle) < 70 && r.blockWait <= 0 && has(m, P + "block") && has(m, P + "block_enter")) {   // his shield comes up as the hero swings - mostly, never all the time
        if (r.rnd() < 0.8f) { go(r, EnemyState::Block); r.wait = 0.7 + r.rnd() * 0.8; play(r, P + "block_enter", true); return; } r.blockWait = 0.8;
    }
    if (has(m, P + "blink_out") && has(m, P + "blink_in")) {   // the shadow step: he can't get near him, has been cut too often, or just so
        r.farT = r.st == EnemyState::Chase && px > 90 ? r.farT + dt : 0;
        if (ready && r.blinkWait <= 0 && s.mayAttack && s.heroAlive && (r.farT > 1.6 || r.hurts >= 6 || s.stuck > 1.5 || (s.sees && r.rnd() < dt * 0.10))) { go(r, EnemyState::Blink); play(r, P + "blink_out", true); r.hurts = 0; r.farT = 0; r.blinkWait = 9 + r.rnd() * 6; return; }
    }

    switch (r.st) {
    case EnemyState::Idle:
        r.face = false;
        if (spots || s.called) { r.unseen = 0; go(r, EnemyState::Notice); play(r, P + "notice"); sound(EnemyDef::Notice); break; }
        if (r.clip == P + "idle_skull" || r.clip == P + "idle_sniff") { if (r.clip == P + "idle_skull" && passed(before, r.ct, 53)) sound(EnemyDef::Skull); if (r.ct >= lenOf(m, r.clip)) { play(r, P + "idle"); r.fidget = 8 + r.rnd() * 14; } }
        else if (r.clip == P + "howl") { if (passed(before, r.ct, 32)) sound(EnemyDef::Howl); if (r.ct >= lenOf(m, r.clip)) { play(r, P + "idle"); r.howlT = 45 + r.rnd() * 75; } }
        else {
            play(r, P + "idle"); r.howlT -= dt; if (d.howls && r.howlT <= 0 && has(m, P + "howl")) { play(r, P + "howl"); r.t = 0; break; }
            if (r.t > r.fidget) for (const char* c : { "idle_skull", "idle_sniff" }) if (has(m, P + c)) { play(r, P + c); r.t = 0; break; }
        }
        break;
    case EnemyState::Notice:
        r.turn = r.t > 7 * F ? 260 : 0; if (r.t >= lenOf(m, P + "notice")) go(r, EnemyState::Chase);
        break;
    case EnemyState::Chase:
        if (lost) { go(r, EnemyState::Home); break; }
        if (level && s.sees && s.together && !s.mayAttack && s.dist < s.ring + 0.6) { go(r, EnemyState::Guard); r.wait = r.rnd() * 0.3; r.seen = 0; break; }   // (not his turn: round him)
        if (level && s.sees && px < reach * 0.75) { go(r, EnemyState::Guard); r.wait = 0.15 + r.rnd() * 0.5; r.seen = 0; break; }
        if (s.stuck > 0.3) { play(r, P + "guard"); r.ahead = RUNS * sp; r.turn = 400; r.face = false; break; }   // (no way to him: he stands ready, not running on the spot)
        play(r, P + "run"); r.ct = r.cut ? r.ct : before + dt * sp; r.ahead = RUNS * sp; r.turn = 400; r.face = false;
        if (passed(std::fmod(before, LR), std::fmod(r.ct, LR), LR / F * 4 / 17) || passed(std::fmod(before, LR), std::fmod(r.ct, LR), LR / F * 13 / 17)) sound(EnemyDef::Step);
        break;
    case EnemyState::Guard: {   // facing him: circling, closing in, backing off, until it is time
        if (lost) { go(r, EnemyState::Home); break; }
        if (!level || !s.sees || (s.together && !s.mayAttack ? s.dist > s.ring + 1.8 : px > reach + 6)) { go(r, EnemyState::Chase); break; }
        r.turn = 220; r.wait -= dt; r.seen -= dt; if (s.open) r.wait = std::min(r.wait, 0.0);
        if (s.together && !s.mayAttack) {   // others are at him: to his own side of him, circling there until it is his turn
            r.around = s.stuck < 0.3 && std::fabs(s.arc) > (r.around ? 0.5 : 1.3);
            if (r.around) { play(r, P + "run"); r.ct = r.cut ? r.ct : before + dt * sp; r.ahead = RUNS * sp; r.turn = 400; r.face = false; if (passed(std::fmod(before, LR), std::fmod(r.ct, LR), LR / F * 4 / 17) || passed(std::fmod(before, LR), std::fmod(r.ct, LR), LR / F * 13 / 17)) sound(EnemyDef::Step); break; }
            const int way = s.dist < s.ring - 0.5 ? -1 : s.dist > s.ring + 0.5 ? 1 : 0; const char* c = way < 0 ? "guard_back" : way > 0 ? "guard_walk" : s.drift < 0 ? "guard_left" : "guard_right"; if (!has(m, P + c)) c = "guard";
            play(r, P + c); if (way) r.ahead = way * GUARDS * sp; else if (std::string(c) != "guard") r.side = s.drift * SIDES * sp;
            if (r.ahead || r.side) { r.ct = r.cut ? r.ct : before + dt * sp; if (passed(std::fmod(before, LG), std::fmod(r.ct, LG), LG / F * 0.5)) sound(EnemyDef::Step); }
            break;
        }
        r.around = false;
        if (r.wait <= 0 && s.mayAttack) {
            if (r.next < 0 || r.next >= (int)d.attacks.size()) r.next = pickAttack(d, m, r, px, true);
            const int now = pickAttack(d, m, r, px, false);
            if (std::fabs(s.angle) < 30 && now >= 0 && s.start && (now == r.next || r.wait < -0.8 || px < d.attacks[r.next].nearPx)) { go(r, EnemyState::Attack); r.atk = now; r.order = now + 1; r.part = 0; r.piece = 0; r.pt = r.quick ? 5 * F : 0; r.quick = false; r.next = -1; play(r, enemyPieces(m, d, d.attacks[now])[0], true); break; }
        }
        if (r.seen <= 0) { float q = r.rnd(); r.strafe = q < 0.36f ? -1 : q < 0.72f ? 1 : 0; r.seen = 0.7 + r.rnd() * 1.1; }
        const double want = r.wait <= 0 && r.next >= 0 ? d.attacks[r.next].nearPx + (d.attacks[r.next].farPx - d.attacks[r.next].nearPx) * 0.4 : reach * 0.72; int way = px > want + (r.wait <= 0 ? 3 : 5) ? 1 : px < (r.wait <= 0 ? want - 14 : 20) ? -1 : 0;
        const char* c = way > 0 ? "guard_walk" : way < 0 ? "guard_back" : r.strafe < 0 ? "guard_left" : r.strafe > 0 ? "guard_right" : "guard"; if (!has(m, P + c)) c = "guard";
        const bool rush = way > 0 && r.wait <= 0 && px > want + 9 && std::fabs(s.angle) < 40;   // (his moment has come and he is too far: the last bit at a run)
        if (rush) { play(r, P + "run"); r.ahead = RUNS * sp; r.ct = r.cut ? r.ct : before + dt * sp; break; }
        play(r, P + c); if (way) r.ahead = way * GUARDS * sp; else if (r.strafe && std::string(c) != "guard") r.side = r.strafe * SIDES * sp;
        if (r.ahead || r.side) { r.ct = r.cut ? r.ct : before + dt * sp; if (passed(std::fmod(before, LG), std::fmod(r.ct, LG), LG / F * 0.5)) sound(EnemyDef::Step); }
        break; }
    case EnemyState::Attack: {
        if (r.atk < 0 || r.atk >= (int)d.attacks.size()) { go(r, EnemyState::Guard); break; }
        const EnemyAttack& a = d.attacks[r.atk]; const std::vector<std::string> pc = enemyPieces(m, d, a); if (pc.empty()) { go(r, EnemyState::Guard); break; }
        double was = r.pt; r.pt += dt;
        for (int guard = 0; guard < 3; guard++) {
            const size_t i = (size_t)(r.part * 2 + r.piece); const double L = i < pc.size() ? lenOf(m, pc[i]) : 0; if (i < pc.size() && r.pt < L) break;
            if (r.piece == 1 && a.heavy && i + 2 >= pc.size()) sound(EnemyDef::Thud);
            r.pt = std::max(0.0, r.pt - L); was = -1; const size_t nx = i + 1; if (nx >= pc.size()) { go(r, EnemyState::Guard); r.wait = (d.pause0 + r.rnd() * std::max(0.f, d.pause1 - d.pause0)) * s.mood; r.seen = 0; play(r, P + "guard"); return; }
            if (r.piece == 0) { r.piece = 1; r.swing++; sound(EnemyDef::Swing); } else if (nx + 1 == pc.size()) r.piece = 2; else { r.part++; r.piece = 0; }
            r.clip = pc[nx]; r.cut = false;   // (the pieces follow one another without a seam)
        }
        r.ct = r.pt; (void)was; if (r.piece == 0) { r.turn = 170; if (a.lunge > 0 && px > a.nearPx + 8) r.ahead = a.lunge; }   // (he turns after him while he winds up, never while he strikes)
        if (r.piece == 1) { const int f0 = r.part ? a.from2 : a.from, f1 = r.part ? a.to2 : a.to; r.active = r.pt >= (f0 - 1) * F && r.pt < f1 * F + 1e-4;
            if (mv) if (auto b = mv->blade.find(r.clip); b != mv->blade.end()) r.active = r.pt >= (b->second.first - 0.8) * F && r.pt <= (b->second.second + 0.5) * F; }
        break; }
    case EnemyState::Hit:
        if (r.t >= lenOf(m, r.clip)) { go(r, EnemyState::Guard); r.wait = r.calm > 0 ? 0 : 0.2 + r.rnd() * 0.5; r.seen = 0; play(r, P + "guard"); }
        break;
    case EnemyState::Stagger:
        if (d.kneel > 0 && has(m, P + "stunned")) {   // down, a while on his knee (a finisher is possible), up again
            const double long_ = d.kneel * (double)r.kneelMul; if (r.t >= 18 * F && r.t < 18 * F + long_) play(r, P + "stunned"); else if (r.t >= 18 * F + long_) { play(r, P + "stagger"); r.ct = 44 * F + (r.t - 18 * F - long_); }
        }
        if (r.t < 18 * F && passed(before, r.ct, 13)) sound(EnemyDef::Stagger);
        if (r.t >= enemyKneels(d, m, r.kneelMul)) { r.byParry = false; r.kneelMul = 1; go(r, EnemyState::Guard); r.wait = 0.4; r.poise = 0; play(r, P + "guard"); }
        break;
    case EnemyState::Down: {   // knocked over: he slides back as he falls, lies there a moment, gets up again
        static const std::vector<float> man = { 0, -0.41f, -1, -1.75f, -2.66f, -3.6f, -4.48f, -5.34f, -6.15f, -6.88f, -7.47f, -7.92f, -8.25f, -8.49f, -8.65f, -8.78f, -8.87f, -8.93f, -8.97f, -8.99f, -9 }, bones = { 0, -0.7f, -1.69f, -2.98f, -4.49f, -5.96f, -7.25f, -8.4f, -9.34f, -10.05f, -10.54f, -10.82f, -10.96f, -11 };
        const bool sk = bony(P); const std::string Q = has(m, P + "knockdown") ? P : "enemy_"; r.face = false;
        if (r.part == 0) {
            const auto own = mv ? mv->ahead.find(Q + "knockdown") : decltype(mv->ahead.find(Q)){}; const auto& w = mv && own != mv->ahead.end() ? own->second : sk ? bones : man; if (dt > 1e-9) r.ahead = (EnemyMoves::at(w, r.ct / F) - EnemyMoves::at(w, before / F)) / dt;
            if (passed(before, r.ct, sk ? 9 : 11)) sound(EnemyDef::Fall);
            if (r.ct >= lenOf(m, Q + "knockdown")) { r.part = 1; r.pt = 0; r.clip = Q + "down"; r.ct = 0; }
        } else if (r.part == 1) { r.pt += dt; if (r.pt >= 1.2) { r.part = 2; r.clip = Q + "get_up"; r.ct = 0; r.cut = true; } }
        else { if (passed(before, r.ct, sk ? 33 : 27)) sound(sk ? EnemyDef::Skull : EnemyDef::Step); if (r.ct >= lenOf(m, Q + "get_up")) { go(r, EnemyState::Guard); r.wait = 0.4; r.poise = 0; play(r, P + "guard"); } }
        break; }
    case EnemyState::Block: {   // behind his shield: what comes from ahead is caught (enemyHit)
        r.turn = r.part == 4 ? 0 : 150; r.wait -= dt; if (s.swung && r.part == 1) r.wait = std::max(r.wait, 0.5);   // (more is coming: it stays up)
        if (r.part == 0 && r.ct >= lenOf(m, P + "block_enter")) { r.part = 1; play(r, P + "block"); r.cut = false; }
        else if (r.part == 1 && r.wait <= 0) { r.part = 3; play(r, P + "block_exit"); r.cut = false; }
        else if (r.part == 2 && r.ct >= lenOf(m, P + "block_hit")) { r.part = 1; r.wait = std::max(r.wait, 0.35); play(r, P + "block"); r.cut = false; }
        else if ((r.part == 3 && r.ct >= lenOf(m, P + "block_exit")) || (r.part == 4 && r.ct >= lenOf(m, P + "guard_broken"))) { const bool broken = r.part == 4; go(r, EnemyState::Guard); r.wait = broken ? 0.5 : r.rnd() * 0.25; r.seen = 0; r.blockWait = broken ? 3.5 : 1.2 + r.rnd() * 1.4; play(r, P + "guard"); }
        break; }
    case EnemyState::Collapse: {
        if (passed(before, r.ct, mv && mv->burns() ? 27 : 15)) sound(EnemyDef::Fall);
        const double f = r.ct / F; r.eyes = f < 22 ? 1.f : f < 30 ? (std::fmod(f, 3.0) < 1.5 ? 0.85f : 0.15f) : 0.f;
        if (r.t >= lenOf(m, P + "collapse")) { go(r, EnemyState::Pile); r.clip = P + "pile"; r.ct = 0; r.eyes = 0; r.wake = -1; }
        break; }
    case EnemyState::Pile:
        if (!has(m, r.clip) && has(m, "enemy_down")) r.clip = "enemy_down";   // (a human: he stays lying as he fell)
        if (r.dead) break;
        if (r.wake < 0) { if (s.heroAlive && s.sees && std::fabs(s.up) < 3 && s.dist < (r.heap ? 4.5 : 9) && (r.heap || r.t > 3.5)) r.wake = 0; }
        else { r.wake += dt; r.eyes = (float)std::min(1.0, r.wake / 0.5); if (r.wake >= 0.6) { go(r, EnemyState::Rise); play(r, P + "rise"); r.cut = false; r.eyes = 1; r.hp = enemyHealth(d, r) * (r.heap ? 1 : 0.6f); r.poise = 0; r.heap = false; r.wake = -1; } }
        break;
    case EnemyState::Rise:
        if (passed(before, r.ct, 20)) sound(EnemyDef::Rise);
        r.turn = r.ct > 62 * F ? 200 : 0;
        if (r.t >= lenOf(m, P + "rise")) { go(r, EnemyState::Guard); r.wait = 0.3 + r.rnd() * 0.6; play(r, P + "guard"); }
        break;
    case EnemyState::Dodge: {   // (slow on purpose: a little faster than drawn, or he would never get away)
        r.ct += dt * 0.6; if (r.ct >= lenOf(m, r.clip)) { go(r, EnemyState::Guard); r.wait = 0.1 + r.rnd() * 0.4; r.seen = 0; r.calm = 1; play(r, P + "guard"); }
        break; }
    case EnemyState::Blink: {
        const double OUT = 22 * F; if (r.part == 0) {
            if (!r.hidden && r.t >= OUT) { r.hidden = true; r.leap = true; r.wait = 0.5 + r.rnd() * 0.3; sound(EnemyDef::Vanish); }
            else if (r.hidden) { if (r.wait >= 0.25 && r.wait - dt < 0.25) sound(EnemyDef::Appear); r.wait -= dt; if (r.wait <= 0) { r.hidden = false; r.back = true; r.part = 1; r.clip = P + "blink_in"; r.ct = 0; r.cut = false; } }
        } else { r.turn = 200; if (r.ct >= lenOf(m, r.clip)) { go(r, EnemyState::Guard); r.wait = 0; r.seen = 0; r.quick = true; r.next = -1; play(r, P + "guard"); } }
        break; }
    case EnemyState::Finished: r.face = false; break;   // (the finisher moves him)
    case EnemyState::Home:
        r.face = false;
        if (spots && s.home < d.lose * 0.8) { go(r, EnemyState::Chase); break; }
        if (s.home < 0.5) { r.hp = enemyHealth(d, r); r.poise = 0; r.hurts = 0; play(r, P + "idle"); r.turn = 160; if (std::fabs(s.homeTurn) < 4) { go(r, EnemyState::Idle); r.fidget = 6 + r.rnd() * 10; } break; }
        { const bool trots = s.home > 5 && has(m, P + "trot"); play(r, P + (trots ? "trot" : "walk")); r.ct = r.cut ? r.ct : before + dt * sp; r.ahead = (trots ? pace("trot", 39) : WALKS) * sp; r.turn = 200; }
        break;
    }
    if (mv && dt > 1e-9 && (r.st == EnemyState::Attack || r.st == EnemyState::Dodge || r.st == EnemyState::Collapse)) {   // the way his clips take him: they play in place
        auto way = [&](const std::map<std::string, std::vector<float>>& t) { return r.clip == clip0 && r.ct >= before ? mv->gone(t, r.clip, before, r.ct) : mv->gone(t, clip0, before, 1e9) + mv->gone(t, r.clip, 0, r.ct); };
        r.ahead += way(mv->ahead) / dt; r.side += way(mv->side) / dt;
    }
}

void enemyLevel(EnemyRun& r, float health, float poise) {
    if (r.tough == health && r.firm == poise) return; health = std::max(0.01f, health); poise = std::max(0.01f, poise);
    r.hp *= health / r.tough; r.poise *= poise / r.firm; r.tough = health; r.firm = poise;
}
float enemyHit(const EnemyDef& d, EnemyRun& r, float dmg, float stagger, int side, bool breaks) {
    if (!r.fair()) return -1;
    if (side == 0 && enemyShielded(r)) {   // on his shield: a light one only pushes him, a heavy one breaks his guard
        r.sinceHit = 0; r.unseen = 0;
        if (!breaks) { r.part = 2; r.sounds |= 1u << EnemyDef::Block; play(r, d.prefix + "block_hit", true); return 0; }
        r.part = 4; r.t = 0; r.sounds |= 1u << EnemyDef::GuardBreak; play(r, d.prefix + "guard_broken", true); r.poise = std::min(enemyPoise(d, r) * 0.99f, r.poise + stagger * 0.5f); return 0;
    }
    const bool lies = r.st == EnemyState::Down, open = r.st == EnemyState::Block && r.part == 4 && r.ct > 5 * F && r.ct < 32 * F, kneels = r.st == EnemyState::Stagger || lies || open; if (kneels) dmg *= d.openDamage; r.hp -= dmg; r.sinceHit = 0; r.unseen = 0; r.sounds |= 1u << EnemyDef::Hurt;
    if (r.hp <= 0) {
        r.hp = 0; if (lies) { go(r, EnemyState::Pile); r.clip = d.prefix + "pile"; r.ct = 0; r.cut = true; r.eyes = 0; r.wake = -1; } else { go(r, EnemyState::Collapse); play(r, d.prefix + "collapse", true); }   // (dying on the ground, he need not fall)
        if (r.risesLeft > 0) r.risesLeft--; else { r.dead = true; r.died = true; }
        return dmg;
    }
    r.hurts++; if (r.st == EnemyState::Rise || kneels) return dmg;   // (pulling himself together, or on his knee already)
    r.poise += stagger;
    if (r.st == EnemyState::Blink) { r.poise = std::min(r.poise, enemyPoise(d, r) * 0.99f); return dmg; }   // (leaving, or just back: nothing stops that)
    if (r.poise >= enemyPoise(d, r)) { r.poise = 0; r.byParry = false; r.kneelMul = 1; go(r, EnemyState::Stagger); play(r, d.prefix + "stagger", true); return dmg; }
    const bool swinging = r.st == EnemyState::Attack && (r.piece == 1 || (r.piece == 0 && (r.part > 0 || r.pt > 0.35)));   // (too far into the swing to be stopped)
    if (swinging || r.calm > 0 || (d.boss && (r.st == EnemyState::Attack || r.st == EnemyState::Dodge))) return dmg;
    if (d.boss) r.calm = 4;   // (a boss flinches now and then, never cut after cut)
    if (++r.flinches >= 3) { r.calm = 2.2; r.flinches = 0; }   // (hit three times in a row, he has had enough: the next ones don't stop him, and he strikes back)
    static const char* n[] = { "hit_front", "hit_back", "hit_left", "hit_right" }; go(r, EnemyState::Hit); play(r, d.prefix + n[std::clamp(side, 0, 3)], true);
    return dmg;
}
void enemyParried(EnemyRun& r) { if (!r.fair()) return; const size_t u = r.clip.find('_'); const std::string p = u == std::string::npos ? "" : r.clip.substr(0, u + 1); r.poise = 0; r.byParry = true; r.kneelMul = 1; go(r, EnemyState::Stagger); play(r, p + "stagger", true); }
bool enemyKnock(const EnemyDef& d, const MeshModel& m, EnemyRun& r) {
    if (d.boss || !r.fair() || r.st == EnemyState::Down) return false; const std::string Q = has(m, d.prefix + "knockdown") ? d.prefix : "enemy_"; for (const char* c : { "knockdown", "down", "get_up" }) if (!has(m, Q + c)) return false;
    go(r, EnemyState::Down); r.part = 0; r.pt = 0; r.poise = 0; r.byParry = false; r.active = false; play(r, Q + "knockdown", true); return true;
}

double enemyKneels(const EnemyDef& d, const MeshModel& m, float mul) { const double L = lenOf(m, d.prefix + "stagger"); return d.kneel > 0 && has(m, d.prefix + "stunned") ? 18 * F + d.kneel * mul + std::max(0.1, L - 44 * F) : L; }
bool enemyFinishable(const EnemyDef& d, const MeshModel& m, const EnemyRun& r) { return !d.boss && r.st == EnemyState::Stagger && r.t > 10 * F && r.t < enemyKneels(d, m, r.kneelMul) - 14 * F; }
bool enemyBlinkSpot(const World& w, V3 from, V3 home, double leash, V3 hero, double look, double pxb, uint32_t rnd, V3& out) {
    double best = -1e9; const double eye = 28 * pxb; auto rnd1 = [&] { rnd = rnd * 1664525u + 1013904223u; return (rnd >> 8) / 16777216.0; };
    for (int k = 0; k < 28; k++) {
        const double a = look + 3.14159265358979 + (rnd1() - 0.5) * 6.2831853, r = 3.0 + rnd1() * 2.0; const V3 p = hero + V3{ std::sin(a), 0, std::cos(a) } * r; double y;
        if (std::hypot(p.x - home.x, p.z - home.z) > leash || !enemyFloor(w, { p.x, hero.y, p.z }, 1.1, 1.3, y)) continue; const V3 q{ p.x, y, p.z };
        if (!w.boxFree(q + V3{ 0, 0.05, 0 }, 0.45, std::max(1.6, 32 * pxb)) || !enemyStraight(w, q, hero)) continue; Hit h; V3 d = hero + V3{ 0, eye, 0 } - (q + V3{ 0, eye, 0 }); const double L = length(d); if (L > 1e-6 && w.raycast(q + V3{ 0, eye, 0 }, d * (1 / L), L, h)) continue;
        const double behind = (1 - std::cos(a - look)) * 0.5, score = behind * 1.2 + std::min(1.0, std::hypot(q.x - from.x, q.z - from.z) / 4) + rnd1() * 0.6; if (score > best) { best = score; out = q; }
    }
    return best > -1e8;
}
double finisherRoom(const World& w, V3 feet, double yaw, const FinisherDef& f) {
    const V3 fw{ std::sin(yaw), 0, std::cos(yaw) }, rt{ fw.z, 0, -fw.x }; double clear = 1;
    if (f.left > 0) {   // the whole of it: they roll about in it, on level ground
        int all = 0, bad = 0; const double e = 0.26; auto steps = [](double a, double b) { return std::max(1, (int)std::ceil((b - a) / 0.5)); }; const double a0 = std::min(0.0, e - f.behind), a1 = std::max(0.0, f.room.x - e), s0 = std::min(0.0, e - f.left), s1 = std::max(0.0, f.room.y - e); const int na = steps(a0, a1), ns = steps(s0, s1);
        for (int i = 0; i <= na; i++) for (int k = 0; k <= ns; k++) { const V3 p = feet + fw * (a0 + (a1 - a0) * i / na) + rt * (s0 + (s1 - s0) * k / ns); double y; all++; if (!enemyFloor(w, p, 1.05, 1.3, y) || std::fabs(y - feet.y) > 0.6 || !w.boxFree({ p.x, y + 0.45, p.z }, e, std::max(1.0, f.room.z - 0.45))) bad++; }
        return bad ? std::min(0.99, 1 - (double)bad / all) : 1;
    }
    for (double s : { 0.0, f.room.y > 0.7 ? f.room.y : 0.0 }) for (double a = 0.4; a <= f.room.x + 1e-6; a += 0.4) {
        const V3 p = feet + fw * a + rt * s; double y; if (enemyFloor(w, p, 1.05, 1.3, y) && w.boxFree({ p.x, y + 0.45, p.z }, 0.26, std::max(1.2, f.room.z - 0.45))) continue;
        clear = std::min(clear, (a - 0.4) / f.room.x); break;
    }
    if (f.behind > 0) for (double a = 0.6; a <= f.behind + 1e-6; a += 0.6) { const V3 p = feet - fw * a; double y; if (enemyFloor(w, p, 1.05, 1.3, y) && w.boxFree({ p.x, y + 0.45, p.z }, 0.26, 1.4)) continue; clear = std::min(clear, (a - 0.6) / f.behind); break; }
    return clear;
}
int finisherPick(const std::vector<int>& which, const std::vector<double>& room, const std::vector<int>& used, uint32_t rnd) {
    if (which.empty()) return -1; double best = 0; for (double r : room) best = std::max(best, r); std::vector<int> c; int least = 1 << 30; auto n = [&](int i) { return i < (int)used.size() ? used[i] : 0; };
    for (size_t k = 0; k < which.size(); k++) if (room[k] >= best - 0.2 && (best < 1 || room[k] >= 1)) { if (n(which[k]) < least) { least = n(which[k]); c.clear(); } if (n(which[k]) == least) c.push_back(which[k]); }
    return c[rnd % c.size()];
}
bool enemyFloor(const World& w, V3 p, double up, double down, double& y) {
    double best = -1e18; const double r = 0.27;   // (as wide as he is: the block he stands beside counts)
   
    for (const V3& o : { V3{ 0, 0, 0 }, V3{ r, 0, r }, V3{ -r, 0, r }, V3{ r, 0, -r }, V3{ -r, 0, -r } }) { Hit h; const V3 q = p + o + V3{ 0, up, 0 }; if (w.raycast(q, { 0, -1, 0 }, up + down, h) && h.t > 1e-6) best = std::max(best, h.py); }
    for (const Box3& b : w.objectSolids) if (p.x + r > b.lo.x && p.x - r < b.hi.x && p.z + r > b.lo.z && p.z - r < b.hi.z && b.hi.y <= p.y + up && b.hi.y >= p.y - down) best = std::max(best, b.hi.y);
    if (best < -1e17) return false; y = best;
    return w.boxFree({ p.x, y + 0.45, p.z }, 0.26, 1.25);   // (room for him; his feet may stand in a slope a little)
}
bool enemyStraight(const World& w, V3 a, V3 b) {
    V3 d{ b.x - a.x, 0, b.z - a.z }; const double L = std::hypot(d.x, d.z); if (L < 0.5) return true; const int n = (int)std::ceil(L / 0.4); double y = a.y;
    for (int i = 1; i < n; i++) { const V3 p = a + d * ((double)i / n); double f; if (!enemyFloor(w, { p.x, y, p.z }, 1.1, 1.3, f) || f - y > 1.05 || y - f > 1.25) return false; y = f; }
    return std::fabs(y - b.y) < 1.7;
}

NpcCell enemyCell(const World& w, int x, int y, int z) {
    NpcCell c; if (!w.loaded(x, y, z) || !w.loaded(x, y - 1, z)) return c;
    const BlockId here = w.get(x, y, z); if (here != AIR && w.reg.get(here).liquid) return c;
    double f; if (!enemyFloor(w, { x + 0.5, (double)y, z + 0.5 }, 0.97, 0.3, f) || f < y - 0.3 || f > y + 0.97) return c;
    c.ok = true; c.floor = f; return c;
}

static bool wayThere(const World& w, EnemyWalk& k, V3 goal, double dt, V3& dir, double& budget) {   // which way now: straight at it, or along a way round
    k.wayT -= dt; k.detour = std::max(0.0, k.detour - dt); V3 d{ goal.x - k.pos.x, 0, goal.z - k.pos.z }; const double l = std::hypot(d.x, d.z);
    if (k.wayT <= 0) {
        k.wayT = 0.25; k.straight = k.detour <= 0 && enemyStraight(w, k.pos, goal);
        if (k.straight) k.way = NpcWay{};
        else if (k.way.state() != NpcWay::Looking && (k.way.state() != NpcWay::Found || length(goal - k.wayTo) > 1.5)) { k.way = NpcWay{}; k.way.start(k.pos, goal, 1.2); k.wayTo = goal; k.wp = 0; }
    }
    if (k.straight || l < 0.6) { dir = l > 1e-6 ? d * (1 / l) : V3{ 0, 0, 0 }; return l > 0.05; }
    if (k.way.state() == NpcWay::Looking && budget > 0) {
        const auto t0 = std::chrono::steady_clock::now(); const double had = budget; auto cells = [&](int x, int y, int z) { return enemyCell(w, x, y, z); };
        while (k.way.state() == NpcWay::Looking && budget > 0) { k.way.step(cells, 12); budget = had - std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); }
        k.wp = k.way.pts.size() > 1 ? 1 : 0;   // (the first is the block he stands on: never back to its middle)
    }
    if (k.way.state() != NpcWay::Found) return false;
    while (k.wp < k.way.pts.size() && std::hypot(k.way.pts[k.wp].x - k.pos.x, k.way.pts[k.wp].z - k.pos.z) < 0.3) k.wp++;
    if (k.wp >= k.way.pts.size()) { k.way = NpcWay{}; return false; }
    d = k.way.pts[k.wp] - k.pos; d.y = 0; dir = d * (1 / std::max(1e-6, std::hypot(d.x, d.z))); return true;
}
void enemyWalk(const World& w, EnemyWalk& k, const EnemyRun& r, V3 goal, double angle, double homeTurn, double tall, double pxb, double dt, double& budget) {
    const double D = 3.14159265358979 / 180; bool go = true; const bool walks = !r.face && r.ahead > 0;
    auto turn = [&](double by) { const double t = r.turn * dt; k.heading += std::clamp(by, -t, t); };
    if (walks) {
        V3 to; go = wayThere(w, k, goal, dt, to, budget);
        if (go) { const double by = std::remainder(std::atan2(to.x, to.z) / D - k.heading, 360.0); turn(by); if (std::fabs(by) > 60) go = false; else k.noWay = std::max(0.0, k.noWay - dt * 0.5); } else k.noWay += dt;
    } else { k.noWay = std::max(0.0, k.noWay - dt); if (r.turn > 0) turn(r.face ? angle : homeTurn); }
    const V3 f{ std::sin(k.heading * D), 0, std::cos(k.heading * D) }; V3 vel{ 0, 0, 0 };
    if (go) vel = f * (r.ahead * pxb) + V3{ f.z, 0, -f.x } * (r.side * pxb);
    vel = vel + k.shove; k.shove = k.shove * std::exp(-dt / 0.12);
    if (const double vl = std::hypot(vel.x, vel.z); k.ground && vl > 0.02) {   // never over an edge: ground ahead, no lower than a step (higher is no edge)
        const V3 a = k.pos + V3{ vel.x, 0, vel.z } * ((0.3 + vl * dt) / vl); double y; bool ok = enemyFloor(w, a, 1.1, 1.3, y);
        if (!ok) { Hit h; ok = w.raycast(a + V3{ 0, 1.1, 0 }, { 0, -1, 0 }, 2.4, h) || !w.boxFree(a - V3{ 0, 1.25, 0 }, 0.2, 2.2); }
        if (!ok) vel.x = vel.z = 0;
    }
    k.vy = k.ground ? -1 : std::max(-24.0, k.vy - 22 * dt); vel.y = k.vy; const V3 was = k.pos; k.pos = w.moveBox(k.pos, vel, 0.28, std::min(1.8, tall), dt, k.ground, 1.05, 0);
    if (walks && go && std::hypot(k.pos.x - was.x, k.pos.z - was.z) < r.ahead * pxb * dt * 0.25) { k.noWay += dt * 1.5; if (k.noWay > 0.35 && k.detour <= 0) { k.detour = 2.5; k.way = NpcWay{}; k.wayT = 0; } }   // (held up by something: round it)
    if (std::fabs(k.pos.y - was.y) > 0.12 && k.ground) k.off -= k.pos.y - was.y; k.off *= std::exp(-dt / 0.07);
}

EnemyEyes enemyEyes(const MeshModel& m) {
    EnemyEyes e; for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == "head") e.part = i; if (e.part < 0 || m.tw < 2) return e;
    auto violet = [&](int x, int y) { const uint8_t* c = &m.tex[(size_t)(y * m.tw + x) * 4]; const int r = c[0], g = c[1], b = c[2]; return c[3] > 127 && b > 90 && b > g + 50 && r > g + 25 && b >= r; };
    V3 sum[2]{ { 0, 0, 0 }, { 0, 0, 0 } }; int n[2] = { 0, 0 }; double front = 1e9; std::vector<V3> all;
    for (size_t t = 0; t + 2 < m.idx.size(); t += 3) {
        const uint32_t id[3] = { m.idx[t], m.idx[t + 1], m.idx[t + 2] }; if (m.vpart.size() <= id[0] || m.vpart[id[0]] != e.part) continue;
        double u[3], v[3]; V3 p[3]; for (int k = 0; k < 3; k++) { const MeshVert& q = m.raw[id[k]]; u[k] = q.uv[0] * m.tw; v[k] = q.uv[1] * m.th; p[k] = { q.p[0], q.p[1], q.p[2] }; }
        const double A = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]); if (std::fabs(A) < 1e-6) continue;
        const int x0 = std::max(0, (int)std::floor(std::min({ u[0], u[1], u[2] }))), x1 = std::min(m.tw - 1, (int)std::ceil(std::max({ u[0], u[1], u[2] }))), y0 = std::max(0, (int)std::floor(std::min({ v[0], v[1], v[2] }))), y1 = std::min(m.th - 1, (int)std::ceil(std::max({ v[0], v[1], v[2] })));
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            if (!violet(x, y)) continue; const double X = x + 0.5, Y = y + 0.5, b = ((X - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (Y - v[0])) / A, c = ((u[1] - u[0]) * (Y - v[0]) - (X - u[0]) * (v[1] - v[0])) / A; if (b < -1e-6 || c < -1e-6 || b + c > 1 + 1e-6) continue;
            V3 q = p[0] * (1 - b - c) + p[1] * b + p[2] * c; all.push_back(q); front = std::min(front, q.z);
        }
    }
    double mid = 0; int k = 0; for (const V3& q : all) if (q.z < front + 0.6) { mid += q.x; k++; } if (!k) return e; mid /= k;
    for (const V3& q : all) if (q.z < front + 0.6) { const int i = q.x < mid ? 0 : 1; sum[i] = sum[i] + q; n[i]++; }
    for (int i = 0; i < 2; i++) if (n[i]) e.at.push_back(sum[i] * (1.0 / n[i]));
    return e;
}

} // namespace mc
