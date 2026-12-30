// combat.h : ZS-Engine's sword and shield (Lorey's ss_* clips) - a layer over the hero animator's pose.
// Drawn, he stands in ss_guard (only his upper body while he walks). Attacks are pieces: windup -> strike -> recover. Attack pressed during a
// strike or early in its recover queues the next hit (light 1 -> 2 -> 3, and -> 4 -> 5 if the model has them), which starts where the strike ended (the recover is skipped);
// Attack still held when a light windup ends turns it into the heavy attack. Block (held), parry and the shield bash have their own keys.
#pragma once
#include "meshmodel.h"
#include "objects.h"
#include <functional>
#include <string>
#include <vector>

namespace mc {
struct Json;

enum class Move { None, Light1, Light2, Light3, Heavy, Bash, Light4, Light5, RiseSlam, Spin, SprintCut, Counter, Charge, COUNT };   // (4 and 5: Lorey's v31, after the others so saved numbers keep their meaning)
enum class Piece { Windup, Strike, Recover, Hold };   // (Hold: between the windup and the strike, for as long as the key is held: the spin, the shield charge)
struct MoveClips { std::string windup, strike, recover; int activeFrom = 1, activeTo = 4; std::string hold; float cancel = -1; };   // cancel: its own cancelAfter (below 0: the set's)
// the moves he learns on the skill tree: Rising Slam (Attack out of a roll), Light Spin (Attack held: it takes the heavy's place), Long Stride (Attack
// while sprinting), Answering Cut (Attack after a parry that worked), Shield Charge (Bash while sprinting, held). Locked until learned
inline bool isShieldMove(Move m) { return m == Move::Bash || m == Move::Charge; }
inline bool isCharged(Move m) { return m == Move::Heavy || m == Move::Spin; }
inline bool isLight(Move m) { return m == Move::Light1 || m == Move::Light2 || m == Move::Light3 || m == Move::Light4 || m == Move::Light5; }
//   // active: the strike's frames that hit (1 = its first, inclusive, 24 fps)
struct CombatClips {
    MoveClips move[(int)Move::COUNT];
    std::string guard = "ss_guard", block = "ss_block", blockHit = "ss_block_hit", parry = "ss_parry", parryRecover = "ss_parry_recover";
    int parryFrom = 2, parryTo = 6;   // ss_parry's frames that deflect
    float cancelAfter = 4 / 24.f;     // a recover can be cut (by a roll, a block, the next attack) this long after it starts (its "hold")
    float queueUntil = 0.5f;          // Attack pressed until this far into a recover (0..1) still chains the next hit
    unsigned locked = 1u << (int)Move::RiseSlam | 1u << (int)Move::Spin | 1u << (int)Move::SprintCut | 1u << (int)Move::Counter | 1u << (int)Move::Charge;   // moves he has not learned
    void learn(Move m, bool on) { locked = on ? locked & ~(1u << (int)m) : locked | 1u << (int)m; }
    CombatClips();
};
CombatClips greatswordClips(const MeshModel* m = nullptr);   // (m: his model - since v41 the greatsword is a lot slower, and cuts on other frames)
        // (v34) gs_*: three lights and a heavy, a block with the blade; no parry, no bash
const char* moveName(Move m);

struct CombatInput {
    bool armed = false;               // his sword is in his hand: the guard stance, attacks
    bool shield = false;              // his shield is on his arm: block, parry, bash
    bool attack = false, block = false, parry = false, bash = false;   // the keys held this frame
    float moving = 0;                 // how much he is walking (0..1): only his upper body takes the stance
    bool stance = true;               // the raised guard over his body while armed (false: the weapon-movement clips' relaxed carry shows instead - not locked on)
    bool sprinting = false, afterRoll = false;   // he sprints; he comes out of a roll (its frame 12, or a moment after)
    float pace = 1, speed = 1;        // his sprint against the clips' 90 px a second; how fast his weapon swings
    float dt = 0;
};
struct CombatState {
    Move move = Move::None; Piece piece = Piece::Windup; float t = 0;   // the attack playing: its piece and how far into it
    Move next = Move::None; float nextLife = 0;   // the next hit, waiting (Attack pressed during a strike, or before the sword was drawn)
    bool holding = false;             // Attack held since it started this attack (held through the windup: the heavy attack)
    enum Guard { Off, Block, BlockHit, Parry, ParryRecover } guard = Off; float gt = 0;
    float wGuard = 0, wBlock = 0, tGuard = 0, tBlock = 0, wAct = 0;
    std::vector<double> from; float xf = 1;   // crossfading from this pose (a sudden change: into the heavy attack, a cancel)
    std::vector<double> last;         // last frame's combat pose (to crossfade from)
    bool attackPrev = false, parryPrev = false, bashPrev = false;
    // what happened this frame, for the game:
    bool busy = false;                // attacking or parrying: he doesn't walk
    bool active = false;              // the strike's hitting frames: the blade (or the shield, bashing) hurts
    int swing = 0;                    // counts strikes: a target is hit once per swing
    bool blocking = false, parryWindow = false;
    float holdT = 0, parried = 0; bool full = false, touched = false;   // how long the key is held in Hold; a parry worked this long ago (counts down); the spin is fully charged; the shield charge met someone (the game says so)
    double stepPx = 0;                // (v30) how far the attack carries him this frame (model pixels, ahead +): the clips play in place
    bool canCancel = true;            // nothing playing, or a recover past its hold: a roll may cut it
};
// a roll (or anything else) cuts what is playing
void combatCancel(CombatState& s);
inline void combatParried(CombatState& s) { s.parried = 0.9f; }   // his parry worked: an Answering Cut is possible now
// a hit on his raised shield: ss_block_hit, back to blocking
void combatBlockHit(CombatState& s);
// moves the state on by in.dt and lays the combat pose over `pose` (the hero animator's)
void combatUpdate(const MeshModel& m, const CombatClips& c, CombatState& s, const CombatInput& in, std::vector<double>& pose);
// hits: a blade swept from last frame's line (a0-a1) to this frame's (b0-b1) - does it touch a standing body (a capsule: feet, height, radius)?
// where: about where it touched. A sphere (the shield, bashing) the same way.
double segmentDistance(V3 p0, V3 p1, V3 q0, V3 q1, V3* onP = nullptr);
// not locked on he turns to face the way he walks: his own walking only. A swing's steps (its recovery steps back), a blow that throws him
// back or a slope move him without turning him (turned to a step back, "back" is the other way, and he whirls round and round)
double turnToWalk(double yaw, V3 vel, bool keysHeld, bool carried, double dt);
// the blade's way through the air: points of one swing, newest last; smooth in between (the blade keeps its length)
struct SwingPt { V3 a, b; float age = 0; int cut = 0; };   // a: by the guard, b: the tip; cut: which swing
std::vector<SwingPt> smoothSwing(const std::vector<SwingPt>& pts, int steps);
bool bladeHits(V3 a0, V3 a1, V3 b0, V3 b1, V3 feet, double height, double radius, V3* where = nullptr);
bool sphereHits(V3 c, double r, V3 feet, double height, double radius);

// a training dummy (until there are enemies): takes hits, wobbles, gets stunned (then a finisher can be done on it), falls over at 0 health
struct TrainingDummy {
    float hp = 100, maxHp = 100;
    float stun = 0;                   // the stun meter (100: stunned)
    float stunned = 0;                // stunned for this long (seconds)
    float down = 0;                   // knocked out: lying down for this long, then up again with full health
    float sinceHit = 99, flash = 0;
    float wob = 0, wobV = 0; double wobYaw = 0;   // wobbling from a hit (degrees), which way (the hit's direction, degrees round)
    int lastSwing = -1;               // each swing hits it once
    float stunTime = 5;
    struct Pop { float dmg, age; V3 at; }; std::vector<Pop> pops;   // damage numbers floating up
    bool hit(Move m, int swing, V3 at, double fromYawDeg, float dmgMul = 1, float stunMul = 1);   // false: this swing already hit it (or it is down)
    bool hitBy(float dmg, float stunAdd, V3 at, double fromYawDeg);   // a spell, an arrow: any amount (false: it is down)
    void update(float dt);
    bool canFinish() const { return stunned > 0 && down <= 0; }
    void finished() { hp = 0; stunned = 0; stun = 0; down = 4; }   // (a finisher kills it)
};
// finishers (Lorey's fin_* clips, v22 and v38): a paired animation - the hero's clip and the victim's, the same length, from frame 0. The victim
// stands at (0, 0, -off) in the hero's frame (model pixels), turned to face him; at the end the hero has moved by `end` (his own frame)
struct FinisherDef {
    std::string weapon; bool split = false; float behind = 0;   // "greatsword": only with one; split: the victim falls apart in two halves; behind: this much room he needs at his back (blocks)
    bool needsShield = false; float left = 0;                 // (v50) only with a shield worn; room to his left too: then all of it is looked at (room, left, behind), level ground and nothing in it
    std::string name, hero, victim; float offPx = 17; V3 endPx{ 0, 0, 0 };
    V3 cutVel{ 0, 0, 0 }, cutSpin{ 0, 0, 0 };   // a part the clip cuts off (its size keys drop to 0: the head): how it flies (px/s, deg/s, the hero's frame: +x his right, -z ahead)
    // the events (Lorey's finishers JSON; frames at 24 fps, counted in the clips)
    struct Range { float from = 0, to = 0, k = 0; };   // frames from..to (inclusive), a strength (slow motion: the speed)
    std::vector<std::pair<int, int>> hitStops;        // (frame, how many frames it holds)
    std::vector<Range> slow, shake, flash;
    struct Blood { int frame = 0; std::string bone; bool atJoint = true; V3 point{ 0, 0, 0 }, vel{ 0, 0, 0 }; int count = 20; float spread = 5; };   // point: model px at rest (Blockbench's own axes); vel: px/s, the hero's frame
    std::vector<Blood> blood;
    V3 room{ 1.5, 0.6, 2 };                           // the level, open room it needs: ahead, to his right, high (blocks)
    float victimPx = 1;                               // the victim's model pixels are this many times the hero's (a skeleton: bigger than he is)
    std::pair<float, float> eyesOut{ -1, -1 };        // its glowing eyes flicker and go out between these frames
    std::vector<std::pair<int, std::string>> marks;   // what happens when (frame, Lorey's word: chop, break_apart ...), for sounds
    int bloodFlick = -1;                              // the hero flicks the blood off his blade (frame; -1: none)
    struct CamKey { float frame = 0; V3 pos{ 0, 0, 0 }, target{ 0, 0, 0 }; float fov = 46; };   // the hero's frame at the start, px; vertical view angle
    std::vector<CamKey> camera;
    float speedAt(float frame) const;                 // slow motion here (1: none)
    float shakeAt(float frame) const, flashAt(float frame) const;
    bool cameraAt(float frame, V3& pos, V3& target, float& fov) const;   // between its keys
};
const std::vector<FinisherDef>& finisherList();   // the ones built in (from Lorey's notes; no camera or events)
// read Lorey's finishers JSON ("finishers": { "kneel": {...}, ... }) into the list: a finisher with the same hero clip is replaced, a new one added
bool loadFinishers(const std::string& json, std::vector<FinisherDef>& list, std::string* error = nullptr);
bool loadFinishers(const Json& read, std::vector<FinisherDef>& list, std::string* error = nullptr);   // (already read)
// a part cut off (a finisher's head): its own triangles as a model, flying, falling and bouncing on its own
MeshModel partModel(const MeshModel& body, int part);   // just that part's triangles (same picture and size), as they are at rest
// where that model sits so it covers the part as the body is posed (the body drawn as bodyAt)
bool placePart(const MeshModel& body, const std::vector<double>& pose, const WorldObject& bodyAt, int part, const MeshModel& piece, WorldObject& out);
struct LoosePiece {
    WorldObject at;                   // where it is drawn (its model: partModel's)
    V3 vel{ 0, 0, 0 }, spin{ 0, 0, 0 };   // blocks/s; degrees/s about the world's axes
    float age = 0; bool resting = false; uint32_t owner = 0;
};
MeshModel bloodDropModel();   // a drop of blood: a dark red cube one model pixel across
// one step: gravity, the spin, bouncing off solid ground (solid: is this point inside something solid), coming to rest
void loosePieceStep(LoosePiece& p, const MeshModel& piece, double dt, double gravity, const std::function<bool(V3)>& solid);
// how far a clip has carried him, a time into it (Lorey's v30, v31 and v34 tables; model pixels, ahead +; 0: a clip that stays where it is)
double combatTravel(const std::string& clip, float t, float length = 0);   // (length: the clip's, which says whose table: the greatsword got slower)
bool combatSteps(const MeshModel& m);   // the model's attacks step (v30 or newer: made to be moved by the tables; older ones stand)
float moveDamage(Move m);
float moveStun(Move m);

// the parts that make his upper body (the torso and everything hanging from it): they take the stance while his legs walk
std::vector<char> upperBody(const MeshModel& m);

}
