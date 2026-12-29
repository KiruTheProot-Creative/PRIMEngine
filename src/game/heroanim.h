#pragma once
// heroanim.h : ZS-Engine's hero animator. Plays a humanoid's clips by what he does: standing, walking and running (each clip played at the
// speed its own feet move, so they never slide), moving while locked on (backwards, sideways), crouching, jumping (the push-off comes from the
// clip), landing and rolling (the roll moves him by its own distance curve, with frames where he can't be hit). Clips blend into each other;
// turns always blend the short way round.
#include "meshmodel.h"
#include <string>
#include <vector>

namespace mc {

struct StairClips;   // stairs.h
struct HeroClips {   // which clip plays what (names in the model), and how fast each moving clip's feet go (model pixels a second)
    std::string idle = "idle", walk = "walk", run = "run", sprint = "sprint", walkBack = "walk_back", strafeLeft = "strafe_left", strafeRight = "strafe_right";
    std::string crouchIdle = "crouch_idle", crouchWalk = "crouch_walk", crouchEnter = "crouch_enter", crouchExit = "crouch_exit";
    std::string jumpStart = "jump_start", jumpRise = "jump_rise", jumpFall = "jump_fall", jumpLand = "jump_land";
    std::string rollForward = "roll_forward", rollLeft = "roll_left", rollRight = "roll_right";
    std::string rollBonk = "roll_bonk";   // (v29) a roll into a wall: hits it head first, sits dazed, gets up; ends 8 px back
    float bonkUntil = 5 / 24.f, exitBonk = 30 / 24.f;   // a roll bonks while its dive lasts (frames 0-5); a roll or block can leave the bonk from its frame 30
    std::string dodgeBack = "dodge_back";   // a quick backstep (Lorey's v23): Dodge + Back while targeting, or Dodge with no direction
    std::string ledgeGrab = "ledge_grab", ledgeHang = "ledge_hang", ledgeClimb = "ledge_climb";   // (posed from the ledge's edge, not his feet)
    // v27 (Lorey's audit): in-betweens, hits, drinking, resting, moving along a ledge
    std::string shimmyLeft = "ledge_shimmy_left", shimmyRight = "ledge_shimmy_right", ledgeDrop = "ledge_drop";
    std::string turnLeft = "turn_left", turnRight = "turn_right", turnAround = "turn_180", runStop = "run_stop";
    std::string runJumpStart = "run_jump_start", runJumpAir = "run_jump_air", landRun = "land_run", landHard = "land_hard";
    std::string hitFront = "hit_front", hitBack = "hit_back", hitLeft = "hit_left", hitRight = "hit_right", stagger = "stagger", knockdown = "knockdown", getUp = "get_up";
    std::string drink = "use_drink", restEnter = "rest_enter", restLoop = "rest_loop", restExit = "rest_exit";
    // swimming and diving (v27): on the surface, under it, going between them, diving in, falling in, climbing out (posed from the bank's edge)
    std::string swimIdle = "swim_idle", swim = "swim", swimFast = "swim_fast", underIdle = "swim_under_idle", under = "swim_under", underFast = "swim_under_fast";
    std::string diveDown = "swim_dive_down", surfaceUp = "swim_surface", diveStart = "dive_start", diveFall = "dive_fall", diveEnter = "dive_enter", waterLand = "water_land", waterExit = "water_exit";
    // v34 (Lorey): locked on in eight directions (all 18 frames, their feet in step), livelier standing, out of breath
    std::string walkFL = "walk_fl", walkFR = "walk_fr", walkBL = "walk_bl", walkBR = "walk_br", walkGuard = "walk_guard";
    bool guardJumps = false;          // (v49) locked on, his weapon has jumps of its own out of the fighting stance (and back into it)
    bool eight = false;               // the model has them (heroClipSet finds out): the two nearest are blended by the stick's angle
    float guardPx = 36, guardBackPx = 28;   // how fast their feet go: ahead and sideways, the three backward ones
    std::string idleLook = "idle_look", idleShoulder = "idle_shoulder"; float idleAfter = 10;   // standing this long: one of them now and then
    std::string windedEnter = "winded_enter", windedLoop = "winded_loop", windedExit = "winded_exit";
    float swimPx = 18, swimFastPx = 34, underPx = 16, underFastPx = 30;   // (Lorey's proposed speeds, model pixels a second)
    float diveLeaves = 9 / 24.f, diveRunFrom = 4 / 24.f;   // dive_start: the feet leave the ground; from a run it starts here (skipping the crouch)
    float exitWater = 24 / 24.f;      // water_exit: a move can leave it from here
    float walkPx = 24, runPx = 45.3f, sprintPx = 90, backPx = 15, strafePx = 10.4f, crouchPx = 11.3f;
    float pushOff = 0.083f;           // seconds into jump_start: the feet leave the ground (v21: frame 2; 0: the jump goes up at once)
    float rollPx = 56;                // how far a roll goes (model pixels)
    float iFrom = 4 / 24.f, iTo = 12 / 24.f;   // a roll's frames where nothing hurts him (seconds into the roll)
    float stepPx = 24, stepIFrom = 2 / 24.f, stepITo = 7 / 24.f;   // the backstep: how far back (model pixels), its frames where nothing hurts him
    float hardFall = 3;               // a fall from higher than this (blocks) lands hard (land_hard)
    float landRunFrame = 15 / 18.f;   // land_run ends on this point of the jog's stride
    float drinkAt = 16 / 24.f;        // use_drink: the sip (the flask's effect)
    float shimmyPx = 8;               // moving along a ledge (model pixels a second)
    float turnSpeed = 1.4f;           // the turn clips play this much faster (they hold up walking off)
    float getUpAfter = 0.6f;          // knocked down: he lies this long before getting up by himself (any key: at once)
    // early exits (seconds into the clip): a move from then on blends out of it (Lorey's v27 table)
    float exitRoll = 13 / 24.f, exitStep = 10 / 24.f, exitLand = 6 / 24.f, exitHard = 12 / 24.f, exitTurn = 9 / 24.f, exitTurn180 = 13 / 24.f, exitGetUp = 20 / 24.f, exitRest = 10 / 24.f, exitClimb = 21 / 24.f;
};
// how far a roll has gone (0..1 of its distance) a time into it, on Lorey's curve (v27: 16 frames at 24 fps; frames 0 to 13 as before)
float heroRollDone(float t, float length);
float heroBackstepDone(float t, float length);   // the same for the backstep (v27: 12 frames; he only moves in the air, f3 to f9)

struct HeroInput {
    double fwd = 0, side = 0;         // speed along where he faces / to his right (blocks a second)
    double vy = 0; bool onGround = true;
    bool crouch = false, lockedOn = false;
    bool sprinting = false;           // Sprint held: the sprint clip takes over from the run (from about run speed)
    int ledge = 0;                    // on a ledge: 1 hanging (ledge_grab, then ledge_hang), 2 climbing up (ledge_climb) - the pose is then from the edge
    const std::vector<double>* own = nullptr;   // ledge 4: climbing a ladder or a wall - that pose (climb.h)
    int shimmy = 0;                   // hanging: moving along the ledge (-1 his left, 1 his right)
    int swim = 0;                     // in deep water: 1 on the surface, 2 under it (ledge 3: climbing out, water_exit)
    bool swimFast = false;            // Sprint held while swimming (the crawl / the dolphin kick)
    bool moveInput = false;           // a move key is held (early exits)
    bool anyInput = false;            // any key at all (a knocked-down hero gets up)
    double fallBlocks = 0;            // in the air: how far he has come down from the top of the fall
    double pxBlocks = 1 / 16.0;       // one model pixel, in blocks (the model's scale)
    bool relaxed = false;             // nothing in his hands, nobody to fight: he may look around after a while (idle_look, idle_shoulder)
    const StairClips* stairs = nullptr; int stair = 0, stairWay = 0; double stairU = 0;   // on stairs (stairs.h): which kind, up (1) or down (-1) them, how far along the way he goes (blocks)
    bool winded = false;              // out of stamina: standing still he bends over to breathe (winded_*) until this goes off or a key is pressed
    float dt = 0;
};
enum class HeroShot { None, JumpStart, Land, Roll, CrouchEnter, CrouchExit, Turn, RunStop, LandRun, LandHard, Stagger, Knockdown, Lying, GetUp, RestEnter, Rest, RestExit, LedgeDrop,
                      DiveStart, DiveEnter, WaterLand, SwimDown, SwimUp, Bonk, IdleAct, WindedEnter, Winded, WindedExit, Use };   // Use: his hands on something (a chest, a lever, a thing on the ground, a heavy door)
struct HeroState {
    float phase = 0;                  // where in their stride the walk and run are (0..1: both start on the same foot)
    float phaseCrouch = 0, phaseBack = 0, phaseSide = 0;   // the same for crouch_walk, walk_back and the strafes: each by its own stride (0..1)
    float w8[8] = {}, wEight = 0, phase8 = 0;   // locked on in eight directions (ahead, then round to his right): each clip's share, how much they show, their stride
    float wStair = 0, wStairRun = 0; int stairKind = 0, stairWay = 0, stairOff = 0; double stairU = 0; float stairWalkPh = 0, stairRunPh = 0, stairSlip = 0; int stairSkip = 1; bool stairJog = false;   // on stairs: how much the stair clips show, the jogging one's share; stairOff: the tread his stride began on
    float tStill = 0; int idleActs = 0;   // standing still for this long; how many times he looked around
    float tIdle = 0, tCrouch = 0, tAir = 0;
    float wMove = 0, wRun = 0, wSprint = 0, wCrouch = 0, wAir = 0, wFall = 0, wBack = 0, wSideL = 0, wSideR = 0;
    float air = 0;                    // how long in the air
    HeroShot shot = HeroShot::None; int shotClip = -1; float shotT = 0, shotW = 0; int rollDir = 0;   // a one-off clip playing (a roll: 0 forward, -1 left, 1 right)
    bool pushed = false;              // this jump's push-off happened
    bool runJump = false;             // this jump is a running one (run_jump_start, run_jump_air, land_run)
    float speedPx = 0;                // his speed last frame (model pixels a second)
    float shotSpeed = 1;              // the one-off clip's playback speed
    float useLeave = 0;               // using something: from here on a move key ends it
    int over = -1; float overT = 0, overW = 0; bool overDrink = false;   // a clip over his upper body (a light hit, drinking)
    bool restWant = false;            // resting at a shrine (rest_enter, rest_loop until this goes off, rest_exit)
    float wSwim = 0, wUnder = 0, wSwimMove = 0, wSwimFast = 0, tSwim = 0;   // the swim blend: in the water, under it, moving, fast
    bool diving = false;              // a dive in progress (dive_start, dive_fall in the air, dive_enter on entering the water)
    bool crouchPrev = false;
    int ledgeMode = 0; float ledgeT = 0;   // the ledge clip playing (as HeroInput::ledge) and how far in
    std::vector<double> lastPose; float ledgeIn = 0;       // his pose last frame; grabbing hold: that posture fading into the ledge clip
    std::vector<double> ledgeEnd; float ledgeFade = 0;   // after a climb: its last pose, faded out into the normal ones
    // what happened this frame, for the game:
    bool pushOffNow = false;          // the feet leave the ground now: give him the jump's speed
    bool rolling = false, invulnerable = false; double rollMove = 0;   // a roll: how far he goes this frame (blocks, the way he rolls)
    float climbDone = 0;              // climbing a ledge: how far through the climb (0..1; 1: up - he stands on top)
    double rootX = 0, rootZ = 0, rootYaw = 0;   // root motion this frame (model pixels along the model's x / z; degrees about y): the game moves and turns him by it
    bool locked = false;              // the keys can't move him now (a stagger, lying, getting up, a hard landing, resting, a turn before it can be left)
    bool drinkNow = false;            // the sip, now (the flask works)
};
// starting things: a jump (from the ground), a roll (dir -1 left, 0 forward, 1 right, 2 the backstep); false: busy, or no clip for it
bool heroJump(const MeshModel& m, const HeroClips& c, HeroState& s);
bool heroRoll(const MeshModel& m, const HeroClips& c, HeroState& s, int dir);
// the model has the ledge clips (else the hero never grabs ledges)
// climbing over an edge: how far up (0 hanging .. 1 standing on top) and how far back over it he is at k (0..1) of the clip, by its own hips - a pull that goes in
// heaves carries him in heaves; from where the feet are on top he is all the way there by the early exit. (A clip that doesn't move them: an even curve)
void ledgeClimbPath(const MeshModel& m, const std::string& clip, double k, double& up, double& back);
bool heroCanLedge(const MeshModel& m, const HeroClips& c);
// v27: a turn on the spot (clip: c.turnLeft, c.turnRight or c.turnAround), stopping from a jog, a hit (0 front, 1 back, 2 his left, 3 his right:
// a light one over his upper body; 4 the stagger; 5 knocked down, then he gets up), drinking, resting (on, off), letting go of a ledge. false: busy or no clip
bool heroTurn(const MeshModel& m, const HeroClips& c, HeroState& s, const std::string& clip);
bool heroRunStop(const MeshModel& m, const HeroClips& c, HeroState& s);
bool heroHit(const MeshModel& m, const HeroClips& c, HeroState& s, int kind);
bool heroDrink(const MeshModel& m, const HeroClips& c, HeroState& s);
bool heroUseClip(const MeshModel& m, HeroState& s, const std::string& clip, float leave);   // his hands on something: the clip, once (the keys wait until `leave`)
bool heroRest(const MeshModel& m, const HeroClips& c, HeroState& s, bool on);
bool heroLedgeDrop(const MeshModel& m, const HeroClips& c, HeroState& s);
// swimming (v27): a dive from the edge (pushOffNow at its frame 9; from a run it skips the crouch), into the water (0 head-first: dive_enter,
// 1 feet-first: water_land), down from the surface, up to it; true: the clip plays. heroCanSwim: the model has the swim clips
bool heroCanSwim(const MeshModel& m, const HeroClips& c);
// a roll stopped by a wall during its dive: roll_bonk instead (true: it plays; the game faces him at the wall for a side roll)
bool heroBonk(const MeshModel& m, const HeroClips& c, HeroState& s);
bool heroDive(const MeshModel& m, const HeroClips& c, HeroState& s, bool fromRun);
bool heroIntoWater(const MeshModel& m, const HeroClips& c, HeroState& s, int how);
bool heroSwimDown(const MeshModel& m, const HeroClips& c, HeroState& s);
bool heroSwimUp(const MeshModel& m, const HeroClips& c, HeroState& s);
float heroClipTurn(const MeshModel& m, const std::string& clip);   // how far a clip turns his root about y from start to end (degrees, the model's own way)
int heroRootPart(const MeshModel& m);
// the clips for what he has drawn (Lorey's v26 weapon locomotion): prefix "" nothing, "ss_" sword and shield, "sw_" the sword alone.
// Each clip the model has with that prefix replaces the base one (the rest stay base). Locked on: standing is <prefix>guard (else
// ss_guard), walking forward <prefix>walk_guard. The legs of these clips are the base ones', so speeds and timings stay the same.
HeroClips heroClipSet(const MeshModel& m, const HeroClips& base, const std::string& prefix, bool lockedOn);
bool heroHasWeaponMoves(const MeshModel& m, const std::string& prefix);   // the model has that set (its idle, walk and run)
// a pose blended toward another (k 0: a, 1: b); turns the short way round
void heroPoseMix(const MeshModel& m, std::vector<double>& a, const std::vector<double>& b, float k);
// this frame's pose (9 numbers a part, as MeshModel::pose); moves the state on by in.dt
std::vector<double> heroPose(const MeshModel& m, const HeroClips& c, HeroState& s, const HeroInput& in);

} // namespace mc
