#pragma once
// mech.h : a mech (E1). What he is made of (MechDef: his model, sockets, damage zones, limits), the guns that fit his sockets (MechGun), and
// the mech himself in play (Mech): he only gets orders - walk, turn, aim, fire - whoever gives them. No Windows code here.
//
// Lorey's clips walk, turn and shake him; the engine moves only his torso (left, right), his guns (up, down) and his feet onto the ground.
// The model's own space: pixels, front is -z, his left is +x (Blockbench files are mirrored once when they come in).
#include "meshmodel.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace mc {

// ---------------------------------------------------------------- what the clips say about themselves (mech01_clips_v1.json)
struct MechClipInfo {
    float seconds = 1, speed = 0, turn = 0, from = 0; bool loop = false;   // speed: pixels a second (back: negative); turn: degrees a second, + to his left; from: the second of its loop it begins at
    std::vector<float> dist;                                               // how far he has come, for every frame
    std::vector<std::pair<float, std::string>> events;                     // seconds, "step_l" ...
    float way(float t, float fps) const;                                   // how far at t seconds
};
struct MechClips { float fps = 24; std::map<std::string, MechClipInfo> by; bool parse(const std::string& text); const MechClipInfo* find(const std::string& n) const { auto i = by.find(n); return i == by.end() ? nullptr : &i->second; } };

// ---------------------------------------------------------------- the parts
struct MechGun {
    std::string name = "Gun", modelR, modelL;            // (a right one and a left one)
    V3 pivot{ 0, 0, 0 }, muzzle{ 0, 0, 0 };              // pixels: the point that sits on the socket; the muzzle moved from where its bone has it
    float rpm = 600, spinUp = 1, spinDown = 2, barrelTurn = 1200;   // shots a minute; seconds until it fires, until it stands; how fast the barrels turn (degrees a second)
    float damage = 5, range = 400, spread = 0.35f, kick = 0.6f;     // kick: pixels it jumps back
    bool heavy = false, tracer = true;                   // heavy: the body takes the big recoil
    std::string mask, group = "Ballistic", brief;               // mask: which of its pixels wear the paint of the mech that carries it (hangar.h); group: where the menu lists it; brief: its name where there is little room
    // what it takes and gives (the workshop's numbers): size "small", "medium" or "heavy"; shots: in the gun itself; ammo: the kind its boxes hold; heat: of one shot
    std::string size = "medium", ammo; int shots = 0; float tons = 0, heat = 0;   // (shots 0 and no ammo: it never runs dry)
    std::vector<float> cooldown;                         // a cannon: seconds from its last shell to the next shot, one for each tier (empty: it fires by rpm, its barrels turn)
    bool twoShots() const { return cannon() && barrels > 1; }   // (a cannon with two barrels: burst or full)
    int barrels = 1; float gap = 0.4f;                   // up to four; a gun that fires by rpm takes them in turn. A cannon's two: one after the other, so many seconds between ("burst"), or both at once ("full", set at the mount)
    float speed = 0, splash = 0, blocks = 0;             // speed: blocks a second (0: there at once); splash: how far around it hurts (blocks); blocks: what it does to a block it hits (0: its damage)
    float loud = 1;                                      // how loud its shots are heard
    float beam = 0; uint32_t beamColor = 0xff3a20;       // a laser: there at once, each pulse is seen for so many seconds (0: no laser)
    bool cannon() const { return !cooldown.empty(); } bool laser() const { return beam > 0; }
    float wait(int tier = 0) const { return cooldown.empty() ? 0 : cooldown[std::min((size_t)std::max(0, tier), cooldown.size() - 1)]; }
    std::string sndUp, sndFire, sndDown; std::vector<std::string> sndBurst, sndShot;                 // (sndFire: a loop while it fires; heavy guns: one shot; sndBurst: one of these where its shell bursts; sndShot: one of these for every single shot)
};
struct MechSocket {
    std::string name = "Left", bone = "l_socket", aim = "l_aim", gun; bool left = true;
    V3 off{ 0, 0, 0 };                                   // moved from its bone (pixels)
    float up = 30, down = 25, side = 10;                 // how far the gun may turn (degrees)
    std::string kind = "arm", size = "medium"; bool full = false;   // kind: "arm", "shoulder" or "chest"; full: two barrels fire both at once
};
struct MechItem { std::string name, label, ammo; int shots = 0; float tons = 1, cooling = 0; };   // what goes into a slot: a box of ammunition (ammo, shots) or a heat sink (cooling: a second)
struct MechSlot { std::string zone = "Torso", bone = "torso", item; V3 at{ 0, 0, 0 }; };          // where it sits in him (pixels)
// the one place that says whether a gun goes onto a mount: a smaller one goes onto a bigger mount, a bigger one never onto a smaller
inline std::string mechSizeName(const std::string& s) { return s == "small" ? "light" : s; }   // (small and light are the same)
inline int mechSize(const std::string& s) { return s == "small" || s == "light" ? 0 : s == "heavy" ? 2 : 1; }
inline int mechNext(size_t n, int last, uint32_t& seed) { if (n < 2) return (int)n - 1; seed = seed * 1664525u + 1013904223u; const int k = (int)((seed >> 12) % (n - (last >= 0 ? 1 : 0))); return last >= 0 && k >= last ? k + 1 : k; }   // one of n by chance, never the last one again (-1: there is none)
inline bool mechFits(const MechGun& g, const MechSocket& s) { return s.kind == "arm" && mechSize(g.size) <= mechSize(s.size); }
struct MechZone { std::string name = "Torso"; float hp = 100; std::vector<std::string> bones; };
struct MechLeg { std::string thigh, shin, foot; };
struct MechDef {
    std::string name = "Mech", model, clips; float scale = 4;   // scale 4: a 36 pixel mech is 9 blocks tall, and his pixels are as big as the blocks'
    std::string cockpitModel, pilotModel, cabinClips, cabinMask;   // (cabinClips: the cockpit's .json; cabinMask: which of its pixels wear his paint) the cabin round the pilot's eyes, and the pilot (first person)
    std::string kind, mask; uint32_t paint[2] = { 0, 0 }, wear[2] = { 0, 0 };   // kind: "Assault"; mask: which of his pixels are paint; paint: as he was built; wear: what he wears now (both 0: as built)
    bool painted() const { return !mask.empty() && (wear[0] || wear[1]) && (wear[0] != paint[0] || wear[1] != paint[1]); }
    std::string torso = "torso_aim", hips = "root", cockpit = "cockpit"; MechLeg leg[2] = { { "l_thigh", "l_shin", "l_foot" }, { "r_thigh", "r_shin", "r_foot" } };
    float torsoMax = 110, torsoSpeed = 120, gunSpeed = 90, walkTurn = 45, starts = 1.25f;   // degrees; degrees a second; starts: how much faster his starts and stops play
    bool feetIK = true; float runBlend = 0.35f, shake = 1;   // runBlend: seconds from walking to running; shake: how much of the shaking reaches camera and cabin
    float tonsMax = 0, heatMax = 30, cooling = 1;         // (tonsMax 0: no limit) heatMax: where he overheats; cooling: a second, without heat sinks
    std::vector<MechSlot> slots; std::map<std::string, float> gunSize;   // gunSize: how big a gun looks on him, by its name (1: as it was modelled)
    float sizeOf(const std::string& gun) const { auto i = gunSize.find(gun); return i == gunSize.end() ? 1.f : i->second; }
    std::vector<MechSocket> sockets; std::vector<MechZone> zones; std::vector<std::string> steps;   // steps: the sounds of his feet
    void guess(const MeshModel& m);                      // sockets, zones and limbs by the bones' names
    int zoneOf(const std::string& bone) const;           // -1: none
    int coreZone() const { const int z = zoneOf(torso); return z < 0 ? 0 : z; } int armZone(size_t socket) const { return socket < sockets.size() ? zoneOf(sockets[socket].bone) : -1; } int legZone(int i) const { return zoneOf(leg[i & 1].shin); }
};
struct MechBook {
    std::vector<MechDef> mechs; std::vector<MechGun> guns; std::vector<MechItem> items; std::string use;   // use: the one that is played
    const MechDef* find(const std::string& n) const; const MechGun* gun(const std::string& n) const; const MechItem* item(const std::string& n) const { for (const MechItem& i : items) if (i.name == n) return &i; return nullptr; } const MechDef* played() const { const MechDef* d = find(use); return d ? d : mechs.empty() ? nullptr : &mechs[0]; }
    std::string text() const; void read(const std::string& t);
};

// ---------------------------------------------------------------- in play
struct MechOrders { float go = 0, turn = 0; bool run = false, hasAim = false; V3 aim{ 0, 0, 0 }; bool fire[2] = { false, false }; };   // go: 1 forward, -1 back; turn: 1 to his right; aim: the point in the world he should hit
struct MechShot { int socket = 0; V3 from, dir; const MechGun* gun = nullptr; int barrel = 0; bool both = false; };   // barrel: 0 its first muzzle, 1 "muzzle_2", 2 "muzzle_3" ...; both: one of two at once
using MechGround = std::function<bool(double x, double z, double fromY, double& y, V3& n)>;   // the ground under a point, looked for downwards from fromY
struct MechRig {                                         // the model's bones by number, worked out once
    const MeshModel* m = nullptr; int torso = -1, hips = -1, cockpit = -1, thigh[2] = { -1, -1 }, shin[2] = { -1, -1 }, foot[2] = { -1, -1 }; std::vector<int> socket, aim; std::vector<V3> sole[2]; std::vector<int> soleOf[2]; double leg[2] = { 0, 0 }, tall = 35;   // tall: pixels
    void make(const MechDef& d, const MeshModel& model); bool legs() const { return thigh[0] >= 0 && shin[0] >= 0 && foot[0] >= 0 && thigh[1] >= 0 && shin[1] >= 0 && foot[1] >= 0; }
};
// clips that say nothing about themselves (no .json beside the model): how fast he goes, turns and when his feet land, measured from the clip -
// the foot on the ground slides back as fast as he should go forward. Returns how many were measured
int measureClips(const MeshModel& m, const MechRig& rig, MechClips& c);
struct Mech {
    enum Move { Idle, Start, Loop, Stop, Turn, Fall, Land, Boot, Off, Stagger };
    V3 feet{ 0, 0, 0 }, vel{ 0, 0, 0 }; double heading = 0; bool onGround = true;   // heading: radians, 0 looks toward +Z
    Move move = Idle; std::string clip = "mech_idle"; float t = 0, run = 0; bool back = false; float press = 0;   // run: 0 walking .. 1 running
    float torso = 0, pitch[2] = { 0, 0 }, side[2] = { 0, 0 }, spin[2] = { 0, 0 }, barrel[2] = { 0, 0 }, cool[2] = { 0, 0 }, kick[2] = { 0, 0 };   // degrees, + to his right / up
    struct Add { std::string clip; float t = 0; }; std::vector<Add> adds;
    struct Foot { bool down = false; V3 at{ 0, 0, 0 }, rest{ 0, 0, 0 }, n{ 0, 1, 0 }; double off = 0; } foot[2]; double hip = 0;   // at: where it stands; rest: what is left of holding it there; off: the ground there against his own height
    float still = 0, airT = 0, fallV = 0, slow = 1; bool aimOk = false;
    std::vector<double> pose; std::vector<MeshReach> reach;   // the picture to draw
    std::vector<std::string> events; std::vector<MechShot> shots;   // of this step
    int rounds[2] = { 0, 0 }, turnOf[2] = { 0, 0 }; float barT[2][4] = { { 99, 99, 99, 99 }, { 99, 99, 99, 99 } };   // guns whose barrels take turns: the next one; seconds since each has fired
    // his ammunition and heat. counted: false - it never runs out (the editor's picture)
    bool counted = false, dry[2] = { false, false }; int inGun[2] = { 0, 0 }; std::map<std::string, int> boxes, boxesFull; float heat = 0, sinks = 0;
    void load(const MechDef& d, const MechBook& book);   // everything full
    int left(const MechDef& d, const MechBook& book, int socket) const; int full(const MechDef& d, const MechBook& book, int socket) const;   // shots he can still fire from there, and had at first (-1: endless)
    // what has been done to him: how much each damage zone has left (empty: nothing hurts him). wreck: his core is gone
    std::vector<float> hp; bool wreck = false, hotSaid = false; static constexpr float kCoolOff = 2.5f, kStartAt = 0.5f;   // switched off he cools this much faster, and can be started again below this much of his heat
    float whole(const MechDef& d, int zone) const { return zone < 0 || zone >= (int)hp.size() ? 1.f : std::clamp(hp[zone] / std::max(1.f, d.zones[zone].hp), 0.f, 1.f); }
    bool gone(int zone) const { return zone >= 0 && zone < (int)hp.size() && hp[zone] <= 0; }
    struct Hurt { int zone = -1, was = 0, now = 0; bool dead = false; };   // 0 whole, 1 damaged (below 0.7), 2 critical (below 0.3), 3 gone
    bool armOff(const MechDef& d, int socket) const { return socket >= 0 && socket < (int)d.sockets.size() && d.sockets[socket].kind == "arm" && gone(d.armZone(socket)); }   // shot off: it isn't there any more
    Hurt hurt(const MechDef& d, int zone, float damage);   // what a part that is gone doesn't take any more goes on into his core, half of it
    bool falls = false; float joltSum = 0, joltT = 0, heavySum = 0, heavyT = 0;   // falls: he has just been destroyed
    // what a hit does to the way he stands: a jolt from its side; a lot of it at once and he staggers. from: where the shot came from. Returns 0 nothing, 1 jolt, 2 stagger
    int feel(const MechDef& d, const MechClips& c, V3 from, float damage, bool ram = false);
    void shutDown();                                     // everything off (too hot, or destroyed): he stands there until somebody starts him (powerOn)
    bool canStart(const MechDef& d) const { return move == Off && !wreck && heat <= d.heatMax * kStartAt; }
    std::string gunClip[2]; float gunT[2] = { 0, 0 }, pending[2] = { -1, -1 };   // a cannon's own clip; pending: seconds until the second shell of a burst
    std::vector<double> fromPose, fromClean, clean; float blendT = 0, blendN = 0; V3 airV{ 0, 0, 0 }; bool firing[2] = { false, false };   // (one clip out of another)

    double px(const MechDef& d) const { return d.scale / 16.0; }   // blocks a pixel
    V3 fwd() const { return { std::sin(heading), 0, std::cos(heading) }; }
    V3 toWorld(const MechDef& d, V3 p) const { const double u = px(d); const V3 f = fwd(), r{ f.z, 0, -f.x }; return feet + f * (-p.z * u) + r * (-p.x * u) + V3{ 0, p.y * u, 0 }; }
    V3 toModel(const MechDef& d, V3 w) const { const double u = 1 / px(d); const V3 f = fwd(), r{ f.z, 0, -f.x }, q = w - feet; return { -dot(q, r) * u, q.y * u, -dot(q, f) * u }; }
    void powerOn(float wait) { move = Boot; clip = "mech_power_on"; t = -wait; blendN = 0; }   // he stands there switched off; after `wait` seconds he starts up (place him first)
    void place(V3 at, double head) { *this = Mech{}; feet = at; heading = head; }
    // one step: his clips, where he goes (move: moves a box his size, false: something is in the way), his torso, guns and feet
    void step(const MechDef& d, const MechRig& rig, const MechClips& c, const MechBook& book, const MechOrders& o, double dt, const std::function<V3(V3 feet, V3& vel, bool& onGround)>& walk, const MechGround& ground);
    V3 point(const MechDef& d, const MechRig& rig, int part, V3 rest) const;   // a point of his model (pixels, at rest) where he has it now, in the world
    bool muzzle(const MechDef& d, const MechRig& rig, int socket, const MechGun& g, const MeshModel& gun, V3& at, V3& dir, int barrel = 0) const;
    V3 eyeAt(const MechDef& d, const MechRig& rig, double feetY) const;   // the pilot's eyes, calm: his cockpit as the torso carries it round, without the clips' leaning and shaking
    V3 gunRest(const MechDef& d, const MechRig& rig, int socket, const MechGun& g, V3 p) const;   // a point of the gun's model -> his model at rest
};
// how the pilot sees his guns: their mounts are bolted to his cabin and take none of the clips' leaning, rocking and recoil; on the mount the gun turns to the point he aims at
struct MechCalm { void step(const Mech& a, const MechDef& d, const MechRig& rig, double feetY, Mech& seen, const V3* aim = nullptr, double dt = 0); };   // (no aim: his arms hang)
// a cannon's clip on the gun's own bones, its barrels turned
std::vector<double> mechGunPose(const Mech& a, int socket, const MeshModel& gun, bool left);
// the object to draw him (or his gun) as
WorldObject mechObject(const Mech& a, const MechDef& d, const MeshModel& m);
bool mechGunObject(const Mech& a, const MechDef& d, const MechRig& rig, int socket, const MechGun& g, const MeshModel& gun, WorldObject& out, const std::function<V3(V3)>& also = nullptr);   // also: done to every point at the end
// a small mech of plain boxes with walking clips of its own (tests, the quick look)
void demoMech(MeshModel& body, MeshModel& gun, MechDef& d, MechGun& g, MechClips& c);
void demoCabin(MeshModel& cabin);                       // and a cockpit of boxes

} // namespace mc
