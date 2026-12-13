// combat.cpp : see combat.h
#include "combat.h"
#include <algorithm>
#include <cmath>

namespace mc {

CombatClips::CombatClips() {
    auto set = [&](Move mv, const char* base, int a, int b) {
        MoveClips& k = move[(int)mv]; std::string s = base;
        k.windup = s + "_windup"; k.strike = s + "_strike"; k.recover = s + "_recover"; k.activeFrom = a; k.activeTo = b;
    };
    set(Move::Light1, "ss_light_1", 1, 4); set(Move::Light2, "ss_light_2", 1, 4); set(Move::Light3, "ss_light_3", 2, 4);
    set(Move::Heavy, "ss_heavy", 1, 4); set(Move::Bash, "ss_bash", 1, 3);
}
const char* moveName(Move m) {
    static const char* n[] = { "-", "Light 1", "Light 2", "Light 3", "Heavy", "Shield bash" };
    int i = (int)m; return i >= 0 && i < (int)Move::COUNT ? n[i] : "?";
}

static float approach(float v, float to, float rate, float dt) { float d = to - v, s = rate * dt; return std::fabs(d) <= s ? to : v + (d > 0 ? s : -s); }
static void mixW(std::vector<double>& a, const std::vector<double>& b, double wUpper, double wLower, const std::vector<char>& upper) {   // a toward b; turns the short way round
    if (b.size() != a.size()) return;
    for (size_t i = 0; i < a.size(); i++) {
        double w = std::min(1.0, (size_t)(i / 9) < upper.size() && upper[i / 9] ? wUpper : wLower); if (w <= 0) continue;
        double d = b[i] - a[i]; if (i % 9 >= 3 && i % 9 < 6) d = std::remainder(d, 360.0); a[i] += d * w;
    }
}
static float lenOf(const MeshModel& m, int c) { return c >= 0 && c < (int)m.clips.size() ? std::max(0.01f, m.clips[c].length) : 0.f; }
static std::vector<double> at(const MeshModel& m, int c, float t, bool loop) {
    float L = std::max(0.01f, lenOf(m, c)), tt = loop ? std::fmod(std::fmod(t, L) + L, L) : std::clamp(t, 0.f, L);
    return m.pose(c, tt);
}

std::vector<char> upperBody(const MeshModel& m) {
    std::vector<char> up(m.parts.size(), 0); int torso = -1;
    for (int i = 0; i < (int)m.parts.size() && torso < 0; i++) if (m.parts[i].name == "torso") torso = i;
    for (const char* n : { "torso", "chest", "spine" }) for (int i = 0; i < (int)m.parts.size() && torso < 0; i++) if (m.parts[i].name.find(n) != std::string::npos) torso = i;
    if (torso < 0) return up;
    for (int i = 0; i < (int)m.parts.size(); i++) for (int p = i, guard = 0; p >= 0 && guard < 64; p = m.parts[p].parentPart, guard++) if (p == torso) { up[i] = 1; break; }
    return up;
}

void combatCancel(CombatState& s) {
    if (s.move == Move::None && s.guard != CombatState::Parry && s.guard != CombatState::ParryRecover) return;
    if (!s.last.empty()) { s.from = s.last; s.xf = 0; }
    s.move = Move::None; s.next = Move::None; s.holding = false; s.wAct = 0;
    if (s.guard == CombatState::Parry || s.guard == CombatState::ParryRecover) s.guard = CombatState::Off;
}
void combatBlockHit(CombatState& s) { if (s.guard == CombatState::Block || s.guard == CombatState::BlockHit) { s.guard = CombatState::BlockHit; s.gt = 0; } }

void combatUpdate(const MeshModel& m, const CombatClips& c, CombatState& s, const CombatInput& in, std::vector<double>& pose) {
    const float dt = std::max(0.f, in.dt);
    bool aPress = in.attack && !s.attackPrev, pPress = in.parry && !s.parryPrev, bPress = in.bash && !s.bashPrev;
    s.attackPrev = in.attack; s.parryPrev = in.parry; s.bashPrev = in.bash;
    if (!in.attack) s.holding = false;
    s.active = false; s.busy = false; s.blocking = false; s.parryWindow = false;

    auto clipOf = [&](Move mv, Piece pc) { const MoveClips& k = c.move[(int)mv]; return m.findClip(pc == Piece::Windup ? k.windup : pc == Piece::Strike ? k.strike : k.recover); };
    auto has = [&](Move mv) { return mv != Move::None && clipOf(mv, Piece::Windup) >= 0 && clipOf(mv, Piece::Strike) >= 0 && clipOf(mv, Piece::Recover) >= 0; };
    auto cut = [&]() { if (!s.last.empty()) { s.from = s.last; s.xf = 0; } };   // (a sudden change: crossfade from what was shown)
    auto start = [&](Move mv) { if (!has(mv)) return false; s.move = mv; s.piece = Piece::Windup; s.t = 0; s.next = Move::None; return true; };
    auto chain = [](Move mv) { return mv == Move::Light1 ? Move::Light2 : mv == Move::Light2 ? Move::Light3 : Move::Light1; };
    bool parrying = s.guard == CombatState::Parry || s.guard == CombatState::ParryRecover;
    bool light = s.move == Move::Light1 || s.move == Move::Light2 || s.move == Move::Light3;
    s.canCancel = s.move == Move::None ? !parrying : s.piece == Piece::Recover && s.t >= c.cancelAfter;

    // the keys
    if (s.nextLife > 0) s.nextLife -= dt;
    if (aPress) {
        if (!in.armed) { s.next = Move::Light1; s.nextLife = 0.9f; s.holding = true; }   // (not drawn yet: it starts once the sword is in his hand)
        else if (s.move == Move::None && !parrying) { if (s.guard != CombatState::Off) { s.guard = CombatState::Off; cut(); } start(Move::Light1); s.holding = true; }
        else if (s.move != Move::None) {
            float lr = lenOf(m, clipOf(s.move, Piece::Recover));
            if ((s.move == Move::Light1 || s.move == Move::Light2) && (s.piece == Piece::Strike || (s.piece == Piece::Recover && s.t < c.queueUntil * lr))) s.next = chain(s.move);   // (chained: starts where the strike ends)
            else if (s.piece == Piece::Recover && s.t >= c.cancelAfter) { Move n = light ? chain(s.move) : Move::Light1; cut(); start(n); s.holding = true; }   // (later: cuts the recover)
        }
    }
    if (in.armed && s.move == Move::None && !parrying && s.next != Move::None && s.nextLife > 0) { Move n = s.next; cut(); start(n); }
    if (s.nextLife <= 0 && s.move == Move::None) s.next = Move::None;
    if (bPress && in.shield && s.canCancel && !parrying) { cut(); s.guard = CombatState::Off; start(Move::Bash); }
    if (pPress && in.shield && s.canCancel && !parrying) { cut(); s.move = Move::None; s.next = Move::None; s.guard = CombatState::Parry; s.gt = 0; }

    // the attack plays on, piece after piece
    std::vector<double> act;
    if (s.move != Move::None) {
        s.t += dt;
        for (int guard = 0; guard < 4 && s.move != Move::None; guard++) {
            float L = lenOf(m, clipOf(s.move, s.piece));
            if (s.t < L) break;
            if (s.piece == Piece::Windup) {
                if (s.holding && (s.move == Move::Light1 || s.move == Move::Light2 || s.move == Move::Light3) && has(Move::Heavy)) { cut(); start(Move::Heavy); s.holding = false; }   // (held through the windup: the heavy attack)
                else { s.piece = Piece::Strike; s.t -= L; s.swing++; }
            } else if (s.piece == Piece::Strike) {
                if (s.next != Move::None && has(s.next)) { Move n = s.next; float over = s.t - L; start(n); s.t = over; }   // (the next windup begins where this strike ends)
                else { s.piece = Piece::Recover; s.t -= L; }
            } else s.move = Move::None;
        }
        if (s.move != Move::None) {
            const MoveClips& k = c.move[(int)s.move];
            int cl = clipOf(s.move, s.piece);
            act = at(m, cl, s.t, false);
            s.busy = true;
            s.active = s.piece == Piece::Strike && s.t >= (k.activeFrom - 1) / 24.f && s.t < k.activeTo / 24.f + 1e-4f;
            s.canCancel = s.piece == Piece::Recover && s.t >= c.cancelAfter;
        } else s.canCancel = true;
    }

    // the shield: held up, a hit on it, a parry and its recover
    bool wantBlock = in.shield && in.block && s.move == Move::None;
    const int cBlock = m.findClip(c.block), cHit = m.findClip(c.blockHit), cParry = m.findClip(c.parry), cParryR = m.findClip(c.parryRecover);
    s.gt += dt;
    switch (s.guard) {
        case CombatState::Off: if (wantBlock && cBlock >= 0) { s.guard = CombatState::Block; s.gt = 0; } break;
        case CombatState::Block: if (!wantBlock) s.guard = CombatState::Off; break;
        case CombatState::BlockHit: if (s.gt >= lenOf(m, cHit)) s.guard = wantBlock ? CombatState::Block : CombatState::Off; break;
        case CombatState::Parry:
            if (cParry < 0 || s.gt >= lenOf(m, cParry)) { s.guard = CombatState::ParryRecover; s.gt = 0; }
            else s.parryWindow = s.gt >= (c.parryFrom - 1) / 24.f && s.gt < c.parryTo / 24.f + 1e-4f;
            break;
        case CombatState::ParryRecover: if (cParryR < 0 || s.gt >= lenOf(m, cParryR)) s.guard = CombatState::Off; break;
    }
    parrying = s.guard == CombatState::Parry || s.guard == CombatState::ParryRecover;
    if (parrying) { s.busy = true; s.canCancel = false; act = at(m, s.guard == CombatState::Parry ? cParry : cParryR, s.gt, false); if (cParry < 0) act.clear(); }

    // the poses: the stance (his upper body while he walks), the raised shield, then the attack or parry over everything
    const std::vector<char> up = upperBody(m);
    const float mv = std::clamp(in.moving, 0.f, 1.f);
    s.wGuard = approach(s.wGuard, in.armed && m.findClip(c.guard) >= 0 ? 1.f : 0.f, 6, dt); s.tGuard += dt;
    s.wBlock = approach(s.wBlock, s.guard == CombatState::Block || s.guard == CombatState::BlockHit ? 1.f : 0.f, 12, dt); s.tBlock += dt;
    s.blocking = (s.guard == CombatState::Block || s.guard == CombatState::BlockHit) && s.wBlock > 0.5f;
    std::vector<double> out = pose;
    if (s.wGuard > 0) mixW(out, at(m, m.findClip(c.guard), s.tGuard, true), s.wGuard, s.wGuard * (1 - mv), up);
    if (s.wBlock > 0 && cBlock >= 0) mixW(out, s.guard == CombatState::BlockHit && cHit >= 0 ? at(m, cHit, s.gt, false) : at(m, cBlock, s.tBlock, true), s.wBlock, s.wBlock * (1 - mv), up);
    bool acting = !act.empty();
    s.wAct = approach(s.wAct, acting ? 1.f : 0.f, acting ? 18.f : 8.f, dt);
    if (acting) s.last = act;   // (what the attack showed last: it fades out from there)
    if (s.wAct > 0 && s.last.size() == out.size()) { std::vector<char> all(up.size(), 1); mixW(out, acting ? act : s.last, s.wAct, s.wAct, all); }
    if (s.xf < 1 && s.from.size() == out.size()) {   // (crossfading out of a sudden change)
        s.xf = std::min(1.f, s.xf + dt / 0.1f); float k = s.xf * s.xf * (3 - 2 * s.xf);
        std::vector<double> f = s.from; std::vector<char> all(up.size(), 1); mixW(f, out, k, k, all); out = f;
    }
    if (!acting) s.last = out;
    pose = out;
}

double segmentDistance(V3 p0, V3 p1, V3 q0, V3 q1, V3* onP) {   // the closest two points of two segments
    V3 d1 = p1 - p0, d2 = q1 - q0, r = p0 - q0; double a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r), s = 0, t = 0;
    if (a < 1e-12 && e < 1e-12) { if (onP) *onP = p0; return length(p0 - q0); }
    if (a < 1e-12) t = std::clamp(f / e, 0.0, 1.0);
    else {
        double c = dot(d1, r);
        if (e < 1e-12) s = std::clamp(-c / a, 0.0, 1.0);
        else {
            double b = dot(d1, d2), den = a * e - b * b;
            s = den > 1e-12 ? std::clamp((b * f - c * e) / den, 0.0, 1.0) : 0.0;
            t = (b * s + f) / e;
            if (t < 0) { t = 0; s = std::clamp(-c / a, 0.0, 1.0); } else if (t > 1) { t = 1; s = std::clamp((b - c) / a, 0.0, 1.0); }
        }
    }
    V3 cp = p0 + d1 * s, cq = q0 + d2 * t; if (onP) *onP = cp; return length(cp - cq);
}
bool bladeHits(V3 a0, V3 a1, V3 b0, V3 b1, V3 feet, double height, double radius, V3* where) {
    V3 lo = feet + V3{ 0, radius, 0 }, hi = feet + V3{ 0, std::max(radius, height - radius), 0 };
    for (int i = 0; i <= 8; i++) {   // (the blade's sweep in steps: a fast swing never jumps over a body)
        double k = i / 8.0; V3 p = a0 + (b0 - a0) * k, q = a1 + (b1 - a1) * k, on;
        if (segmentDistance(p, q, lo, hi, &on) <= radius) { if (where) *where = on; return true; }
    }
    return false;
}
bool sphereHits(V3 c, double r, V3 feet, double height, double radius) {
    return segmentDistance(c, c, feet + V3{ 0, radius, 0 }, feet + V3{ 0, std::max(radius, height - radius), 0 }) <= r + radius;
}

const std::vector<FinisherDef>& finisherList() {
    static const std::vector<FinisherDef> f = {
        { "Kneel", "fin_kneel_hero", "fin_kneel_victim", 17.5f, { 0, 0, 5.6 } },                       // (the decapitation; he ends a step back)
        { "Shield and Blade", "fin_shieldblade_hero", "fin_shieldblade_victim", 17.0f, { 0, 0, -4.0 } } };   // (he ends a step forward)
    return f;
}
float moveDamage(Move m) { switch (m) { case Move::Light1: case Move::Light2: return 8; case Move::Light3: return 12; case Move::Heavy: return 25; case Move::Bash: return 4; default: return 0; } }
float moveStun(Move m) { switch (m) { case Move::Light1: case Move::Light2: return 20; case Move::Light3: return 30; case Move::Heavy: return 45; case Move::Bash: return 60; default: return 0; } }

bool TrainingDummy::hit(Move m, int swing, V3 at, double fromYawDeg) {
    if (swing == lastSwing || down > 0) return false;
    lastSwing = swing; float dmg = moveDamage(m);
    hp = std::max(0.f, hp - dmg); sinceHit = 0; flash = 0.15f;
    if (stunned <= 0) { stun += moveStun(m); if (stun >= 100) { stun = 0; stunned = stunTime; } }
    wobYaw = fromYawDeg; wobV += 160 + dmg * 6;   // (knocked back the way the hit went)
    pops.push_back({ dmg, 0, at });
    if (hp <= 0) { down = 4; stunned = 0; stun = 0; }
    return true;
}
void TrainingDummy::update(float dt) {
    sinceHit += dt; flash = std::max(0.f, flash - dt);
    if (stunned > 0) stunned = std::max(0.f, stunned - dt);
    if (sinceHit > 2 && stun > 0) stun = std::max(0.f, stun - 25 * dt);   // (left alone, the meter drains)
    if (down > 0) { down -= dt; if (down <= 0) { down = 0; hp = maxHp; lastSwing = -1; } }
    wobV += (-90 * wob - 9 * wobV) * dt; wob += wobV * dt;   // (a spring: it rocks back and settles)
    for (Pop& p : pops) p.age += dt;
    pops.erase(std::remove_if(pops.begin(), pops.end(), [](const Pop& p) { return p.age > 1.2f; }), pops.end());
}

}
