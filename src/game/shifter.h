// shifter.h : the Shifter (Lorey's concept, 2026-12-23): a creature of the dark zones that watches the hero, never moves while it is seen,
// comes nearer and turns into him - every look feeds it. One in each dark zone that is ticked for it. Early on it is gone when he comes
// near; close and unfinished it only fights when attacked, wildly; finished it attacks by itself, with his own moves, always in the same
// order. Its body is the hero's own model, mixed with a thin shape. Plain C++, tested on Linux.
#pragma once
#include "armor.h"
#include "enemy.h"
#include "environment.h"
#include <functional>

namespace mc {

constexpr uint32_t kShifterId = 0xFFFFFF01u;             // its object in play (never saved); the ones that come with it: the next numbers
constexpr int kShifters = 2;                             // never more than this together
inline bool isShifter(uint32_t id) { return id >= kShifterId && id < kShifterId + (uint32_t)kShifters; }
inline const char* kShifter = "@shifter";                // its model and its kind of enemy, made while playing

struct ShifterSettings {   // (the Enemies window; with the enemies in enemies.txt)
    enum Snd { Looked, Gone, Swing, Hurt, Falls, Appears, SOUNDS };
    int looksFrom = 4, looksTo = 8;                      // how many looks from one phase to the next
    float farOff = 20;                                    // how far off it starts, near the zone's side (blocks; deep inside, where the fog hides more, about half)
    float wildHealth = 110, trueHealth = 170, wildDamage = 7, trueDamage = 26; int wildLumen = 60, trueLumen = 150;
    std::string shape;                                   // the developer's thin shape: a model with the hero's own boxes and joints, only moved ("": worked out)
    float tall = 1.7f;                                   // how much taller than him it is at first (the worked-out shape)
    int most = kShifters;                                // beaten, it comes back with one more of it, up to this many together
    float pause = 3; bool again = true;                  // ... after this many minutes; each time they are beaten (off: once that many fell together, the zone is free of it)
    float wits = 1;                                      // finished: how well it reads him (twin.h). 0: it only knows its three attacks
    SoundSet sounds[SOUNDS];
};
const char* shifterSoundName(int s);
void shifterSettingsSave(std::ostream& f, const ShifterSettings& s); bool shifterSettingsLine(const std::string& line, ShifterSettings& s);   // (a line of enemies.txt)

struct ShifterMemory { int phase = 1, looks = 0, need = 0; bool beaten = false; int wave = 1; double rest = 0; };   // one zone's, kept in the save. wave: this many come together; rest: not before this many seconds; need: this many looks to the next phase (0: not rolled yet)
double shifterForm(const ShifterMemory& m);              // 0 the thin shape .. 1 his height .. 2 his hair and sword .. 3 him
struct ShifterBlend { double shape, body, face; bool hair, sword; }; ShifterBlend shifterBlend(double form);   // (Lorey's numbers)
double shifterDistance(const ShifterSettings& s, double form, double deep);   // how far from him it stands (blocks)

struct ShifterSenses {
    bool inZone = false, heroOk = true;                  // he is in its zone; alive and free to act
    bool onScreen = false, middle = false;               // any of it can be seen now; it is near the middle of the picture
    double dist = 99, closing = 0;                       // to him; how fast he comes nearer (blocks a second)
};
enum class ShifterDo { None, Appear, Leave, Vanish, Fight };   // find it a place `want` away; gone while nobody looks; gone in smoke; it fights now
struct ShifterRun {
    enum St { Away, Watch, Fighting } st = Away; double t = 0, wait = 10, gaze = 0, hidden = 0, rush = 0, since = 0, want = 20; bool looked = false, firstLook = false; uint32_t rng = 1;   // firstLook: this step
    float rnd() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; }
};
ShifterDo shifterStep(ShifterRun& r, ShifterMemory& m, const ShifterSettings& s, const ShifterSenses& in, double deep, double dt);
ShifterDo shifterStruck(ShifterRun& r, const ShifterMemory& m);   // he hit it while it only watched
void shifterPlaced(ShifterRun& r, bool ok);              // (after Appear) it stands there now, or there was no place
bool shifterNext(ShifterMemory& m, const ShifterSettings& s);   // the last one of them fell: true: after the pause they come again, half way to him already; false: beaten for good
void shifterFightOver(ShifterRun& r);                    // it lost him, or it is dead
void shifterHeroDied(ShifterRun& r, ShifterMemory& m);   // finished: it has to find itself in him once more

// a place for it: on ground in the zone, about `dist` from him, where it can't be seen this moment but will be soon; best beside a tree or a wall
bool shifterPlace(const World& w, const EnvZone& z, V3 hero, V3 eye, V3 look, double dist, ShifterRun& r, const std::function<bool(V3)>& seenNow, const std::function<bool(V3, V3)>& clear, V3& out, int tries = 48, double tall = 1.9);

// a hiding place: right behind a trunk, a pillar or a wall, all of it out of his sight, from where its head shows when it leans out to one side
struct ShifterSpot { V3 at{ 0, 0, 0 }, side{ 0, 0, 0 }; double shift = 0, lean = 0, score = -1; bool cover = false; };   // out it goes `shift` blocks to the side and leans `lean` degrees
constexpr double kShiftWide = 0.27;                      // half its width
// one try in the direction `angle` (radians round him), about `dist` away. bold: it may show half of itself (it wants to be noticed)
bool shifterCover(const World& w, const EnvZone& z, V3 hero, V3 eye, V3 look, double angle, double dist, double tall, bool bold, float rnd, const std::function<bool(V3, V3)>& clear, ShifterSpot& out);
V3 shifterPoint(const ShifterSpot& s, double out, double high, double across);   // a point of its body: this high up it, across: to its side (out: 0 hidden .. 1 leaning out)
// ---- its body
MeshModel shifterBody(const MeshModel& hero);            // the hero with only the clips it needs, its own names on them (shw_ wild, sht_ finished)
MeshModel shifterThin(const MeshModel& body, double tall = 1.7);            // a thin tall shape of the same boxes (until the developer's own)
bool shifterFits(const MeshModel& hero, const MeshModel& shape);   // the same boxes and joints
void shifterMix(MeshModel& out, const MeshModel& body, const MeshModel& shape, double t);   // every corner and joint between the two (0 the shape, 1 him)
std::vector<uint8_t> headTexels(const MeshModel& m);     // which dots of its picture are on the head
void shifterPaint(ArmorPicture& p, const std::vector<uint8_t>& head, double body, double face);   // black, filling in dot by dot with his colours
EnemyDef shifterDef(const ShifterSettings& s, const MeshModel& body, bool finished, const std::string& sword);

}
