// archery.h : the bow (Lorey's bow_* clips, ZS-Engine-animation-notes.md "Bow") - a layer over the hero animator's pose, like the sword's,
// and the arrows it looses. Attack pressed: bow_draw, then bow_aim for as long as it is held (blended with bow_aim_up / bow_aim_down by
// the aim's pitch), let go: bow_release (the arrow leaves on its first frame) and bow_recover. Let go during the draw: it looses when the
// draw ends (a quick shot); pressed again during the recover: bow_quick_draw. Aiming around turns his upper body (the torso), the legs
// planted; the game turns his feet when the twist passes 45 degrees.
#pragma once
#include "meshmodel.h"
#include <functional>
#include <string>
#include <vector>

namespace mc {

struct BowClips {
    std::string idle = "bow_idle", draw = "bow_draw", quick = "bow_quick_draw", aim = "bow_aim", up = "bow_aim_up", down = "bow_aim_down", release = "bow_release", recover = "bow_recover";
    std::string nock = "bow_nock", drawGuard = "bow_draw_guard", letDown = "bow_let_down";   // (v34) shooting again without lowering the bow; from bow_guard to full draw; back to it without shooting
    float upDeg = 40, downDeg = 35;   // what bow_aim_up / bow_aim_down are aimed at
    float fullDraw = 0.5f;            // held at full draw this long: full power
};
struct BowInput {
    bool armed = false;               // the bow is in his hand
    bool attack = false;              // the key held this frame
    bool canShoot = true;             // there is an arrow to nock (else pressing does nothing)
    float pitchDeg = 0;               // the aim, up +
    float twistDeg = 0;               // his upper body turned from his facing (in the model's own turn about y)
    float moving = 0;                 // how much he is walking (0..1): only his upper body takes the bow
    bool idleOff = false;             // the animator already holds the bow (Lorey's v27 bow_guard set): no bow_idle over it
    bool guard = false;               // he stands in bow_guard (locked on): the draw starts from there
    bool letDown = false;             // at full draw: lower the bow again, the arrow kept
    float dt = 0;
};
struct BowState {
    enum Stage { Idle, Draw, Aim, Release, Recover, Nock, LetDown } stage = Idle;
    float t = 0, held = 0;            // how far into the stage; how long at full draw
    bool again = false, fromGuard = false;   // Attack pressed during the release: the next arrow at once; this draw is bow_draw_guard
    bool quick = false, letGo = false, attackPrev = false, armedPrev = false;   // (Attack held while the bow comes out of its place: the draw starts once it is in his hand)
    bool loosed = false;              // this frame: an arrow leaves
    bool started = false;             // this frame: a draw began (its stamina)
    float power = 0;                  // the loosed arrow's (0.6: a quick shot .. 1: held at full draw)
    float wIdle = 0, wAct = 0, wTwist = 0, tIdle = 0; std::vector<double> last;
    bool aiming() const { return stage == Draw || stage == Aim; }
    bool busy() const { return stage == Draw || stage == Aim || stage == Release || stage == Nock || stage == LetDown; }
};
bool bowHasClips(const MeshModel& m, const BowClips& c);   // the draw, aim and release clips are there
void bowCancel(BowState& s);                                // a roll, a hit: put the draw down
void bowUpdate(const MeshModel& m, const BowClips& c, BowState& s, const BowInput& in, std::vector<double>& pose);
int bowTorso(const MeshModel& m);                           // the part his upper body turns at (-1: none)

// an arrow in flight (or stuck where it struck)
struct Arrow {
    V3 pos{ 0, 0, 0 }, vel{ 0, 0, 0 };
    float age = 0, dmg = 0, stun = 0; bool stuck = false;
    bool full = false; std::string spell;   // loosed at full draw; the spell whose element it carries (Charged Arrow)
    std::string ammo;                 // the item it was (picked up again from where it stuck)
};
// one step: it falls (gravity, blocks/s²) and flies; solid(from, to, hit) finds the first solid point between two points.
// true: it struck something this step (stuck there, pointing the way it flew)
bool arrowStep(Arrow& a, float dt, float gravity, const std::function<bool(V3, V3, V3&)>& solid);
// how fast an arrow leaves (blocks a second) by the draw's power
inline float arrowSpeed(float power) { return 26 + 30 * power; }

}
