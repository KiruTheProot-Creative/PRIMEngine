// combat.cpp : see combat.h
#include "combat.h"
#include "physics.h"
#include "../core/json.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace mc {

CombatClips::CombatClips() {
    auto set = [&](Move mv, const char* base, int a, int b) {
        MoveClips& k = move[(int)mv]; std::string s = base;
        k.windup = s + "_windup"; k.strike = s + "_strike"; k.recover = s + "_recover"; k.activeFrom = a; k.activeTo = b;
    };
    set(Move::Light1, "ss_light_1", 1, 4); set(Move::Light2, "ss_light_2", 1, 4); set(Move::Light3, "ss_light_3", 2, 4);
    set(Move::Heavy, "ss_heavy", 1, 4); set(Move::Bash, "ss_bash", 1, 3);
    set(Move::Light4, "ss_light_4", 2, 4); set(Move::Light5, "ss_light_5", 1, 5);   // (v31: the thrust; the spin, cutting all the way round)
    set(Move::RiseSlam, "ss_rise_slam", 2, 4); set(Move::Spin, "ss_spin", 1, 8); set(Move::SprintCut, "ss_sprint_attack", 1, 4); set(Move::Counter, "ss_counter", 1, 3); set(Move::Charge, "ss_shield_charge", 2, 4);   // (v39, v40)
    move[(int)Move::Spin].windup = "ss_spin_charge"; move[(int)Move::Spin].hold = "ss_spin_hold"; move[(int)Move::Charge].windup = "ss_shield_charge_start"; move[(int)Move::Charge].hold = "ss_shield_charge_loop";
    move[(int)Move::RiseSlam].cancel = 10 / 24.f; move[(int)Move::SprintCut].cancel = move[(int)Move::Charge].cancel = 8 / 24.f; move[(int)Move::Counter].cancel = 5 / 24.f;
}
CombatClips greatswordClips(const MeshModel* m) {
    const int first = m ? m->findClip("gs_light_1_windup") : -1; const bool slow = first >= 0 && m->clips[first].length > 0.5f;   // (v41)
    CombatClips c; for (MoveClips& k : c.move) k = MoveClips{};
    auto set = [&](Move mv, const std::string& s, int a, int b) { MoveClips& k = c.move[(int)mv]; k.windup = s + "_windup"; k.strike = s + "_strike"; k.recover = s + "_recover"; k.activeFrom = a; k.activeTo = b; };
    set(Move::Light1, "gs_light_1", 2, 5); set(Move::Light2, "gs_light_2", 2, 5); set(Move::Light3, "gs_light_3", 2, 5); set(Move::Heavy, "gs_heavy", 2, 6);   // (contact on frames 3, 3, 3 to 4, 4)
    if (slow) { for (Move q : { Move::Light1, Move::Light2, Move::Light3 }) { c.move[(int)q].activeFrom = 3; c.move[(int)q].activeTo = 7; } c.move[(int)Move::Heavy].activeFrom = 4; c.move[(int)Move::Heavy].activeTo = 8; c.cancelAfter = 10 / 24.f; }
    set(Move::RiseSlam, "gs_rise_slam", 3, 5); set(Move::Spin, "gs_spin", 2, 12); set(Move::SprintCut, "gs_sprint_attack", 2, 5); c.move[(int)Move::Spin].windup = "gs_spin_charge"; c.move[(int)Move::Spin].hold = "gs_spin_hold";
    c.guard = "gs_guard"; c.block = "gs_block"; c.blockHit = "gs_block_hit"; c.parry = c.parryRecover = "";
    return c;
}
const char* moveName(Move m) {
    static const char* n[] = { "-", "Light 1", "Light 2", "Light 3", "Heavy", "Shield bash", "Light 4", "Light 5", "Rising Slam", "Spin", "Long Stride", "Answering Cut", "Shield Charge" };
    int i = (int)m; return i >= 0 && i < (int)Move::COUNT ? n[i] : "?";
}

static float approach(float v, float to, float rate, float dt) { float d = to - v, s = rate * dt; return std::fabs(d) <= s ? to : v + (d > 0 ? s : -s); }
static void mixW(const MeshModel& m, std::vector<double>& a, const std::vector<double>& b, double wUpper, double wLower, const std::vector<char>& upper) {   // a toward b; turns the short way round
    if (b.size() != a.size()) return;
    for (size_t i = 0; i < m.parts.size() && i * 9 + 8 < a.size(); i++) partMix(&a[i * 9], &b[i * 9], i < upper.size() && upper[i] ? wUpper : wLower, m.parts[i].order);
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
    s.active = false; s.busy = false; s.blocking = false; s.parryWindow = false; s.stepPx = 0;

    if (s.parried > 0) s.parried -= dt;
    auto clipOf = [&](Move mv, Piece pc) { const MoveClips& k = c.move[(int)mv]; return m.findClip(pc == Piece::Hold ? k.hold : pc == Piece::Windup ? k.windup : pc == Piece::Strike ? k.strike : k.recover); };
    auto has = [&](Move mv) { return mv != Move::None && !(c.locked & (1u << (int)mv)) && (c.move[(int)mv].hold.empty() || clipOf(mv, Piece::Hold) >= 0) && clipOf(mv, Piece::Windup) >= 0 && clipOf(mv, Piece::Strike) >= 0 && clipOf(mv, Piece::Recover) >= 0; };
    auto cut = [&]() { if (!s.last.empty()) { s.from = s.last; s.xf = 0; } };   // (a sudden change: crossfade from what was shown)
    auto start = [&](Move mv) { if (!has(mv)) return false; s.move = mv; s.piece = Piece::Windup; s.t = 0; s.next = Move::None; s.holdT = 0; s.full = s.touched = false; return true; };
    auto after = [&](Move mv) { Move n = mv == Move::Light1 ? Move::Light2 : mv == Move::Light2 ? Move::Light3 : mv == Move::Light3 ? Move::Light4 : mv == Move::Light4 ? Move::Light5 : Move::None; return has(n) ? n : Move::None; };   // (None: the combo ends here)
    auto chain = [&](Move mv) { Move n = after(mv); return n == Move::None ? Move::Light1 : n; };
    bool parrying = s.guard == CombatState::Parry || s.guard == CombatState::ParryRecover;
    bool light = isLight(s.move); auto hold0 = [&](Move mv) { const float own = c.move[(int)mv].cancel; return own >= 0 ? own : c.cancelAfter; };   // (when its recover can be cut)
    const Move opens = in.afterRoll && has(Move::RiseSlam) ? Move::RiseSlam : s.parried > 0 && has(Move::Counter) ? Move::Counter : in.sprinting && has(Move::SprintCut) ? Move::SprintCut : Move::Light1;   // (what Attack begins with now)
    s.canCancel = s.move == Move::None ? !parrying : (s.piece == Piece::Recover && s.t >= hold0(s.move)) || (s.move == Move::Spin && s.piece == Piece::Hold);

    // the keys
    if (s.nextLife > 0) s.nextLife -= dt;
    if (aPress) {
        if (!in.armed) { s.next = Move::Light1; s.nextLife = 0.9f; s.holding = true; }   // (not drawn yet: it starts once the sword is in his hand)
        else if (s.move == Move::None && (!parrying || opens == Move::Counter)) { if (s.guard != CombatState::Off || opens != Move::Light1) { s.guard = CombatState::Off; cut(); } parrying = false; start(opens); s.holding = opens == Move::Light1; if (opens == Move::Counter) s.parried = 0; }
        else if (s.move != Move::None) {
            float lr = lenOf(m, clipOf(s.move, Piece::Recover));
            if (after(s.move) != Move::None && (s.piece == Piece::Strike || (s.piece == Piece::Recover && s.t < c.queueUntil * lr))) s.next = chain(s.move);   // (chained: starts where the strike ends)
            else if (s.piece == Piece::Recover && s.t >= hold0(s.move)) { Move n = light ? chain(s.move) : Move::Light1; cut(); start(n); s.holding = true; }   // (later: cuts the recover)
        }
    }
    if (in.armed && s.move == Move::None && !parrying && s.next != Move::None && s.nextLife > 0) { Move n = s.next; cut(); start(n); }
    if (s.nextLife <= 0 && s.move == Move::None) s.next = Move::None;
    if (bPress && in.shield && s.canCancel && !parrying) { cut(); s.guard = CombatState::Off; start(in.sprinting && has(Move::Charge) ? Move::Charge : Move::Bash); }
    if (s.move == Move::Spin && s.piece == Piece::Hold && in.block && in.shield) { cut(); s.move = Move::None; }   // (the shield up: the gathered light is gone)
    if (pPress && in.shield && s.canCancel && !parrying) { cut(); s.move = Move::None; s.next = Move::None; s.guard = CombatState::Parry; s.gt = 0; }

    // the attack plays on, piece after piece
    std::vector<double> act;
    if (s.move != Move::None) {
        const bool steps = combatSteps(m); float from = s.t; s.t += dt * (isShieldMove(s.move) || s.piece == Piece::Hold ? 1.f : std::clamp(in.speed, 0.5f, 2.f));
        auto pieceName = [&]() -> const std::string& { const MoveClips& k = c.move[(int)s.move]; return s.piece == Piece::Windup ? k.windup : s.piece == Piece::Strike ? k.strike : s.piece == Piece::Hold ? k.hold : k.recover; };
        auto carry = [&](float to) { const float L = lenOf(m, clipOf(s.move, s.piece)); if (steps) s.stepPx += (combatTravel(pieceName(), to, L) - combatTravel(pieceName(), from, L)) * ((s.move == Move::SprintCut || s.move == Move::Charge) && s.piece != Piece::Recover ? std::clamp(in.pace, 0.5f, 3.f) : 1.f); from = 0; };   // (how far this piece took him since `from`)
        for (int guard = 0; guard < 4 && s.move != Move::None; guard++) {
            const bool key = s.move == Move::Charge ? in.bash && !s.touched : in.attack;
            if (s.piece == Piece::Hold) {   // (held: the spin gathers light, the shield charge runs on)
                s.holdT += dt; if (s.move == Move::Spin && s.holdT >= 1) s.full = true;
                if (key && !(s.move == Move::Charge && s.holdT > 1.5f)) break;
                carry(s.t); cut(); s.piece = Piece::Strike; s.t = 0; s.swing++; break;
            }
            float L = lenOf(m, clipOf(s.move, s.piece));
            if (s.t < L) break;
            carry(L);
            if (s.piece == Piece::Windup) {
                const Move big = has(Move::Spin) ? Move::Spin : Move::Heavy;   // (learned, the spin takes the heavy's place)
                if (s.holding && light && s.move != Move::Light5 && has(big)) { cut(); start(big); light = false; s.holding = false; }   // (held through the windup: the heavy attack)
                else if (key && !c.move[(int)s.move].hold.empty()) { s.piece = Piece::Hold; s.t -= L; s.holdT = 0; break; }
                else { s.piece = Piece::Strike; s.t -= L; s.swing++; }
            } else if (s.piece == Piece::Strike) {
                if (s.next != Move::None && has(s.next)) { Move n = s.next; float over = s.t - L; start(n); s.t = over; }   // (the next windup begins where this strike ends)
                else { s.piece = Piece::Recover; s.t -= L; }
            } else s.move = Move::None;
        }
        if (s.move != Move::None) {
            carry(s.t);
            const MoveClips& k = c.move[(int)s.move];
            int cl = clipOf(s.move, s.piece);
            act = at(m, cl, s.t, s.piece == Piece::Hold);
            s.busy = true;
            s.active = s.piece == Piece::Strike && s.t >= (k.activeFrom - 1) / 24.f && s.t < k.activeTo / 24.f + 1e-4f;
            s.canCancel = (s.piece == Piece::Recover && s.t >= hold0(s.move)) || (s.move == Move::Spin && s.piece == Piece::Hold);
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
        case CombatState::ParryRecover: s.parryWindow = lenOf(m, cParry) + s.gt < c.parryTo / 24.f + 1e-4f; if (cParryR < 0 || s.gt >= lenOf(m, cParryR)) s.guard = CombatState::Off; break;
    }
    parrying = s.guard == CombatState::Parry || s.guard == CombatState::ParryRecover;
    if (parrying) { s.busy = true; s.canCancel = false; act = at(m, s.guard == CombatState::Parry ? cParry : cParryR, s.gt, false); if (cParry < 0) act.clear(); }

    // the poses: the stance (his upper body while he walks), the raised shield, then the attack or parry over everything
    const std::vector<char> up = upperBody(m);
    const float mv = std::clamp(in.moving, 0.f, 1.f);
    s.wGuard = approach(s.wGuard, in.armed && in.stance && m.findClip(c.guard) >= 0 ? 1.f : 0.f, 6, dt); s.tGuard += dt;
    s.wBlock = approach(s.wBlock, s.guard == CombatState::Block || s.guard == CombatState::BlockHit ? 1.f : 0.f, 12, dt); s.tBlock += dt;
    s.blocking = (s.guard == CombatState::Block || s.guard == CombatState::BlockHit) && s.wBlock > 0.5f;
    std::vector<double> out = pose;
    if (s.wGuard > 0) mixW(m, out, at(m, m.findClip(c.guard), s.tGuard, true), s.wGuard, s.wGuard * (1 - mv), up);
    if (s.wBlock > 0 && cBlock >= 0) mixW(m, out, s.guard == CombatState::BlockHit && cHit >= 0 ? at(m, cHit, s.gt, false) : at(m, cBlock, s.tBlock, true), s.wBlock, s.wBlock * (1 - mv), up);
    bool acting = !act.empty();
    s.wAct = approach(s.wAct, acting ? 1.f : 0.f, acting ? 18.f : 8.f, dt);
    if (acting) s.last = act;   // (what the attack showed last: it fades out from there)
    if (s.wAct > 0 && s.last.size() == out.size()) { std::vector<char> all(up.size(), 1); mixW(m, out, acting ? act : s.last, s.wAct, s.wAct, all); }
    if (s.xf < 1 && s.from.size() == out.size()) {   // (crossfading out of a sudden change)
        s.xf = std::min(1.f, s.xf + dt / 0.1f); float k = s.xf * s.xf * (3 - 2 * s.xf);
        std::vector<double> f = s.from; std::vector<char> all(up.size(), 1); mixW(m, f, out, k, k, all); out = f;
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
    static const std::vector<FinisherDef> f = [] {
        std::vector<FinisherDef> v(2); auto more = [&](const char* n, const char* c, float off, V3 end, V3 room, float px = 1) { FinisherDef d; d.name = n; d.hero = std::string("fin_") + c + "_hero"; d.victim = std::string("fin_") + c + "_victim"; d.offPx = off; d.endPx = end; d.room = room; d.victimPx = px; v.push_back(d); };
        v[0].name = "Kneel"; v[0].hero = "fin_kneel_hero"; v[0].victim = "fin_kneel_victim"; v[0].offPx = 17.5f; v[0].endPx = { 0, 0, 5.6 }; v[0].cutVel = { 32, 26, -22 }; v[0].cutSpin = { -420, 160, 260 };   // (the decapitation; he ends a step back)
        v[1].name = "Shield and Blade"; v[1].hero = "fin_shieldblade_hero"; v[1].victim = "fin_shieldblade_victim"; v[1].offPx = 17.0f; v[1].endPx = { 0, 0, -11.0 }; v[1].room = { 5, 0.6, 2 };   // (he ends a step forward; the victim is thrown)
        more("Passing cut", "pass", 22, { 9.5, 0, -44 }, { 3, 1, 2 }); more("Plunge", "plunge", 17, { 11, 0, -17 }, { 2.5, 0.8, 2.4 }); more("From behind", "behind", 17, { 0, 0, -4.4 }, { 3, 0.6, 2 });
        more("Skull splitter", "skel_split", 33, { 0, 0, -3 }, { 3, 0.6, 2.6 }, 1.276f); more("Skull kick", "skel_kick", 29, { 9.3, 0, -5.3 }, { 5, 0.8, 2.6 }, 1.276f); more("The ride", "skel_ride", 32, { 3.1, 0, -22.2 }, { 2.5, 0.6, 4 }, 1.276f);
        return v;
    }();
    return f;
}
float FinisherDef::speedAt(float f) const { for (const Range& r : slow) if (f >= r.from && f <= r.to + 1) return std::clamp(r.k, 0.02f, 1.f); return 1; }
float FinisherDef::shakeAt(float f) const { float s = 0; for (const Range& r : shake) if (f >= r.from && f <= r.to + 1) s = std::max(s, r.k * (1 - 0.6f * (f - r.from) / std::max(1.f, r.to + 1 - r.from))); return s; }
float FinisherDef::flashAt(float f) const { float s = 0; for (const Range& r : flash) if (f >= r.from && f <= r.to + 1) s = std::max(s, r.k * (1 - (f - r.from) / std::max(1.f, r.to + 1 - r.from))); return s; }
bool FinisherDef::cameraAt(float f, V3& pos, V3& target, float& fov) const {
    if (camera.empty()) return false;
    if (f <= camera.front().frame) { pos = camera.front().pos; target = camera.front().target; fov = camera.front().fov; return true; }
    for (size_t i = 1; i < camera.size(); i++) if (f <= camera[i].frame) {
        const CamKey& a = camera[i - 1], & b = camera[i]; double k = (f - a.frame) / std::max(1e-3f, b.frame - a.frame);
        pos = a.pos + (b.pos - a.pos) * k; target = a.target + (b.target - a.target) * k; fov = a.fov + (b.fov - a.fov) * (float)k; return true;
    }
    pos = camera.back().pos; target = camera.back().target; fov = camera.back().fov; return true;
}
bool loadFinishers(const std::string& text, std::vector<FinisherDef>& list, std::string* error) {
    Json j; return parseJson(text, j, error) && loadFinishers(j, list, error);
}
bool loadFinishers(const Json& j, std::vector<FinisherDef>& list, std::string* error) {
    const Json& fs = j["finishers"]; if (fs.type != Json::Object) { if (error) *error = "no \"finishers\" in it"; return false; }
    auto v3 = [](const Json& a, V3 d = { 0, 0, 0 }) { return a.size() >= 3 ? V3{ a[0].num(), a[1].num(), a[2].num() } : d; };
    auto ranges = [](const Json& a) { std::vector<FinisherDef::Range> r; for (const Json& x : a.a) if (x.size() >= 3) r.push_back({ (float)x[0].num(), (float)x[1].num(), (float)x[2].num() }); return r; };
    for (const auto& kv : fs.o) {
        const Json& f = kv.second; FinisherDef d;
        d.hero = f["hero_clip"].str(); d.victim = f["victim_clip"].str(); if (d.hero.empty() || d.victim.empty()) continue;
        auto same = std::find_if(list.begin(), list.end(), [&](const FinisherDef& x) { return x.hero == d.hero; });
        if (same != list.end()) d = *same;   // (the built-in one's name and numbers, then the file's on top)
        else { d.name = kv.first; for (char& c : d.name) if (c == '_') c = ' '; if (!d.name.empty()) d.name[0] = (char)std::toupper((unsigned char)d.name[0]); }
        d.hero = f["hero_clip"].str(); d.victim = f["victim_clip"].str();
        d.weapon = f["weapon"].str(); d.split = f.has("split"); if (d.hero == "fin_pole_hero") { d.behind = 8; d.room = { 2, 0.8, 3.5 }; } if (d.hero == "fin_headsman_hero") { d.behind = 0.7f; d.room = { 1.6, 1.3, 2 }; }
        d.needsShield = f["needs_shield"].num() != 0;
        if (const Json& rm = f["room_blocks"]; rm.type == Json::Object) { auto n = [&](const char* k, double usual) { return std::clamp(rm[k].num(usual), 0.0, 12.0); }; d.room = { n("ahead", 1.5), n("right", 0.6), n("high", 2) }; d.left = (float)std::max(0.1, n("left", 0.6)); d.behind = (float)n("behind", 0); }
        const Json& vs = f["victim_start"]; if (vs.has("position")) d.offPx = (float)-v3(vs["position"]).z;
        const Json& ev = f["events"];
        if (ev.has("end_offset_hero")) d.endPx = v3(ev["end_offset_hero"]);
        if (f.has("victim_px_to_hero_px")) d.victimPx = std::clamp((float)f["victim_px_to_hero_px"].num(1), 0.1f, 10.f);
        d.eyesOut = { -1, -1 }; if (ev["eyes_out"].size() >= 2) d.eyesOut = { (float)ev["eyes_out"][0].num(), (float)ev["eyes_out"][1].num() };
        d.marks.clear(); for (const auto& q : ev.o) { if (q.second.type == Json::Number) d.marks.push_back({ (int)q.second.num(), q.first }); else if (q.second.type == Json::Array) for (const Json& x : q.second.a) if (x.type == Json::Number && q.first != "eyes_out" && q.first != "end_offset_hero" && q.first != "head_velocity" && q.first != "head_spin_deg_s") d.marks.push_back({ (int)x.num(), q.first }); }   // (more than one stab: a list of frames)
        if (ev.has("head_velocity")) d.cutVel = v3(ev["head_velocity"]);
        if (ev.has("head_spin_deg_s")) d.cutSpin = v3(ev["head_spin_deg_s"]);
        d.hitStops.clear(); for (const Json& x : ev["hit_stop"].a) if (x.size() >= 2) d.hitStops.push_back({ (int)x[0].num(), (int)x[1].num() });
        d.slow = ranges(ev["slow_motion"]); d.shake = ranges(ev["shake"]); d.flash = ranges(ev["flash"]);
        d.blood.clear();
        for (const Json& b : ev["blood"].a) {
            FinisherDef::Blood bl; bl.frame = (int)b["frame"].num(); bl.bone = b["bone"].str(); bl.atJoint = b["local_point"].size() < 3;
            if (!bl.atJoint) bl.point = v3(b["local_point"]);
            bl.vel = v3(b["velocity_px_s"]); bl.count = std::clamp((int)b["count"].num(20), 1, 400); bl.spread = (float)b["spread"].num(5);
            d.blood.push_back(bl);
        }
        d.bloodFlick = ev.has("blood_flick") ? (int)ev["blood_flick"].num() : -1;
        d.camera.clear();
        for (const Json& c : f["camera"].a) { FinisherDef::CamKey k; k.frame = (float)c["frame"].num(); k.pos = v3(c["pos"]); k.target = v3(c["target"]); k.fov = (float)c["fov_v_deg"].num(46); d.camera.push_back(k); }
        std::sort(d.camera.begin(), d.camera.end(), [](const FinisherDef::CamKey& a, const FinisherDef::CamKey& b) { return a.frame < b.frame; });
        if (same != list.end()) *same = d; else list.push_back(d);
    }
    return true;
}
double combatTravel(const std::string& clip, float t, float length) {
    if (clip == "ss_shield_charge_start" || clip == "ss_shield_charge_loop") return 90.0 * t;   // (running behind his shield: like the sprint)
    static const std::unordered_map<std::string, std::vector<float>> slow = {   // (v41: the greatsword, a lot slower)
        { "gs_light_1_windup", { 0, 0, 0, 0, 0, 0, 0, 0, 0.29f, 1.52f, 3.17f, 4.45f, 5.1f, 5.65f, 6.03f, 6.18f } },
        { "gs_light_1_strike", { 0, 0.46f, 1.21f, 2.12f, 3.17f, 3.57f, 3.62f, 3.62f } },
        { "gs_light_1_recover", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -0.05f, -0.17f, -0.35f, -0.59f, -0.88f, -1.2f, -1.53f, -1.84f, -2.11f, -2.31f, -2.4f } },
        { "gs_light_2_windup", { 0, 0, 0, 0, 0, 0, 0.37f, 1.6f, 3.38f, 4.96f, 5.79f, 6.3f, 6.67f, 6.81f } },
        { "gs_light_2_strike", { 0, 0.37f, 0.95f, 1.62f, 2.25f, 2.39f } },
        { "gs_light_3_windup", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.01f, 0.56f, 1.81f, 3.23f, 4.36f, 4.97f, 5.46f, 5.86f, 6.14f, 6.24f } },
        { "gs_light_3_strike", { 0, 0.36f, 0.94f, 1.64f, 2.43f, 2.73f, 2.76f } },
        { "gs_light_3_recover", { 0, 0.22f, 0.43f, 0.58f, 0.6f } },
        { "gs_heavy_windup", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.02f, 0.45f, 0.92f, 1.51f, 2.1f, 2.66f, 3.15f, 3.49f, 3.61f } },
        { "gs_heavy_strike", { 0, 0.57f, 1.55f, 2.8f, 4.69f, 6.51f, 7.48f, 7.79f } },
        { "gs_heavy_recover", { 0, 0.07f, 0.16f, 0.25f, 0.34f, 0.48f, 0.58f, 0.6f } },
    };
    static const std::unordered_map<std::string, std::vector<float>> k = {   // (cumulative, a number a frame at 24 fps; past the end: the last)
        { "ss_sprint_attack_windup", { 0, 3.7f, 7.75f, 11.96f, 16, 19.87f } },
        { "ss_sprint_attack_strike", { 0, 3.72f, 6.93f, 9.73f, 11.73f } },
        { "ss_sprint_attack_recover", { 0, 1.06f, 1.82f, 2.4f, 2.84f, 3.19f, 3.6f, 4.17f, 4.84f, 5.54f, 6.2f, 6.86f, 7.56f, 8.22f, 8.76f, 9.1f, 9.31f, 9.5f, 9.67f, 9.81f, 9.91f, 9.98f, 10 } },
        { "ss_counter_windup", { 0, 0, 0, 1.2f } },
        { "ss_counter_strike", { 0, 2.59f, 4.89f, 6.4f } },
        { "ss_counter_recover", { 0, 0.51f, 0.84f, 1, 1.06f, 1.12f, 1.18f, 1.22f, 1.26f, 1.3f, 1.32f, 1.35f, 1.37f, 1.38f, 1.39f, 1.4f, 1.4f } },
        { "ss_shield_charge_strike", { 0, 3.72f, 7.14f, 10.2f, 12.6f } },
        { "ss_shield_charge_recover", { 0, 1.08f, 1.83f, 2.2f, 2.35f, 2.46f, 2.55f, 2.62f, 2.68f, 2.74f, 2.8f, 2.87f, 2.94f, 3.01f, 3.07f, 3.13f, 3.19f, 3.25f, 3.3f, 3.35f, 3.4f } },
        { "ss_rise_slam_windup", { 0, 1.38f, 3, 4.93f, 7, 9.03f, 11.06f, 13, 14.72f, 16.5f } },
        { "ss_rise_slam_strike", { 0, 2.29f, 4.5f, 6.42f, 7.5f } },
        { "ss_rise_slam_recover", { 0, 0.11f, 0.18f, 0.22f, 0.25f, 0.28f, 0.33f, 0.4f, 0.53f, 0.72f, 0.96f, 1.23f, 1.5f, 1.77f, 2, 2.24f, 2.51f, 2.75f, 2.93f, 3 } },
        { "gs_sprint_attack_windup", { 0, 3.7f, 7.68f, 11.8f, 15.68f, 19.01f, 22.1f } },
        { "gs_sprint_attack_strike", { 0, 2.82f, 5.26f, 7.29f, 9.07f, 10.3f } },
        { "gs_sprint_attack_recover", { 0, 0.78f, 1.42f, 1.9f, 2.2f, 2.37f, 2.49f, 2.58f, 2.65f, 2.74f, 2.85f, 3, 3.26f, 3.65f, 4.13f, 4.64f, 5.14f, 5.6f, 6.04f, 6.51f, 7, 7.47f, 7.91f, 8.29f, 8.6f, 8.8f, 8.94f, 9.08f, 9.2f, 9.32f, 9.41f, 9.49f, 9.55f, 9.59f, 9.6f } },
        { "gs_rise_slam_windup", { 0, 1.01f, 2.17f, 3.45f, 4.93f, 6.49f, 8.01f, 9.54f, 11.06f, 12.53f, 13.88f, 15.13f, 16.5f } },
        { "gs_rise_slam_strike", { 0, 1.79f, 3.69f, 5.27f, 6.76f, 7.5f } },
        { "gs_rise_slam_recover", { 0, 0.07f, 0.12f, 0.16f, 0.19f, 0.21f, 0.23f, 0.24f, 0.26f, 0.27f, 0.29f, 0.32f, 0.35f, 0.4f, 0.48f, 0.6f, 0.75f, 0.93f, 1.13f, 1.34f, 1.54f, 1.74f, 1.92f, 2.09f, 2.27f, 2.47f, 2.66f, 2.82f, 2.94f, 3 } },
        { "gs_spin_recover", { 0, 0.09f, 0.2f, 0.31f, 0.47f, 0.59f, 0.6f } },
        { "ss_light_1_windup", { 0, 0, 0, 0.57f, 2.02f, 3.97f } },
        { "ss_light_1_strike", { 0, 2.07f, 3.87f, 5.01f, 5.23f } },
        { "ss_light_1_recover", { 0, 0, 0, 0, 0, 0, -0.17f, -0.59f, -1.18f, -1.82f, -2.41f, -2.83f, -3, -3, -3 } },
        { "ss_light_2_windup", { 0, 0, 0.57f, 2.02f, 3.97f } },
        { "ss_light_2_strike", { 0, 2.07f, 3.87f, 5.01f, 5.23f } },
        { "ss_light_3_windup", { 0, 0, 0, 0, 0, 0.48f, 1.72f } },
        { "ss_light_3_strike", { 0, 1.65f, 3.38f, 4.86f, 5.76f } },
        { "ss_light_3_recover", { 0, 0.13f, 0.13f, 0.13f, 0.13f, 0.13f, 0.13f, 0.13f, 0.13f, 0.17f, 0.28f, 0.44f, 0.63f, 0.83f, 1.02f, 1.18f, 1.29f, 1.33f, 1.33f } },
        { "ss_heavy_windup", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.61f, 2.18f } },
        { "ss_heavy_strike", { 0, 2.15f, 4.49f, 6.64f, 8.21f } },
        { "ss_heavy_recover", { 0, 0.61f, 0.61f, 0.61f, 0.61f, 0.61f, 0.61f, 0.61f, 0.61f, 0.61f, 0.61f, 0.61f, 0.67f, 0.84f, 1.08f, 1.36f, 1.66f, 1.94f, 2.18f, 2.35f, 2.41f, 2.41f, 2.41f } },
        { "ss_bash_windup", { 0, 0, 0, 0.56f, 1.92f } },
        { "ss_bash_strike", { 0, 1.71f, 3.31f, 4.33f } },
        { "ss_bash_recover", { 0, 0.15f, 0.15f, 0.15f, 0.15f, 0.15f, 0.17f, 0.21f, 0.28f, 0.35f, 0.42f, 0.49f, 0.53f, 0.55f, 0.55f } },
        { "ss_light_4_windup", { 0, 0, 0.15f, 1.21f, 3, 5.15f } },
        { "ss_light_4_strike", { 0, 2.17f, 4.01f, 5.16f, 5.38f } },
        { "ss_light_4_recover", { 0, 0, 0, 0, 0, 0, -0.17f, -0.59f, -1.18f, -1.82f, -2.41f, -2.83f, -3, -3, -3 } },
        { "ss_light_5_windup", { 0, 0.19f, 0.73f, 1.53f, 2.54f, 3.69f, 4.9f, 6.11f, 7.26f } },
        { "ss_light_5_strike", { 0, 1.01f, 1.81f, 2.35f, 2.54f, 2.54f } },
        { "gs_light_1_windup", { 0, 0, 0, 0, 0, 0.38f, 1.37f, 2.8f, 4.47f, 6.18f } },
        { "gs_light_1_strike", { 0, 1.57f, 2.81f, 3.52f, 3.62f, 3.62f } },
        { "gs_light_1_recover", { 0, 0, 0, 0, 0, 0, 0, 0, 0, -0.07f, -0.25f, -0.52f, -0.84f, -1.2f, -1.56f, -1.88f, -2.15f, -2.33f, -2.4f, -2.4f, -2.4f } },
        { "gs_light_2_windup", { 0, 0, 0, 0.32f, 1.16f, 2.39f, 3.84f, 5.36f, 6.81f } },
        { "gs_light_2_strike", { 0, 1.22f, 2.07f, 2.39f, 2.39f, 2.39f } },
        { "gs_light_3_windup", { 0, 0, 0, 0, 0, 0, 0.28f, 1.03f, 2.13f, 3.44f, 4.85f, 6.24f } },
        { "gs_light_3_strike", { 0, 1.22f, 2.16f, 2.69f, 2.76f, 2.76f } },
        { "gs_light_3_recover", { 0, 0.6f } },
        { "gs_heavy_windup", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.49f, 1.78f, 3.61f } },
        { "gs_heavy_strike", { 0, 2.09f, 4.19f, 6.01f, 7.3f, 7.79f, 7.79f } },
        { "gs_heavy_recover", { 0, 0.3f, 0.6f } },
    };
    static const std::unordered_map<std::string, int> now = { { "gs_light_1_windup", 15 }, { "gs_light_1_strike", 7 }, { "gs_light_1_recover", 30 }, { "gs_light_2_windup", 13 }, { "gs_light_2_strike", 7 }, { "gs_light_2_recover", 30 },
        { "gs_light_3_windup", 18 }, { "gs_light_3_strike", 7 }, { "gs_light_3_recover", 36 }, { "gs_heavy_windup", 26 }, { "gs_heavy_strike", 8 }, { "gs_heavy_recover", 42 } };   // (their frames since v41)
    auto n = now.find(clip); const bool late = n != now.end() && std::fabs(length * 24 - n->second) < 0.6f; auto it = (late ? slow : k).find(clip); if (it == (late ? slow : k).end()) return 0;
    const std::vector<float>& v = it->second; float f = std::max(0.f, t) * 24; size_t i = (size_t)f; if (i + 1 >= v.size()) return v.back();
    return v[i] + (v[i + 1] - v[i]) * (f - (float)i);
}
double turnToWalk(double yaw, V3 vel, bool keysHeld, bool carried, double dt) {
    if (!keysHeld || carried || std::hypot(vel.x, vel.z) <= 0.3) return yaw;
    return yaw + std::remainder(std::atan2(vel.x, vel.z) - yaw, 2 * 3.14159265358979) * std::min(1.0, dt * 12);
}
std::vector<SwingPt> smoothSwing(const std::vector<SwingPt>& p, int steps) {
    std::vector<SwingPt> out; steps = std::max(1, steps); const int n = (int)p.size();
    auto cr = [](V3 a, V3 b, V3 c, V3 d, double t) { return (b * 2.0 + (c - a) * t + (a * 2.0 - b * 5.0 + c * 4.0 - d) * (t * t) + (b * 3.0 - a - c * 3.0 + d) * (t * t * t)) * 0.5; };
    for (int i = 0; i < n; i++) {
        out.push_back(p[i]); if (i + 1 >= n || p[i + 1].cut != p[i].cut) continue;
        const SwingPt& q0 = i > 0 && p[i - 1].cut == p[i].cut ? p[i - 1] : p[i], & q3 = i + 2 < n && p[i + 2].cut == p[i].cut ? p[i + 2] : p[i + 1];
        const V3 d0 = p[i].b - p[i].a, d1 = p[i + 1].b - p[i + 1].a; const double l0 = length(d0), l1 = length(d1);
        for (int k = 1; k < steps; k++) {
            const double t = (double)k / steps; SwingPt s; s.cut = p[i].cut; s.age = p[i].age + (p[i + 1].age - p[i].age) * (float)t; s.a = cr(q0.a, p[i].a, p[i + 1].a, q3.a, t);
            const V3 d = cr(q0.b - q0.a, d0, d1, q3.b - q3.a, t); const double l = length(d); s.b = s.a + (l > 1e-9 ? d * ((l0 + (l1 - l0) * t) / l) : d); out.push_back(s);
        }
    }
    return out;
}
bool combatSteps(const MeshModel& m) { return m.findClip("ss_light_4_windup") >= 0; }
float moveDamage(Move m) { switch (m) { case Move::Light1: case Move::Light2: return 8; case Move::Light3: return 12; case Move::Heavy: return 25; case Move::Bash: return 4; case Move::Light4: return 10; case Move::Light5: return 22; case Move::RiseSlam: case Move::Spin: return 25; case Move::SprintCut: return 16; case Move::Counter: return 14; case Move::Charge: return 6; default: return 0; } }
float moveStun(Move m) { switch (m) { case Move::Light1: case Move::Light2: return 20; case Move::Light3: return 30; case Move::Heavy: return 45; case Move::Bash: return 60; case Move::Light4: return 25; case Move::Light5: return 50; case Move::RiseSlam: case Move::Spin: return 45; case Move::SprintCut: case Move::Counter: return 30; case Move::Charge: return 70; default: return 0; } }

bool TrainingDummy::hit(Move m, int swing, V3 at, double fromYawDeg, float dmgMul, float stunMul) {
    if (swing == lastSwing || down > 0) return false;
    lastSwing = swing; float dmg = moveDamage(m) * dmgMul;
    hp = std::max(0.f, hp - dmg); sinceHit = 0; flash = 0.15f;
    if (stunned <= 0) { stun += moveStun(m) * stunMul; if (stun >= 100) { stun = 0; stunned = stunTime; } }
    wobYaw = fromYawDeg; wobV += 160 + dmg * 6;   // (knocked back the way the hit went)
    pops.push_back({ dmg, 0, at });
    if (hp <= 0) { down = 4; stunned = 0; stun = 0; }
    return true;
}
bool TrainingDummy::hitBy(float dmg, float stunAdd, V3 at, double fromYawDeg) {
    if (down > 0) return false;
    hp = std::max(0.f, hp - dmg); sinceHit = 0; flash = 0.15f;
    if (stunned <= 0) { stun += stunAdd; if (stun >= 100) { stun = 0; stunned = stunTime; } }
    wobYaw = fromYawDeg; wobV += 140 + dmg * 6; pops.push_back({ dmg, 0, at });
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

MeshModel partModel(const MeshModel& body, int part) {
    MeshModel m; m.name = body.name + ":" + (part >= 0 && part < (int)body.parts.size() ? body.parts[part].name : std::string("?"));
    m.tw = body.tw; m.th = body.th; m.tex = body.tex; m.unitScale = body.unitScale; m.source = body.source;
    std::vector<int> remap(body.raw.size(), -1);
    for (size_t t = 0; t + 2 < body.idx.size(); t += 3) {
        bool mine = true; for (int k = 0; k < 3; k++) { uint32_t v = body.idx[t + k]; mine &= v < body.vpart.size() && body.vpart[v] == part; }
        if (!mine) continue;
        for (int k = 0; k < 3; k++) { uint32_t v = body.idx[t + k]; if (remap[v] < 0) { remap[v] = (int)m.raw.size(); m.raw.push_back(body.raw[v]); } m.idx.push_back((uint32_t)remap[v]); }
    }
    m.update(); return m;
}
bool placePart(const MeshModel& body, const std::vector<double>& pose, const WorldObject& bodyAt, int part, const MeshModel& piece, WorldObject& out) {
    if (part < 0 || part >= (int)body.parts.size() || piece.raw.empty() || piece.unitScale <= 0) return false;
    ModelFrame pf = piece.frame(), bf = body.frame();
    auto fileOf = [&](V3 l) { return l * (1.0 / piece.unitScale) + piece.lo; };   // (the piece's blocks -> the body's file units: the same vertices)
    std::vector<V3> pts = body.partCarry(pose, part, { fileOf(pf.pivot), fileOf(pf.pivot + V3{ 1, 0, 0 }), fileOf(pf.pivot + V3{ 0, 1, 0 }), fileOf(pf.pivot + V3{ 0, 0, 1 }) });
    V3 w[4]; for (int i = 0; i < 4; i++) w[i] = objectPoint(bodyAt, bf, { (pts[i].x - body.lo.x) * body.unitScale, (pts[i].y - body.lo.y) * body.unitScale, (pts[i].z - body.lo.z) * body.unitScale });
    V3 ax = w[1] - w[0], ay = w[2] - w[0], az = w[3] - w[0]; double s = length(ax); if (s < 1e-9) return false;
    out = WorldObject{}; out.model = piece.name; out.kind = ObjKind::Prop; out.collide = Collide::None; out.pos = w[0]; out.scale = s;
    axesToTurn(ax * (1 / s), ay * (1 / std::max(1e-9, length(ay))), az * (1 / std::max(1e-9, length(az))), out.yaw, out.pitch, out.roll);
    return true;
}
static V3 turnAround(V3 v, V3 axis, double ang) {   // Rodrigues
    double c = std::cos(ang), s = std::sin(ang); return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1 - c));
}
void loosePieceStep(LoosePiece& p, const MeshModel& piece, double dt, double gravity, const std::function<bool(V3)>& solid) {
    p.age += (float)dt; if (p.resting || dt <= 0) return;
    ModelFrame f = piece.frame(); V3 mid{ piece.sx * 0.5, piece.sy * 0.5, piece.sz * 0.5 };
    V3 ax, ay, az; turnAxes(p.at.yaw, p.at.pitch, p.at.roll, ax, ay, az);
    auto centre = [&]() { V3 d = (mid - f.pivot) * p.at.scale; return p.at.pos + ax * d.x + ay * d.y + az * d.z; };
    V3 c = centre(); double r = std::max(0.05, 0.5 * p.at.scale * std::min({ piece.sx, piece.sy, piece.sz }));
    p.vel.y -= gravity * dt; c = c + p.vel * dt;
    double w = length(p.spin);
    if (w > 1e-6) { V3 k = p.spin * (1 / w); double a = w * dt * 3.14159265358979 / 180; ax = turnAround(ax, k, a); ay = turnAround(ay, k, a); az = cross(ax, ay); ay = cross(az, ax); }
    if (solid(c - V3{ 0, r, 0 })) {   // (on the ground: up out of it, bounce, scrape, slow the spin)
        double top = std::floor(c.y - r) + 1; c.y = top + r;
        if (p.vel.y < 0) p.vel.y = -p.vel.y * 0.3;
        p.vel.x *= 0.6; p.vel.z *= 0.6; p.spin = p.spin * 0.55;
        if (length(p.vel) < 0.25 && length(p.spin) < 40) { p.vel = { 0, 0, 0 }; p.spin = { 0, 0, 0 }; p.resting = true; }
    }
    for (V3 dir : { V3{ 1, 0, 0 }, V3{ -1, 0, 0 }, V3{ 0, 0, 1 }, V3{ 0, 0, -1 } })   // (a wall: back off it, bounce)
        if (solid(c + dir * r) && dot(p.vel, dir) > 0) { p.vel = p.vel - dir * (1.5 * dot(p.vel, dir)); c = c - dir * 0.02; }
    double l = length(ax); ax = ax * (1 / l); ay = ay * (1 / length(ay)); az = az * (1 / length(az));
    axesToTurn(ax, ay, az, p.at.yaw, p.at.pitch, p.at.roll);
    V3 d = (mid - f.pivot) * p.at.scale; p.at.pos = c - (ax * d.x + ay * d.y + az * d.z);
}

MeshModel bloodDropModel() {
    MeshModel m; m.name = "blood drop"; m.unitScale = 1.0 / 16; m.tw = 1; m.th = 1; m.tex = { 160, 10, 16, 255 };
    const float n[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    for (int f = 0; f < 6; f++) {   // (each face: 4 corners, its two triangles facing out)
        int a = f / 2; float side = n[f][a] > 0 ? 1.f : 0.f; int b = (a + 1) % 3, c = (a + 2) % 3;
        float uv[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } }; uint32_t base = (uint32_t)m.raw.size();
        for (auto& q : uv) { MeshVert v{}; v.p[a] = side; v.p[b] = q[0]; v.p[c] = q[1]; v.uv[0] = 0.5f; v.uv[1] = 0.5f; for (int k = 0; k < 3; k++) v.n[k] = n[f][k]; m.raw.push_back(v); }
        bool out = n[f][a] > 0;   // (b x c = a: counter-clockwise seen from +a)
        if (out) m.idx.insert(m.idx.end(), { base, base + 1, base + 2, base, base + 2, base + 3 }); else m.idx.insert(m.idx.end(), { base, base + 2, base + 1, base, base + 3, base + 2 });
    }
    m.update(); return m;
}

}
