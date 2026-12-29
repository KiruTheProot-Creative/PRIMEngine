// enemy.h : enemies (the Enemies window writes enemies.txt): what a kind of enemy is, and how one of them thinks - standing about, noticing
// him, running at him, circling on guard, attacking (windup, strike, recover), flinching, staggering, falling apart into a heap, rising from it.
// Its clips are found by their names after a prefix (Lorey's skeleton: skel_). Plain C++, tested on Linux.
#pragma once
#include "meshmodel.h"
#include "sound.h"
#include "../world/world.h"
#include "npcmove.h"
#include <map>
#include <string>
#include <vector>

namespace mc {

// one attack: the clips <prefix><clip>_windup / _strike / _recover, or in several parts <clip>_1_windup, _1_strike, _2_windup, _2_strike, _2_recover
struct EnemyAttack {
    std::string clip; float damage = 14;
    float nearPx = 17, farPx = 43;                   // where its blade reaches, straight ahead (model pixels)
    int from = 2, to = 5, from2 = 2, to2 = 5;        // the strike's frames that hurt (1: its first; 24 a second); its later parts'
    float weight = 1;                                // how often it is chosen
    float lunge = 0;                                 // winding up too far away, he comes this fast (model pixels a second)
    bool heavy = false;                              // lands with a thud on the strike's last frame
    float later = 0;                                 // the damage of its later parts (0: the same)
    std::string body;                                // its first part hits with this bone, not the blade (a shoulder); several: head+jaw
    bool bodyAll = false;                            // ... and so do all its parts (a beast's teeth)
    float feel = 1;                                  // how much harder it feels than it hurts (a shield bash: little damage, but he staggers)
    bool bodyHit(int part) const { return !body.empty() && (part == 0 || bodyAll); }
};
struct EnemyDef {
    enum Snd { Notice, Step, Swing, Thud, Hurt, Stagger, Fall, Rise, Skull, Vanish, Appear, Dodge, Burn, Howl, Block, GuardBreak, SOUNDS };
    std::string id, name, model, prefix = "skel_", weapon;   // weapon: a sword of the project (Player > weapons), in his hand
    float size = 1;                                  // against the hero's pixels
    float health = 70, poise = 100;                  // poise: this much stagger and he is on his knee
    float openDamage = 1.5f;                         // hits while he kneels count this much
    int lumen = 10;                                  // what he leaves
    int rises = 0;                                   // gets up again after dying, this many times (pays the last time only)
    float sight = 14, hearing = 4, lose = 22;        // sees him this far ahead; notices him this near whichever way he looks; gives up beyond this (blocks from where he stood)
    float speed = 1;                                 // how fast he moves (1: as his clips step)
    float pause0 = 0.5f, pause1 = 1.5f;              // on guard between two attacks (seconds)
    float kneel = 2.5f;                              // his poise broken: this long on his knee, open to a finisher (seconds; needs a <prefix>stunned clip)
    int atOnce = 3; float call = 9;                  // in a group: this many attack together (1 a duel, 2 now and then two, 3 brutal); wakes friends this near (blocks)
    bool boss = false;                               // a boss: no finisher on him, hits don't stop his attacks, a big health bar; he does not turn into light when he falls (lumenlight.h)
    SoundUse music;                                  // plays while he fights
    SoundUse talkMusic;                              // a boss with a scene before the fight (cutscene.h): plays while he talks
    std::string codex;                               // its page in the codex by the page's drawing ("": found by its name, "none": it has none)
    std::string shield;                              // a shield's model on his right forearm (with <prefix>block clips he raises it when the hero swings)
    std::vector<std::string> furs;                   // other pictures for his model (files in the project's enemies folder): each one placed wears one of them
    bool howls = false;                              // now and then, standing about (<prefix>howl)
    std::string cape;                                // a cape model on his back (cape.h)
    std::string leaves;                              // a boss: the item he leaves behind; his sword stays in the floor, the hero pulls it out
    bool blood = false;                              // he bleeds: from hits and in finishers (else splinters of bone)
    bool eyes = true; uint32_t eyeColor = 0xA24CFF;  // glowing eyes (the picture's violet pixels on his head)
    bool inOrder = false;                            // his attacks one after the other, always the same way round (else by weight)
    std::vector<EnemyAttack> attacks; SoundSet sounds[SOUNDS];   // (several for one moment: a random one each time)
    const char* problem(const MeshModel* m) const;   // what is missing ("": nothing)
};
// what a kind's clips cannot hold (Lorey's .json next to its model): how far it goes while they play, where the blade is, how it burns away
struct EnemyMoves {
    std::string prefix; std::map<std::string, std::vector<float>> ahead, side;   // by clip: the way gone at each frame (model pixels; + ahead, + to his right)
    std::map<std::string, float> speed;              // looping clips: as they step (pixels a second)
    std::map<std::string, std::pair<float, float>> blade;   // strikes: the frames in which the blade is ahead of him
    bool hasGrip = false; V3 grip{ 0, 0, 0 };        // the point of his sword (its file's pixels) that l_grip holds
    std::vector<std::pair<float, float>> glow, burnt;   // his defeat: frame, how much (0..1)
    bool load(const std::string& json);              // false: not such a file
    static double at(const std::vector<float>& t, double frame); static float curve(const std::vector<std::pair<float, float>>& c, double frame);
    double gone(const std::map<std::string, std::vector<float>>& t, const std::string& clip, double from, double to) const;   // the way between two moments of a clip (seconds)
    bool burns() const { return !burnt.empty(); }
};
const char* enemySoundName(int s);
bool looksLikeEnemy(const MeshModel& m, std::string* prefix = nullptr);        // has <prefix>idle, _run, _guard and an attack
EnemyDef enemyFromModel(const MeshModel& m, const std::string& name);          // filled in from its clips (known attacks: Lorey's numbers)
struct EnemyBook {
    std::vector<EnemyDef> list, extra;               // extra: made while playing (the Shifter): found like the others, never listed or saved
    std::string shifter;                             // the Shifter's settings (shifter.h), as their lines in the file
    const EnemyDef* find(const std::string& id) const; EnemyDef* find(const std::string& id);
    std::string freeId(const std::string& name) const;
    bool save(const std::string& path) const; bool load(const std::string& path);
};

enum class EnemyState { Idle, Notice, Chase, Guard, Attack, Hit, Stagger, Collapse, Pile, Rise, Home, Finished, Dodge, Blink, Down, Block };   // (Down, v44: knocked over by a shield - part 0 he falls, 1 he lies there, 2 he gets up)
//   // (Block: behind his shield - part 0 it comes up, 1 it is up, 2 it caught a blow, 3 it goes down, 4 a heavy blow broke through)
//   // (Finished: the hero's finisher plays on him; then he lies as it left him, for good. Blink: gone in smoke, back somewhere else)
struct EnemySenses {
    double dist = 1e9, up = 0;                       // to the hero, flat (blocks); how much higher he is
    double angle = 0;                                // how far he has to turn to face him (degrees, + the way yaw grows)
    bool sees = false;                               // nothing solid between
    bool heroAlive = true, mayAttack = true;         // (mayAttack: not too many of them are at it already)
    double home = 0, homeTurn = 0;                   // how far from where he belongs; to face the way he stood
    double bodyR = 0.3;                              // the hero's
    // in a group (enemypack.h)
    bool together = false, start = true, called = false;   // others fight him too; may begin an attack this moment; a friend woke him
    double arc = 0, ring = 3, mood = 1; int drift = 1;     // his place round the hero: this far along the ring, which is this wide; his pauses times this; which way they circle
    bool open = false;                               // the hero drinks or is out of breath: now
    bool swung = false;                              // the hero just began a cut
    const EnemyMoves* moves = nullptr;               // his kind's
    double noise = 1;                                // how loud the hero is (0.9: heard only from 0.9 times as near)
    double stuck = 0;                                // he has wanted to walk for this long and couldn't (seconds)
};
struct EnemyRun {
    EnemyState st = EnemyState::Idle; double t = 0;  // how long in it
    float hp = 1, poise = 0; bool set = false;
    float tough = 1, firm = 1;                       // the journey's level: his health and his poise, times this (enemyLevel)
    std::string clip; double ct = 0; bool cut = false;   // what plays; cut: it changed this step (blend from the last pose)
    int atk = -1, part = 0, piece = 0; double pt = 0;    // the attack: which, its part, 0 windup 1 strike 2 recover, how far into it
    bool active = false; int swing = 0;              // the blade hurts now; counts strikes
    double ahead = 0, side = 0, turn = 0;            // how he moves now (model pixels a second); how fast he may turn toward where he goes (degrees a second)
    bool face = false;                               // ... to face the hero (else the way he walks)
    double wait = 0, seen = 0, unseen = 0, fidget = 8; int strafe = 0, next = -1, flinches = 0, order = 0; bool around = false;   // (around: running to another side of him)
    double calm = 0, sinceHit = 99;
    float eyes = 1; int risesLeft = 0; bool heap = false, dead = false;   // heap: lies there as bones from the start; dead: for good (its Lumen taken)
    double wake = -1; unsigned sounds = 0; bool died = false;             // this step: the sounds to play (1 << Snd); he just died for good
    uint32_t rng = 1; float rnd() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; }
    float kneelMul = 1; bool byParry = false;        // this time he stays on his knee this many times as long; it was a parry that brought him there
    double dodgeWait = 3, blinkWait = 6, farT = 0; int threats = 0, dodgeAt = 3, hurts = 0; double blockWait = 0, howlT = 30; bool hidden = false, leap = false, back = false, quick = false;   // hidden: in no place at all; leap (this step): he needs a new place; back: he is there again; quick: his next windup is shorter
    bool down() const { return st == EnemyState::Collapse || st == EnemyState::Pile || st == EnemyState::Finished; }
    bool awake() const { return !down() && st != EnemyState::Idle && st != EnemyState::Home; }
    bool fair() const { return set && !down() && !hidden; }     // can be hit, locked on
};
void enemyStart(const EnemyDef& d, EnemyRun& r, bool heap, bool dead, uint32_t seed);
void enemyLevel(EnemyRun& r, float health, float poise);   // (changed in a fight: he keeps his share of both)
inline float enemyHealth(const EnemyDef& d, const EnemyRun& r) { return d.health * r.tough > 1 ? d.health * r.tough : 1.f; }
inline float enemyPoise(const EnemyDef& d, const EnemyRun& r) { return d.poise * r.firm > 1 ? d.poise * r.firm : 1.f; }
void enemyStep(const EnemyDef& d, const MeshModel& m, EnemyRun& r, const EnemySenses& s, double pxBlocks, double dt);
// a blow: damage, how hard it staggers, from which side (0 ahead, 1 behind, 2 left, 3 right). What it really took (-1: he can't be hit now)
// breaks: heavy enough to go through a raised shield (a light one from the front is caught: 0)
float enemyHit(const EnemyDef& d, EnemyRun& r, float dmg, float stagger, int side, bool breaks = false);
inline bool enemyShielded(const EnemyRun& r) { return r.st == EnemyState::Block && ((r.part == 0 && r.t > 0.1) || r.part == 1 || r.part == 2); }
bool enemyKnock(const EnemyDef& d, const MeshModel& m, EnemyRun& r);   // (v44) a shield after a parry: he falls over backwards, lies there, gets up. False: he can't (a boss, no clips for it)
void enemyParried(EnemyRun& r);                      // his blade knocked away: on his knee
double enemyKneels(const EnemyDef& d, const MeshModel& m, float mul = 1);                    // from his poise breaking until he stands again (seconds)
bool enemyFinishable(const EnemyDef& d, const MeshModel& m, const EnemyRun& r);   // on his knee now, time enough for a finisher
bool enemyBlinkSpot(const World& w, V3 from, V3 home, double leash, V3 hero, double look, double pxBlocks, uint32_t rnd, V3& out);   // a place for him to come back: 3 to 5 blocks from the hero, rather behind or beside him, on his floor, in his sight, not in a wall
double finisherRoom(const World& w, V3 feet, double yaw, const struct FinisherDef& f);   // how much of the room it needs is there (1: all; steps and slopes are fine, walls and pits not; yaw: radians, sin x cos z)
int finisherPick(const std::vector<int>& which, const std::vector<double>& room, const std::vector<int>& used, uint32_t rnd);   // of these: one that fits (none: one of those that nearly do), the one played least so far; -1: none at all
double enemyRing(const EnemyDef& d, double pxBlocks);   // where he waits for his turn: just out of his reach (blocks)
std::vector<std::string> enemyPieces(const MeshModel& m, const EnemyDef& d, const EnemyAttack& a);   // windup, strike, (windup, strike ...) recover: the clips; empty: not all there

// ---- his footing: the ground there, blocks of any shape, smooth ground and objects alike (up / down: how far from p.y to look). False: none, or a wall
bool enemyFloor(const World& w, V3 p, double up, double down, double& y);
bool enemyStraight(const World& w, V3 a, V3 b);      // he can walk straight there: ground all the way, no step or drop too high
NpcCell enemyCell(const World& w, int x, int y, int z);   // looking for a way round: can he stand in this block's column

// ---- his walking: where he is and where to, one step at a time (all of it here, so the tests walk him exactly as the game does)
struct EnemyWalk {
    V3 pos{ 0, 0, 0 }, shove{ 0, 0, 0 }; double heading = 0;   // which way he faces (degrees)
    double vy = 0, off = 0; bool ground = true;      // off: drawn this much higher or lower, easing over a step
    double noWay = 0, detour = 0, wayT = 0; bool straight = true; NpcWay way; V3 wayTo{ 0, 0, 0 }; size_t wp = 0;
};
// goal: where he walks to; angle / homeTurn: as in EnemySenses; budget: milliseconds left for looking for ways this frame
void enemyWalk(const World& w, EnemyWalk& k, const EnemyRun& r, V3 goal, double angle, double homeTurn, double tall, double pxBlocks, double dt, double& budget);

// his glowing eyes: the middles of the strongly violet dots on his head (file units, at rest; at most two), and the way they look
struct EnemyEyes { int part = -1; std::vector<V3> at; V3 out{ 0, 0, -1 }; };
EnemyEyes enemyEyes(const MeshModel& m);

} // namespace mc
