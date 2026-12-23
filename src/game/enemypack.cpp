#include "enemypack.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const double PI = 3.14159265358979;
static double wrap(double a) { return std::remainder(a, 2 * PI); }
static bool inFight(EnemyState s) { return s != EnemyState::Idle && s != EnemyState::Home && s != EnemyState::Collapse && s != EnemyState::Pile && s != EnemyState::Finished; }
static bool canAct(EnemyState s) { return s == EnemyState::Chase || s == EnemyState::Guard || s == EnemyState::Attack; }

std::map<uint32_t, PackOrder> EnemyPack::step(const std::vector<PackFoe>& foes, V3 hero, double look, bool open, const Clear& sees, const Clear& room, double dt) {
    std::map<uint32_t, PackOrder> out; for (auto& kv : mind) kv.second.seen = false;
    std::vector<const PackFoe*> f; for (const PackFoe& q : foes) { mind[q.id].seen = true; out[q.id].goal = hero; if (inFight(q.st)) f.push_back(&q); }
    for (auto it = mind.begin(); it != mind.end();) it = it->second.seen ? std::next(it) : mind.erase(it);
    fighting = (int)f.size(); attacking = 0; sinceStart += dt; sincePair += dt; if (f.empty()) { peak = 0; sinceStart = 9; } peak = std::max(peak, fighting);
    if ((driftT -= dt) <= 0) { driftT = 3 + (next % 5); drift = -drift; }
    // the alarm: friends nearby wake, the near ones first
    for (const PackFoe& q : foes) if (q.st == EnemyState::Idle) {
        Mind& m = mind[q.id]; double best = 1e9; const PackFoe* by = nullptr; for (const PackFoe* o : f) { const double l = length(o->pos - q.pos); if (l < o->call && l < best) { best = l; by = o; } }
        if (!by) { m.call = 0; continue; } m.call += dt; if (m.call < 0.25 + best * 0.06) continue;
        if (sees(by->pos, q.pos)) out[q.id].called = true; else m.call = -0.5;
    }
    // who has a turn, and whose is over
    int holds = 0; for (const PackFoe* q : f) {
        Mind& m = mind[q->id]; const bool att = q->st == EnemyState::Attack; if (att && !m.was) { sinceStart = 0; m.warn = -1; }
        if (m.token) { m.tokenT += dt; if ((m.was && !att) || !canAct(q->st) || (!att && m.tokenT > 5)) { m.token = false; m.wait = 0; } }
        m.was = att; attacking += att; holds += m.token; if (!m.token) m.wait += dt;
    }
    for (auto& kv : mind) if (kv.second.token && std::none_of(f.begin(), f.end(), [&](const PackFoe* q) { return q->id == kv.first; })) kv.second.token = false;
    if (f.size() == 1) {   // alone: as he pleases. The last of a group goes wild, or careful
        PackOrder& o = out[f[0]->id]; if (peak > 1) o.mood = f[0]->atOnce >= 3 ? 0.3 : 1.7; return out;
    }
    if (f.empty()) return out;
    // places: evenly round him, in the order they stand in already, turned so that all together walk the least
    std::vector<std::pair<double, const PackFoe*>> by; for (const PackFoe* q : f) by.push_back({ std::atan2(q->pos.x - hero.x, q->pos.z - hero.z), q });
    std::sort(by.begin(), by.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first < b.first : a.second->id < b.second->id; });
    const double each = 2 * PI / by.size(); double sx = 0, cx = 0; for (size_t i = 0; i < by.size(); i++) { sx += std::sin(by[i].first - i * each); cx += std::cos(by[i].first - i * each); } const double turn = std::atan2(sx, cx);
    for (size_t i = 0; i < by.size(); i++) {
        const PackFoe& q = *by[i].second; PackOrder& o = out[q.id]; Mind& m = mind[q.id]; o.together = true; o.drift = drift;
        const double off = wrap(turn + i * each - by[i].first), far = std::hypot(q.pos.x - hero.x, q.pos.z - hero.z), a = by[i].first + std::clamp(off, -0.8, 0.8), R = q.ring;
        const V3 at{ hero.x + std::sin(a) * R, q.pos.y, hero.z + std::cos(a) * R }; o.arc = off * R; o.goal = at;
        if ((m.roomT -= dt) <= 0) { m.roomT = 0.3; m.clear = room(hero, { at.x, hero.y, at.z }); }
        if (!m.clear) { o.arc = 0; o.goal = far > R ? hero : q.pos; }   // (no room to spread out, a narrow way: behind each other)
    }
    // a turn for whoever is ready: in his place or tired of waiting; the first one just comes
    const PackFoe* pick = nullptr; double best = 1e9;
    for (const PackFoe* q : f) {
        const Mind& m = mind[q->id]; if (m.token || !canAct(q->st) || holds >= q->atOnce) continue; const double d = length(q->pos - hero);
        const bool wild = q->atOnce >= 3, ready = holds == 0 || open || std::fabs(out[q->id].arc) < 1.2 || m.wait > (wild ? 1.6 : 3); if (!ready) continue;
        if (holds > 0 && !wild && !open && sincePair < 5) continue;   // (two at once: now and then)
        const double score = d - m.wait * 0.8; if (score < best) { best = score; pick = q; }
    }
    if (pick) { Mind& m = mind[pick->id]; m.token = true; m.tokenT = 0; m.warn = -1; if (holds > 0) sincePair = 0; holds++; }
    // the moment: never two in the same instant, and from behind only after a sound
    std::vector<const PackFoe*> can; for (const PackFoe* q : f) {
        Mind& m = mind[q->id]; PackOrder& o = out[q->id]; o.may = m.token; o.start = false; if (m.token) o.goal = hero; if (!m.token || q->st != EnemyState::Guard) continue;
        const double a = std::fabs(wrap(std::atan2(q->pos.x - hero.x, q->pos.z - hero.z) - look));
        if (a > 1.75) { if (m.warn < 0) { m.warn = 0; o.warn = true; } else m.warn += dt; if (m.warn < 0.45) continue; } else m.warn = -1;
        can.push_back(q);
    }
    if ((turnT += dt) > 0.12) { turnT = 0; next++; }
    if (!can.empty()) { const PackFoe* q = can[next % can.size()]; const double gap = q->atOnce >= 3 ? 0.45 : 0.6; if (sinceStart >= gap) out[q->id].start = true; }
    return out;
}

}
