// combat.h : ZS-Engine's sword and shield (Lorey's ss_* clips) - a layer over the hero animator's pose.
// Drawn, he stands in ss_guard (only his upper body while he walks). Attacks are pieces: windup -> strike -> recover. Attack pressed during a
// strike or early in its recover queues the next hit (light 1 -> 2 -> 3), which starts where the strike ended (the recover is skipped);
// Attack still held when a light windup ends turns it into the heavy attack. Block (held), parry and the shield bash have their own keys.
#pragma once
#include "meshmodel.h"
#include <string>
#include <vector>

namespace mc {

enum class Move { None, Light1, Light2, Light3, Heavy, Bash, COUNT };
enum class Piece { Windup, Strike, Recover };
struct MoveClips { std::string windup, strike, recover; int activeFrom = 1, activeTo = 4; };   // active: the strike's frames that hit (1 = its first, inclusive, 24 fps)
struct CombatClips {
    MoveClips move[(int)Move::COUNT];
    std::string guard = "ss_guard", block = "ss_block", blockHit = "ss_block_hit", parry = "ss_parry", parryRecover = "ss_parry_recover";
    int parryFrom = 2, parryTo = 6;   // ss_parry's frames that deflect
    float cancelAfter = 4 / 24.f;     // a recover can be cut (by a roll, a block, the next attack) this long after it starts (its "hold")
    float queueUntil = 0.5f;          // Attack pressed until this far into a recover (0..1) still chains the next hit
    CombatClips();
};
const char* moveName(Move m);

struct CombatInput {
    bool armed = false;               // his sword is in his hand: the guard stance, attacks
    bool shield = false;              // his shield is on his arm: block, parry, bash
    bool attack = false, block = false, parry = false, bash = false;   // the keys held this frame
    float moving = 0;                 // how much he is walking (0..1): only his upper body takes the stance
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
    bool canCancel = true;            // nothing playing, or a recover past its hold: a roll may cut it
};
// a roll (or anything else) cuts what is playing
void combatCancel(CombatState& s);
// a hit on his raised shield: ss_block_hit, back to blocking
void combatBlockHit(CombatState& s);
// moves the state on by in.dt and lays the combat pose over `pose` (the hero animator's)
void combatUpdate(const MeshModel& m, const CombatClips& c, CombatState& s, const CombatInput& in, std::vector<double>& pose);
// the parts that make his upper body (the torso and everything hanging from it): they take the stance while his legs walk
std::vector<char> upperBody(const MeshModel& m);

}
