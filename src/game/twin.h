// twin.h : an enemy with his own mouse and keyboard. He has the hero's body and the hero's rules (the same cuts, rolls, stamina: heroanim.h,
// combat.h) and can only press keys, as a player does. His eyes are a moment late, as anybody's: what is quicker than that he has to know
// before it happens - so he learns what the hero likes to do next (Habits), and answers that. Plain C++, tested on Linux.
#pragma once
#include "combat.h"
#include "enemy.h"
#include "heroanim.h"
#include "hud.h"
#include <deque>
#include <string>
#include <vector>

namespace mc {

// ---- what the hero does, and what he will do next
enum class Deed { Light, Heavy, Bash, Parry, Block, RollLeft, RollRight, RollBack, RollIn, Retreat, Shoot, Drink, COUNT };   // (left and right: as the twin sees it)
enum class Moment { Far, Near, Winding, WindingHeavy, After, COUNT };   // ... while the twin is far off, near, winds up a cut, a heavy one, has just cut
constexpr int kActs = (int)Deed::COUNT, kMoments = (int)Moment::COUNT;
const char* actName(Deed a);
struct Guess { float p[kActs] = {}; Deed best = Deed::Light; float sure = 0; float roll() const { return p[(int)Deed::RollLeft] + p[(int)Deed::RollRight] + p[(int)Deed::RollBack] + p[(int)Deed::RollIn]; } float of(Deed a) const { return p[(int)a]; } };
struct Habits {   // counted: what came next at such a moment, after the last one, after the last two. Old things fade, so he follows when the hero changes
    static constexpr int A1 = kActs + 1; std::vector<float> n0, n1, n2;   // (a big table: never on the stack)
    Habits() : n0(kMoments * kActs, 0.f), n1(kMoments * A1 * kActs, 0.f), n2(kMoments * A1 * A1 * kActs, 0.f) {}
    float* r0(int i) { return &n0[i * kActs]; } float* r1(int i, int a) { return &n1[(i * A1 + a) * kActs]; } float* r2(int i, int b, int a) { return &n2[((i * A1 + b) * A1 + a) * kActs]; }   // (a: the last one, b: the one before)
    const float* r0(int i) const { return &n0[i * kActs]; } const float* r1(int i, int a) const { return &n1[(i * A1 + a) * kActs]; } const float* r2(int i, int b, int a) const { return &n2[((i * A1 + b) * A1 + a) * kActs]; }
    int last = kActs, before = kActs; float seen = 0;
    float gap = 1.2f, dev = 0.8f;                    // his rhythm: free again, this long until his next cut; give or take
    void rhythm(double idle, float weight = 1);
    void saw(Moment m, Deed a, float weight = 1);    // weight: seen in another fight than its own: it counts less
    Guess guess(Moment m) const;                     // little seen: nearly even (sure: small)
    std::string text() const; bool read(const std::string& t);   // (in the save)
};
struct HeroSeen {   // what can be seen of the hero at one moment
    V3 pos{ 0, 0, 0 }, vel{ 0, 0, 0 }; double yaw = 0;   // (radians, sin x cos z)
    Move move = Move::None; Piece piece = Piece::Windup; float t = 0; int swing = 0;
    bool rolling = false, blocking = false, parrying = false, parryOver = false, drinking = false, aiming = false, helpless = false;   // parryOver: a parry that caught nothing; helpless: staggered, lying, getting up
    int rollDir = 0; V3 rollWay{ 0, 0, 0 };
};
struct ActWatch { HeroSeen was; double away = 0, quiet = 0, idle = 0, waited = -1; bool any = false; bool step(const HeroSeen& now, V3 from, double dt, Deed& a); };   // true: he just began this (waited: a cut out of nothing, he had been free this long; else < 0)

// ---- the twin
struct TwinRules { float walk = 3.02f, sprint = 5.61f, target = 1.3f, stamina = 100, regen = 45, delay = 0.8f, roll = 22, backstep = 14, light = 14, heavy = 26, bash = 12, run = 16; bool limits = true, shield = false, two = false; double pxBlocks = 0.05; };
struct TwinKeys { float ahead = 0, side = 0; bool lock = true, sprint = false, attack = false, block = false, parry = false, bash = false, dodge = false; };
struct TwinSenses {
    V3 me{ 0, 0, 0 }, vel{ 0, 0, 0 }; double heading = 0;   // (degrees, as EnemyWalk)
    HeroSeen hero; bool sees = true, alive = true;
    bool may = true, start = true, together = false; V3 goal{ 0, 0, 0 }; double ring = 3, arc = 0; int drift = 1;   // (enemypack.h: his turn, his place)
    double late = 0.22, wits = 1;                    // his eyes are this much behind (seconds); how well he reads him and how seldom he errs (0..1)
};
struct Twin {
    HeroState body; CombatState cut; StaminaPool stam; HeroClips clips; CombatClips cuts; TwinKeys keys, was; std::string set; int setLock = -1; bool ready = false;
    double clock = 0; std::deque<std::pair<double, HeroSeen>> past; uint32_t rng = 1; float rnd() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; }
    enum Plan { Look, Go, Tap, Hold, Bash, Wait, Bait, Breathe, Cover } plan = Look; double planT = 0, think = 0, tap = 0;   // Wait: a parry held ready; Cover: behind his shield until the cut has come; Bait: into his reach and out again
    int more = 0; double aim = 0, aimT = 0;          // cuts still to come in this run; turned this far beside him (where he is going to roll: degrees)
    int answered = -1; double answerAt = -1; int answer = 0; bool foresaw = false;   // his cut being answered: when, how (1 parry, 2 block, 3 roll aside, 4 step back, 5 a quicker cut)
    double blockT = 0, strafeT = 0; int strafe = 1; int swingSeen = 0; Move moveSeen = Move::None; double rollA = 1, rollS = 0, idle = 0; int left = -1; bool flee = false;   // flee: he walks away from him, not to him
    int parries = 0, rolls = 0, blocks = 0, baits = 0, bashes = 0, attacks = 0, foreseen = 0;   // (counted, for the tests)
    Moment moment(double dist) const;                // what it looks like to the hero
    const HeroSeen& seen(double late) const;         // him, that long ago
    void start(const MeshModel& m, const HeroClips& base, const CombatClips& c, const TwinRules& r, uint32_t seed);
    void mind(const MeshModel& m, const TwinRules& r, const TwinSenses& s, const Habits& h, double dt);   // ... presses his keys
    // his keys do what they do to the hero: the pose; how he moves goes into `run` (for enemyWalk)
    std::vector<double> move(const MeshModel& m, const HeroClips& base, const TwinRules& r, const TwinSenses& s, EnemyRun& run, double dt);
    void stop();                                     // he was hit, or is on his knee: whatever he did is over
};
constexpr float kSeenElsewhere = 0.35f, kSeenWatching = 0.7f;   // how much his other fights tell it; and those it stands by and watches
Moment enemyMoment(const EnemyDef& d, const EnemyRun& r, double dist);   // what another enemy looks like to the hero
bool twinFits(const MeshModel& hero);                // the model has what he needs
double twinReach(const TwinRules& r);                // from here a cut lands (blocks)
float twinDamage(Move m);                            // a cut's share of his damage

}
