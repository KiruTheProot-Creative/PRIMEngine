// packs.cpp : see packs.h
#include "packs.h"
#include "game.h"
#include <algorithm>
#include <cmath>
#include <ostream>
#include <sstream>

namespace mc {

void packRulesSave(std::ostream& f, const std::vector<PackRule>& v) {
    for (const PackRule& r : v) { f << "pack " << escText(r.name) << " " << (r.on ? 1 : 0) << " " << escText(r.where) << " " << r.from << " " << r.to << " " << r.minutes << " " << r.when << " " << (r.call ? 1 : 0) << " " << r.kinds.size(); for (const std::string& k : r.kinds) f << " " << escText(k); f << "\n"; }
}
bool packRuleLine(const std::string& rest, PackRule& r) {
    std::istringstream l(rest); std::string name, where; int on = 1, call = 1; size_t n = 0; r = PackRule{}; if (!(l >> name >> on >> where >> r.from >> r.to >> r.minutes >> r.when >> call >> n)) return false;
    r.name = unescText(name); r.where = unescText(where); r.on = on != 0; r.call = call != 0; for (std::string k; r.kinds.size() < n && r.kinds.size() < 32 && l >> k;) r.kinds.push_back(unescText(k));
    r.from = std::clamp(r.from, 1, kPackMost); r.to = std::clamp(r.to, r.from, kPackMost); r.minutes = std::isfinite(r.minutes) ? std::clamp(r.minutes, 0.2f, 120.f) : 6.f; r.when = std::clamp(r.when, 0, 2); return true;
}
bool packHour(const PackRule& r, double h) { const bool night = h < 6 || h >= 20; return r.when == PackRule::Always || (r.when == PackRule::Night) == night; }
int packRuleAt(const std::vector<PackRule>& v, double hour, bool dark, const std::function<bool(const std::string&)>& in) {
    int all = -1; bool own = false;
    for (int i = 0; i < (int)v.size(); i++) {
        if (!v[i].on || v[i].kinds.empty()) continue;
        if (v[i].where.empty()) { if (all < 0 && !dark && packHour(v[i], hour)) all = i; continue; }
        if (!in(v[i].where)) continue; if (packHour(v[i], hour)) return i; own = true;   // (its own rule, but not its hour: nobody then)
    }
    return own ? -1 : all;
}

int packSize(PackRun& r, const PackRule& q) { return std::clamp(q.from + (int)(r.rnd() * (q.to - q.from + 1)), q.from, std::max(q.from, q.to)); }
PackDo packStep(PackRun& r, const std::vector<PackRule>& rules, const PackNow& n, double dt) {
    r.t += dt; r.rest = std::max(0.0, r.rest - dt);
    if (r.st == PackRun::Out) {
        if (n.alive == 0 && !r.beaten) r.beaten = 1;
        if (n.there > 0) return PackDo::None;
        const float m = r.rule >= 0 && r.rule < (int)rules.size() ? rules[r.rule].minutes : 6; r.rest = m * 60 * (0.75 + r.rnd() * 0.5); r.st = PackRun::Waiting; r.wait = 0; r.heard = false; return PackDo::None;
    }
    if (n.rule != r.rule && r.st != PackRun::Called) {   // just come here: a while of peace first
        r.rule = n.rule; r.st = PackRun::Waiting; if (r.rule >= 0) r.wait = rules[r.rule].minutes * 60 * (0.15 + r.rnd() * 0.35); r.heard = false;
    }
    if (r.st == PackRun::Called) {
        if (n.rule != r.rule) { if (r.t > 12) { r.st = PackRun::Waiting; r.wait = 20; r.heard = false; r.rule = -1; } return PackDo::None; }   // (he left: they don't come)
        if (!n.calm) { if (r.t > 30) { r.st = PackRun::Waiting; r.wait = 20; r.heard = false; } return PackDo::None; }
        return r.t >= (r.heard ? 4.5 : 0) ? PackDo::Come : PackDo::None;
    }
    if (r.rule < 0 || !n.calm) return PackDo::None;
    if (r.st == PackRun::Waiting) { r.wait -= dt; if (r.wait > 0 || r.rest > 0) return PackDo::None; r.st = PackRun::Looking; r.t = 0; }
    return PackDo::Look;
}
void packFound(PackRun& r, const V3* at) {
    if (!at) { r.st = PackRun::Waiting; r.wait = r.heard ? 1.5 : 8; return; } r.at = *at; r.st = PackRun::Called; r.t = r.heard ? 9 : 0; r.heard = true;
}
void packCame(PackRun& r, bool ok) { if (ok) { r.st = PackRun::Out; r.beaten = 0; } else r.st = PackRun::Looking; r.t = 0; }

bool packSpot(const World& w, V3 hero, PackRun& r, const std::function<bool(V3)>& seen, const std::function<bool(V3)>& allowed, V3& out) {
    const double a = r.rnd() * 6.283185307, d = 26 + r.rnd() * 16; const V3 p{ std::floor(hero.x + std::sin(a) * d) + 0.5, hero.y, std::floor(hero.z + std::cos(a) * d) + 0.5 };
    if (!w.loaded(ifloor(p.x), ifloor(p.y), ifloor(p.z))) return false;
    // the ground there: from a little above him down, then up the hill
    for (int k = 0; k <= 12; k++) for (int s : { 1, -1 }) { if (!k && s < 0) continue; const int y = ifloor(hero.y) + k * s; const NpcCell c = enemyCell(w, ifloor(p.x), y, ifloor(p.z)); if (!c.ok) continue; const V3 q{ p.x, c.floor, p.z }; if (!allowed(q) || seen(q)) return false; out = q; return true; }
    return false;
}
std::vector<V3> packPlaces(const World& w, V3 at, V3 hero, int n, const std::function<bool(V3)>& seen) {
    std::vector<V3> v; const NpcCells cells = [&](int x, int y, int z) { return enemyCell(w, x, y, z); };
    const double a = std::atan2(at.x - hero.x, at.z - hero.z);
    for (int ring = 0; ring < 5 && (int)v.size() < n; ring++) for (int k = 0; k < (ring ? 6 : 1) && (int)v.size() < n; k++) {
        const double b = a + (k % 2 ? -1 : 1) * ((k + 1) / 2) * 1.05, q = ring * 2.2; V3 p; if (!npcStandNear(cells, at + V3{ std::sin(b) * q, 0, std::cos(b) * q }, 1, p) || seen(p)) continue;
        if (!enemyStraight(w, at, p)) continue; bool room = true; for (const V3& o : v) room = room && length(o - p) >= 1.6; if (room) v.push_back(p);
    }
    return v;
}
bool packHunts(PackHunt& h, double dist, bool sees, bool alive, bool inside, double dt) {
    if (h.off) return false; if (sees && dist < 30) h.blind = 0; else h.blind += dt; h.awayT = dist > 52 ? h.awayT + dt : 0;
    h.off = !alive || h.awayT > 2 || h.blind > 28 || (!inside && dist > 22); return !h.off;   // (they know where he is for a while without seeing him; out of their woods they don't follow him far)
}

} // namespace mc
