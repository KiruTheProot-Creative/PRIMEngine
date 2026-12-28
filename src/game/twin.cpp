// twin.cpp : see twin.h
#include "twin.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace mc {

static const double PI = 3.14159265358979, D = PI / 180, F = 1 / 24.0;
const char* actName(Deed a) { static const char* n[] = { "a cut", "a heavy cut", "a shield bash", "a parry", "his shield", "a roll to its left", "a roll to its right", "a step back", "a roll at it", "walking off", "a shot or a spell", "a drink" }; return n[std::clamp((int)a, 0, kActs - 1)]; }

// ---------------------------------------------------------------- habits
void Habits::saw(Moment m, Deed a, float w) {
    const int i = (int)m, k = (int)a; if (i < 0 || i >= kMoments || k < 0 || k >= kActs) return;
    auto add = [&](float* row) { for (int q = 0; q < kActs; q++) row[q] *= 1 - 0.07f * w; row[k] += w; }; w = std::clamp(w, 0.f, 1.f); add(r0(i)); add(r1(i, last)); add(r2(i, before, last)); before = last; last = k; seen += w;
}
void Habits::rhythm(double idle, float w) { if (idle < 0 || idle > 4) return; const float e = (float)idle - gap; gap += 0.25f * w * e; dev = std::clamp(dev + 0.25f * w * (std::fabs(e) - dev), 0.05f, 2.f); }
Guess Habits::guess(Moment m) const {   // from the coarse to the fine: each finer count only as far as there is something in it
    const int i = std::clamp((int)m, 0, kMoments - 1); Guess g; for (float& x : g.p) x = 1.f / kActs;
    auto mix = [&](const float* row, float k) { float n = 0; for (int q = 0; q < kActs; q++) n += row[q]; for (int q = 0; q < kActs; q++) g.p[q] = (row[q] + k * g.p[q]) / (n + k); };
    mix(r0(i), 3); mix(r1(i, last), 2); mix(r2(i, before, last), 1.5f); for (int q = 0; q < kActs; q++) if (g.p[q] > g.sure) { g.sure = g.p[q]; g.best = (Deed)q; } return g;
}
std::string Habits::text() const {
    std::ostringstream o; o << "1 " << seen << " " << last << " " << before << " " << gap << " " << dev; auto put = [&](int kind, int a, int b, int c, float v) { if (v > 0.05f) o << " " << kind << " " << a << " " << b << " " << c << " " << std::round(v * 100) / 100; };
    for (int i = 0; i < kMoments; i++) { for (int k = 0; k < kActs; k++) put(i, -1, -1, k, r0(i)[k]); for (int a = 0; a <= kActs; a++) { for (int k = 0; k < kActs; k++) put(i, -1, a, k, r1(i, a)[k]); for (int b = 0; b <= kActs; b++) for (int k = 0; k < kActs; k++) put(i, b, a, k, r2(i, b, a)[k]); } } return o.str();
}
bool Habits::read(const std::string& t) {
    *this = Habits{}; std::istringstream l(t); int v = 0; if (!(l >> v) || v != 1) return false; float n = 0, ga = 0, de = 0; int a = 0, b = 0; if (!(l >> n >> a >> b >> ga >> de) || a < 0 || a > kActs || b < 0 || b > kActs) return false; seen = n; last = a; before = b; gap = std::clamp(ga, 0.f, 4.f); dev = std::clamp(de, 0.05f, 2.f);
    int i, p, q, k; float x; while (l >> i >> p >> q >> k >> x) { if (i < 0 || i >= kMoments || k < 0 || k >= kActs || p < -1 || p > kActs || q < -1 || q > kActs || !(x >= 0 && x < 1000)) continue; if (q < 0) r0(i)[k] = x; else if (p < 0) r1(i, q)[k] = x; else r2(i, p, q)[k] = x; } return true;
}

static bool helplessOf(const HeroSeen& h) { return h.helpless || h.drinking || h.parryOver || (h.move != Move::None && h.piece == Piece::Recover && h.t > 0.04f); }
static bool isLight(Move m) { return m == Move::Light1 || m == Move::Light2 || m == Move::Light3 || m == Move::Light4 || m == Move::Light5; }
bool ActWatch::step(const HeroSeen& n, V3 from, double dt, Deed& a) {
    const HeroSeen w = was; was = n; waited = -1; if (!any) { any = true; return false; } const double free = idle; idle = n.move == Move::None && !n.rolling && !n.parrying && !n.parryOver && !n.helpless ? idle + dt : 0;
    if (n.move != Move::None && (n.move != w.move || (n.piece == Piece::Windup && w.piece != Piece::Windup))) { a = n.move == Move::Heavy ? Deed::Heavy : n.move == Move::Bash ? Deed::Bash : Deed::Light; quiet = 0; if (w.move == Move::None && a != Deed::Bash) waited = free; if (n.move != Move::Heavy || !isLight(w.move) || w.piece != Piece::Windup) return true; a = Deed::Heavy; return true; }
    if (n.rolling && !w.rolling) {
        V3 to{ from.x - n.pos.x, 0, from.z - n.pos.z }; const double l = std::max(1e-6, std::hypot(to.x, to.z)); to = to * (1 / l); const double in = n.rollWay.x * to.x + n.rollWay.z * to.z, sd = n.rollWay.x * -to.z + n.rollWay.z * to.x;   // (sd > 0: to the right as seen from `from`, looking at him)
        a = in > 0.6 ? Deed::RollIn : in < -0.6 ? Deed::RollBack : sd > 0 ? Deed::RollRight : Deed::RollLeft; quiet = 0; return true;
    }
    if (n.parrying && !w.parrying) { a = Deed::Parry; quiet = 0; return true; } if (n.blocking && !w.blocking) { a = Deed::Block; quiet = 0; return true; }
    if (n.drinking && !w.drinking) { a = Deed::Drink; quiet = 0; return true; } if (n.aiming && !w.aiming) { a = Deed::Shoot; quiet = 0; return true; }
    quiet += dt; const V3 d{ n.pos.x - from.x, 0, n.pos.z - from.z }; const double l = std::max(0.1, std::hypot(d.x, d.z)), v = (n.vel.x * d.x + n.vel.z * d.z) / l; away = v > 1.8 && !n.rolling && n.move == Move::None ? away + dt : 0;
    if (away > 0.45 && quiet > 1.5) { a = Deed::Retreat; quiet = 0; away = 0; return true; }
    return false;
}

// ---------------------------------------------------------------- his body
static double lenOf(const MeshModel& m, const std::string& c) { const int k = m.findClip(c); return k < 0 ? 0.2 : std::max(0.02, (double)m.clips[k].length); }
bool twinFits(const MeshModel& m) { if (m.parts.empty() || m.findClip("idle") < 0) return false; for (const char* c : { "ss_light_1_windup", "ss_light_1_strike", "ss_light_1_recover" }) if (m.findClip(c) < 0) return false; return true; }
double twinReach(const TwinRules& r) { return 24 * r.pxBlocks + 0.3; }
float twinDamage(Move m) { switch (m) { case Move::Light1: case Move::Light2: return 0.5f; case Move::Light3: return 0.65f; case Move::Light4: return 0.6f; case Move::Light5: return 1; case Move::Heavy: return 1.2f; case Move::Bash: return 0.12f; default: return 0; } }
void Twin::start(const MeshModel&, const HeroClips&, const CombatClips& c, const TwinRules& r, uint32_t seed) { *this = Twin{}; rng = seed * 2654435761u | 1; cuts = c; stam.reset(std::max(1.f, r.stamina)); ready = true; think = 0.2; strafe = rnd() < 0.5f ? -1 : 1; }
void Twin::stop() { combatCancel(cut); cut.guard = CombatState::Off; cut.wAct = 0; cut.last.clear(); body = HeroState{}; keys = was = TwinKeys{}; plan = Look; more = 0; think = 0.1; tap = 0; answerAt = -1; answer = 0; blockT = 0; }
Moment Twin::moment(double dist) const {
    if (cut.move == Move::Heavy && cut.piece != Piece::Recover) return Moment::WindingHeavy; if (cut.move != Move::None) return cut.piece == Piece::Recover ? Moment::After : Moment::Winding; return dist > 4.5 ? Moment::Far : Moment::Near;
}
Moment enemyMoment(const EnemyDef& d, const EnemyRun& r, double dist) {
    if (r.st == EnemyState::Attack) { const bool heavy = r.atk >= 0 && r.atk < (int)d.attacks.size() && d.attacks[r.atk].heavy; return r.piece == 2 ? Moment::After : heavy ? Moment::WindingHeavy : Moment::Winding; } return dist > 4.5 ? Moment::Far : Moment::Near;
}
const HeroSeen& Twin::seen(double late) const { static const HeroSeen none; if (past.empty()) return none; for (size_t i = past.size(); i-- > 0;) if (clock - past[i].first >= late) return past[i].second; return past.front().second; }

std::vector<double> Twin::move(const MeshModel& m, const HeroClips& base, const TwinRules& R, const TwinSenses& s, EnemyRun& run, double dt) {
    const std::string want = R.two ? "gs_" : R.shield ? "ss_" : "sw_"; const std::string use = heroHasWeaponMoves(m, want) ? want : std::string(); const bool lock = keys.lock;
    if (setLock != (int)lock || use != set) { set = use; setLock = lock; clips = heroClipSet(m, base, set, lock); }
    const double h = s.heading * D; const V3 fw{ std::sin(h), 0, std::cos(h) }, rt{ fw.z, 0, -fw.x };
    if (keys.dodge && !was.dodge && !body.rolling && !body.locked && cut.canCancel && stam.can(R.roll, R.limits)) {   // as the hero's own key: sideways, back, else ahead
        int dir = 0; if (std::fabs(keys.side) > std::fabs(keys.ahead)) dir = keys.side > 0 ? 1 : -1; else if (keys.ahead <= 0) dir = m.findClip(clips.dodgeBack) >= 0 ? 2 : 0;
        combatCancel(cut); if (heroRoll(m, clips, body, dir)) { rollA = dir == 2 ? -1 : dir == 0 ? 1 : 0; rollS = dir == 2 ? 0 : dir; stam.spend(dir == 2 ? R.backstep : R.roll); rolls++; more = 0; }
    }
    HeroInput hi; hi.fwd = dot(s.vel, fw); hi.side = dot(s.vel, rt); hi.lockedOn = lock; hi.sprinting = keys.sprint; hi.moveInput = keys.ahead != 0 || keys.side != 0; hi.anyInput = true; hi.pxBlocks = R.pxBlocks; hi.dt = (float)dt;
    std::vector<double> pose = heroPose(m, clips, body, hi);
    CombatInput ci; ci.armed = true; ci.shield = R.shield || R.two; ci.attack = keys.attack; ci.block = keys.block; ci.parry = keys.parry && R.shield && !R.two; ci.bash = keys.bash && R.shield && !R.two; ci.moving = body.wMove; ci.stance = set.empty() || lock; ci.dt = (float)dt;
    if (body.rolling || body.locked) ci.attack = ci.block = ci.parry = ci.bash = false; if (!stam.can(1, R.limits)) { ci.attack = ci.attack && cut.move != Move::None; ci.bash = false; }
    CombatClips cc = cuts; if (!set.empty() && m.findClip(set + "guard") >= 0) cc.guard = set + "guard"; combatUpdate(m, cc, cut, ci, pose);
    if (cut.move != Move::None && (cut.swing != swingSeen || cut.move != moveSeen)) {   // (a swing's stamina, as the hero pays it)
        const bool fresh = cut.swing != swingSeen; float cost = cut.move == Move::Heavy ? R.heavy : cut.move == Move::Bash ? R.bash : R.light; if (!fresh && cut.move == Move::Heavy && moveSeen != Move::Heavy) cost = std::max(0.f, R.heavy - R.light);
        if (fresh || cut.move == Move::Heavy) stam.spend(cost); if (fresh) attacks++; swingSeen = cut.swing; moveSeen = cut.move;
    } else if (cut.move == Move::None) moveSeen = Move::None;
    const bool runs = !lock && keys.ahead > 0 && !body.rolling && !body.locked && !cut.busy; const bool sprint = runs && keys.sprint && stam.canSprint(R.limits);
    stam.update((float)dt, sprint, cut.blocking, R.run, R.regen, R.delay);
    // how he moves: the clips and the keys, as enemyWalk wants it (model pixels a second)
    run.ahead = run.side = run.turn = 0; run.face = true; const double per = dt > 1e-6 ? 1 / dt : 0;
    if (body.rolling) { const double v = body.rollMove * per / R.pxBlocks; run.ahead = v * rollA; run.side = v * rollS; }
    else if (cut.move != Move::None) { run.ahead = cut.stepPx * per; run.turn = cut.piece == Piece::Windup ? 420 : 0; }   // (never turning while he strikes)
    else if (body.locked || cut.busy) run.turn = cut.busy ? 200 : 0;
    else if (runs) { run.face = false; run.ahead = (sprint ? R.sprint : R.walk) / R.pxBlocks; run.turn = 600; }
    else if (lock) { const double l = std::max(1.0, (double)std::hypot(keys.ahead, keys.side)), v = R.target / R.pxBlocks / l * (cut.blocking ? 0.7 : 1); run.ahead = keys.ahead * v; run.side = keys.side * v; run.turn = 520; }
    run.active = cut.active; was = keys; return pose;
}

// ---------------------------------------------------------------- his mind
void Twin::mind(const MeshModel& m, const TwinRules& R, const TwinSenses& s, const Habits& hb, double dt) {
    clock += dt; past.push_back({ clock, s.hero }); while (past.size() > 2 && clock - past[1].first > 0.8) past.pop_front();
    const HeroSeen& h = seen(s.late); const TwinKeys old = keys; keys = TwinKeys{}; flee = false; planT += dt; think -= dt; aimT = std::max(0.0, aimT - dt); if (aimT <= 0) aim = 0; blockT = std::max(0.0, blockT - dt);
    // where he is now, as far as one can tell from a moment ago
    const V3 now = h.pos + V3{ h.vel.x, 0, h.vel.z } * std::min(s.late, 0.35); V3 to{ now.x - s.me.x, 0, now.z - s.me.z }; const double dist = std::hypot(to.x, to.z), reach = twinReach(R), l = std::max(1e-6, dist);
    const double off = std::remainder(std::atan2(to.x, to.z) / D - s.heading, 360.0); const bool facesMe = -(std::sin(h.yaw) * to.x + std::cos(h.yaw) * to.z) / l > 0.3; const bool guard = R.shield || R.two, shield = R.shield && !R.two;
    const Guess near = hb.guess(dist > 4.5 ? Moment::Far : Moment::Near), wind = hb.guess(Moment::Winding), after = hb.guess(Moment::After);
    auto go = [&](Plan p) { plan = p; planT = 0; }; auto sprintTo = [&](bool fast) { keys.lock = false; keys.ahead = 1; keys.sprint = fast && stam.value > 25; };
    const double windup1 = lenOf(m, cuts.move[(int)Move::Light1].windup); const float w = (float)std::clamp(s.wits, 0.0, 1.0);
    if (!s.alive || !s.sees) { if (cut.move == Move::None && !body.rolling && s.alive) sprintTo(false); go(Look); return; }

    idle = h.move == Move::None && !h.rolling && !h.parrying && !h.parryOver && !h.helpless ? idle + dt : 0; const double freeFor = idle > 0 ? idle + s.late : 0, until = hb.gap - freeFor;   // (his next cut: in about this long)
    const float cuts2 = near.of(Deed::Light) + near.of(Deed::Heavy); const bool knows = hb.seen > 4 && w > 0.3f, due = knows && idle > 0 && cuts2 > 0.35f && until < hb.dev * 0.7 + 0.12 && until > -hb.dev * 1.5 - 0.3, safe = knows && (until > windup1 + 0.2 + hb.dev * 0.5 || cuts2 < 0.25f);
    // ---- his cut is coming: seen (too late for the quick ones), or known before
    const bool cutting = h.move != Move::None && h.move != Move::Bash && h.piece != Piece::Recover; const int which = cutting ? h.swing * 16 + (int)h.move : -1;
    const bool free = cut.canCancel && !body.rolling && !body.locked;
    if (cutting && facesMe && dist < reach + 1.1 && which != answered && h.piece == Piece::Windup) {
        answered = which; const double left = lenOf(m, cuts.move[(int)h.move].windup) - h.t - s.late;   // (until his blade is out)
        const float exp = hb.guess(Moment::Near).of(h.move == Move::Heavy ? Deed::Heavy : Deed::Light); float o[6] = { 0.45f + (1 - w) * 2, 0, guard ? 0.9f : 0, 0.9f, 0.5f, 0 };
        if (shield && left > 0.05) o[1] = 0.35f + w * (h.move == Move::Heavy ? 1.2f : 1.6f * exp + 0.3f); if (h.move == Move::Heavy && left > windup1 + 0.12 && dist < reach) o[5] = 1.4f * w; if (stam.value < R.roll) o[3] = o[4] = 0;
        float sum = 0; for (float x : o) sum += x; float q = rnd() * sum; int k = 0; while (k < 5 && (q -= o[k]) > 0) k++;
        if (free && plan != Wait && k > 0) { answer = k; answerAt = clock + std::max(0.0, k == 1 ? left - 0.10 : k == 3 ? left - 0.19 : k == 4 ? left - 0.10 : 0.0); foresaw = false; }
    }
    if (answer && clock >= answerAt) {
        const int k = answer; if (clock > answerAt + 0.5) answer = 0;
        else if (free) {
            answer = 0; if (k == 1 && shield) { keys.parry = true; parries++; foreseen += foresaw; go(Look); think = 0.3; return; }
            if (k == 2 && guard) { blockT = 0.45 + rnd() * 0.35; blocks++; }
            if ((k == 3 || k == 4) && !old.dodge) { keys.dodge = true; if (k == 3) keys.side = rnd() < 0.5f ? 1.f : -1.f; else keys.ahead = -1; foreseen += foresaw; go(Look); think = 0.45; return; }
            if (k == 5 && !old.attack) { keys.attack = true; tap = 0.04; more = 1; go(Tap); return; }
        }
    }
    if (blockT > 0 && cut.move == Move::None) keys.block = true;

    // ---- in the middle of something
    if (plan == Tap || plan == Hold) {   // the button: tapped, or held until the cut has turned heavy
        tap -= dt; keys.attack = plan == Hold ? cut.move != Move::Heavy && planT < 0.8 : tap > 0; if (!keys.attack && planT > 0.12) go(Look);
        if (cut.move != Move::None || keys.attack) return;
    }
    if (cut.move != Move::None) {   // cutting: the next one of the run, turned to where he will have rolled
        if (cut.piece == Piece::Windup) { if (aimT <= 0 && wind.roll() > 0.4f && w > rnd()) { const double side = wind.of(Deed::RollRight) - wind.of(Deed::RollLeft); if (std::fabs(side) > 0.15) { aim = side > 0 ? 28 : -28; aimT = 0.7; foreseen++; } } return; }
        const bool open = h.rolling || h.helpless || h.move != Move::None || h.drinking; if (cut.piece == Piece::Strike && more > 0 && !old.attack && stam.value > R.light + 24 * w && dist < reach + (h.rolling ? 1.6 : 0.5) && !(h.parrying && w > 0.3) && (!h.blocking || open || rnd() < 0.5f)) { keys.attack = true; more--; tap = 0.04; }
        else if (cut.piece == Piece::Recover && cut.canCancel && left != cut.swing) {   // done: once, right when it can be: a raised shield pushed aside; or away, before he strikes back, if that is what he does
            left = cut.swing; if (rnd() > 0.15f + 0.85f * w) return; if (shield && h.blocking && dist < reach + 0.3 && stam.value > R.bash) { keys.bash = true; bashes++; go(Look); think = 0.1; return; }
            if (stam.value > R.backstep && !helplessOf(h) && (after.of(Deed::Light) + after.of(Deed::Heavy) > 0.3f || cuts2 > 0.5f) && dist < reach + 1) { keys.dodge = true; keys.ahead = -1; foreseen++; think = 0.3; go(Look); }
        }
        return;
    }
    if (body.rolling || body.locked || cut.busy) return;

    // ---- free: him first, if he is open now
    const bool helpless = helplessOf(h); const bool mayCut = s.may && (s.start || helpless) && std::fabs(off) < 40 && !old.attack;
    if (helpless && s.may && dist < 6 && stam.value > R.light + 4) {
        blockT = 0; keys.block = false; if (dist > reach) { sprintTo(dist > reach + 0.8); return; }
        if (mayCut) { const bool lots = h.helpless || h.drinking; if (lots && stam.value > R.heavy && rnd() < 0.5f) { keys.attack = true; more = 0; go(Hold); } else { keys.attack = true; tap = 0.04; more = 2 + (rnd() < 0.5f); go(Tap); } return; }
    }
    if (plan == Breathe) {   // out of breath: off, facing him again once he is far enough
        if (stam.value > stam.max * 0.75f || planT > 3.5) go(Look); else if (dist < reach + 2.2) { keys.lock = false; keys.ahead = 1; flee = true; return; } else { keys.side = (float)strafe; return; }
    }
    if (stam.value < stam.max * (0.1f + 0.22f * w)) { go(Breathe); if (stam.value > R.backstep && dist < reach + 0.5) { keys.dodge = true; keys.ahead = -1; } return; }
    // an arrow or a spell on its way: aside, now and then at him
    if (h.aiming && dist > 3 && !old.dodge && stam.value > R.roll + 20 && rnd() < w * dt * 1.8) { keys.dodge = true; if (rnd() < 0.7f) keys.side = rnd() < 0.5f ? 1.f : -1.f; else keys.ahead = 1; return; }
    if (!s.may) {   // others are at him: his place round him
        if (std::fabs(s.arc) > 1.3 || dist > s.ring + 1.6) { sprintTo(false); return; } keys.ahead = dist < s.ring - 0.5 ? -1.f : dist > s.ring + 0.5 ? 1.f : 0.f; if (!keys.ahead) keys.side = (float)s.drift; return;
    }
    if (plan == Wait) {   // sure of a cut: the parry, a little before it can be seen
        if (planT > tap) { if (shield && dist < reach + 1) { keys.parry = true; parries++; foreseen++; think = 0.45; } go(Look); return; } keys.side = (float)strafe * 0.6f; return;
    }
    if (plan == Cover) {   // behind the shield while it has to come; it hits, and he strikes back (h.piece Recover: above)
        keys.block = true; if (planT > 0.4 + hb.dev || (h.move != Move::None && h.piece == Piece::Recover)) { go(Look); think = 0; } return;
    }
    if (plan == Bait) {   // to the edge of his reach, where a cut looks worth it and falls short; then he is open (helpless: above)
        if (planT > 1.0) { go(Look); think = 0; } if (dist < reach + 0.55) { if (dist < reach + 0.35 && !old.dodge && stam.value > R.backstep + 20) { keys.dodge = true; keys.ahead = -1; } else keys.ahead = -1; } else keys.ahead = dist > reach + 0.95 ? 1.f : 0.f; keys.side = keys.ahead ? 0.f : (float)strafe * 0.6f; return;
    }
    if (plan == Go) {   // up to him, then the cut he had in mind
        if (dist > reach + 2.5 || planT > 2.5) { go(Look); think = 0; } else if (dist > reach) { if (dist > reach + 0.7 || h.vel.x * to.x + h.vel.z * to.z > 0.6 * l) sprintTo(dist > reach + 1.6); else keys.ahead = 1; return; }
        else if (mayCut) { const bool heavy = more < 0; keys.attack = true; if (heavy) { more = 0; go(Hold); } else { tap = 0.04; go(Tap); } return; } else return;
    }
    if (dist > reach + 2.2) { sprintTo(dist > 6 || (dist > 3.5 && near.of(Deed::Drink) + near.of(Deed::Shoot) + near.of(Deed::Retreat) > 0.4f)); think = std::min(think, 0.15); return; }
    if ((strafeT -= dt) <= 0) { strafeT = 0.6 + rnd() * 1.1; strafe = rnd() < 0.5f ? -1 : 1; }
    if (think > 0) { keys.side = (float)strafe; keys.ahead = dist > reach + 1.3 ? 1.f : dist < reach + (cuts2 > 0.35f ? 0.8 : 0.2) ? -1.f : 0.f; if (due && dist < reach + 0.7) think = 0; return; }

    // ---- a decision: what is each worth against what he will most likely do now, and against what he does when a cut comes
    think = 0.18 + rnd() * 0.3; auto P = [&](Deed a) { return near.of(a); }; auto Q = [&](Deed a) { return wind.of(a); }; enum { CIRCLE, LIGHT, HEAVY, BASH, PARRY, BAIT, COVER, STEP, N };
    float v[N]; v[CIRCLE] = 0.35f;
    v[LIGHT] = 1 + 1.5f * P(Deed::Drink) + 1.2f * P(Deed::Shoot) + P(Deed::Heavy) + 0.4f * P(Deed::Retreat) - 0.6f * P(Deed::Light) - 0.6f * P(Deed::Block) - 4 * Q(Deed::Parry) - 0.5f * Q(Deed::Block) - 0.5f * Q(Deed::RollBack);
    v[HEAVY] = 0.45f + 1.2f * P(Deed::Drink) + 0.7f * P(Deed::Block) + 3 * Q(Deed::Parry) + 0.8f * Q(Deed::Block) + 0.5f * wind.roll() - 1.5f * P(Deed::Light) - P(Deed::Heavy);
    v[BASH] = shield ? 0.1f + 2.6f * P(Deed::Block) + 0.6f * Q(Deed::Block) + (h.blocking ? 1.6f : 0) - P(Deed::Light) : -9;
    v[PARRY] = shield && dist < reach + 0.9 ? -0.5f + 2.6f * P(Deed::Light) + 1.2f * P(Deed::Heavy) : -9; v[BAIT] = -0.1f + 1.1f * P(Deed::Light) + 1.4f * P(Deed::Heavy) - (dist < reach + 0.4 ? 0.8f : 0) + 0.4f * near.roll();
    const bool in = dist < reach + 0.7; if (safe) { v[LIGHT] += 1.1f; v[HEAVY] += until > 0.8 ? 0.8f : 0; } if (stam.value < 50) { v[LIGHT] -= w; v[HEAVY] -= w; v[BAIT] -= w; } if (due) { v[LIGHT] -= 1; v[HEAVY] -= 1.2f; v[CIRCLE] -= 0.6f; v[PARRY] += 0.5f + 0.5f * (hb.dev < 0.25f); v[BAIT] += 0.2f; } else v[PARRY] -= 1.2f;
    v[COVER] = guard && in ? (due ? 1.1f : -0.2f) + 1.5f * cuts2 : -9; v[STEP] = in ? (guard ? -0.8f : 0) + (due ? 0.6f : -0.8f) + 1.3f * cuts2 : -9; v[LIGHT] += 0.8f * wind.roll() + 0.5f * near.roll();   // (he who only rolls is out of breath soon: keep at him)
    if (stam.value < R.roll + 15) v[STEP] -= 2; if (stam.value < R.heavy + 10) v[HEAVY] -= 2; if (stam.value < R.roll + 20) v[BAIT] -= 2; int best = 0; float top = -1e9f; for (int k = 0; k < N; k++) { const float x = v[k] * (0.35f + 0.65f * w) + (rnd() + rnd() - 1) * (1.5f - w); if (x > top) { top = x; best = k; } }
    switch (best) {
    case LIGHT: more = std::min(4, 1 + (int)(rnd() * 2.6f) + (Q(Deed::Block) < 0.3f && stam.value > 70)); go(Go); break;
    case HEAVY: more = -1; go(Go); break;
    case BASH: if (dist < reach) { keys.bash = true; bashes++; think = 0.25; go(Look); } else { keys.ahead = 1; think = 0.05; } break;
    case PARRY: tap = std::clamp(until + (rnd() - 0.5) * hb.dev, 0.02, 0.5); go(Wait); break;
    case COVER: blocks++; foreseen++; go(Cover); keys.block = true; break;
    case STEP: keys.dodge = true; keys.ahead = -1; foreseen++; think = 0.3; go(Look); break;
    case BAIT: baits++; go(Bait); break;
    default: keys.side = (float)strafe; break;
    }
}

}
