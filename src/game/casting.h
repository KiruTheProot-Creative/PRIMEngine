// casting.h : spell casting (Lorey's v27 cast_* clips, ZS-Engine-animation-notes.md "Spell casting") - a layer over the hero's pose, like
// the bow's. A bolt: cast_bolt_windup -> _release (the spell leaves the palm on its frame 2) -> _recover. A summon: cast_summon_* (the spell
// appears on release frame 4). A hold (telekinesis): cast_tk_start -> cast_tk_hold (blended with _hold_up / _hold_down by the aim's pitch)
// -> cast_tk_end; it takes hold when the start ends. cast_ready shows the readied spell in the cupped hand for a while after it is readied.
// From the right hand; the _l copies cast from the left (a wand). With a weapon in the other hand, only the torso, the head and the casting
// arm take the cast; else his whole upper body (all of him standing still).
#pragma once
#include "meshmodel.h"
#include <string>
#include <vector>

namespace mc {

enum class CastAnim { None, Bolt, Summon, Hold, Count };
const char* castAnimName(CastAnim a);   // "none", "bolt", "summon", "hold" (spells.txt)
const char* castAnimLabel(CastAnim a);

struct CastClips {
    std::string ready = "cast_ready";
    std::string boltWindup = "cast_bolt_windup", boltRelease = "cast_bolt_release", boltRecover = "cast_bolt_recover";
    std::string sumWindup = "cast_summon_windup", sumRelease = "cast_summon_release", sumRecover = "cast_summon_recover";
    std::string tkStart = "cast_tk_start", tkHold = "cast_tk_hold", tkUp = "cast_tk_hold_up", tkDown = "cast_tk_hold_down", tkEnd = "cast_tk_end";
    std::string left = "_l";          // the left hand's copies: the name + this (cast_bolt_windup_l ...; cast_tk_hold_up_l)
    float boltAt = 2 / 24.f, summonAt = 4 / 24.f;   // into the release: the spell goes
    float holdFor = 1.0f;             // a hold lasts this long
    float upDeg = 35, downDeg = 30;   // what the hold's up / down copies aim at
    float readyFor = 2.5f;            // cast_ready shows this long after readying
};
struct CastInput {
    float dt = 0, moving = 0, pitchDeg = 0;
    bool weaponOther = false;         // a weapon in the other hand: only the torso, the head and the casting arm take the cast
};
struct CastState {
    enum Stage { Idle, Windup, Release, Recover, TkStart, TkHold, TkEnd } stage = Idle;
    CastAnim anim = CastAnim::None; bool left = false;
    float t = 0, readyT = 0, wAct = 0, wReady = 0, tReady = 0;
    bool fire = false;                // this frame: the spell takes effect
    std::vector<double> last;
    bool busy() const { return stage != Idle; }
};
std::string castClip(const MeshModel& m, const std::string& name, bool left);   // the left copy if wanted and there, else the name ("" if neither)
bool castStart(const MeshModel& m, const CastClips& c, CastState& s, CastAnim a, bool left);   // false: no clips for it (the game casts at once)
void castReady(CastState& s, const CastClips& c);   // just readied: show it in his hand
void castCancel(CastState& s);
void castUpdate(const MeshModel& m, const CastClips& c, CastState& s, const CastInput& in, std::vector<double>& pose);

}
