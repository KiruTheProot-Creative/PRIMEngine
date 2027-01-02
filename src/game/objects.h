#pragma once
// Objects (G2): things placed in the world that are not blocks - props now, doors, platforms, pickups later.
// A block model is a small box of blocks built in the editor ("Make into object"); an object places a model
// anywhere, turned and sized freely. Collision comes from the model's own blocks.
#include "game.h"
#include "platform.h"
#include "particles.h"
#include "sound.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mc {

// a model's box: size in blocks and the point that sits at the object's position
struct ModelFrame { double sx = 0, sy = 0, sz = 0; V3 pivot{ 0, 0, 0 }; };

struct BlockModel {
    std::string name;
    int sx = 0, sy = 0, sz = 0;
    std::vector<BlockId> cells;                       // x fastest, then z, then y
    V3 pivot{ 0, 0, 0 };                              // the point that sits at the object's position (bottom middle)
    BlockId at(int x, int y, int z) const { return x < 0 || y < 0 || z < 0 || x >= sx || y >= sy || z >= sz ? AIR : cells[((size_t)y * sz + z) * sx + x]; }
    void resize(int x, int y, int z) { sx = x; sy = y; sz = z; cells.assign((size_t)x * y * z, AIR); pivot = { x * 0.5, 0, z * 0.5 }; }
    void put(int x, int y, int z, BlockId v) { cells[((size_t)y * sz + z) * sx + x] = v; }
    int blockCount() const { int n = 0; for (BlockId v : cells) n += v != AIR; return n; }
    operator ModelFrame() const { return { (double)sx, (double)sy, (double)sz, pivot }; }
    bool save(const std::string& path) const;
    bool load(const std::string& path);
};

// copy the blocks between lo and hi (inclusive). trim: shrink the box to the blocks that are there.
BlockModel modelFromWorld(const World& w, I3 lo, I3 hi, const std::string& name, bool trim = true, I3* corner = nullptr);   // corner: where the copy starts
// the collision boxes of a model, in model space (blocks), merged into as few boxes as possible
std::vector<Box3> modelBoxes(const BlockModel& m, const BlockRegistry& reg);

enum class Collide { Exact, OneBox, None };
const char* collideName(Collide c);

// (the numbers are saved in the worlds' objects.txt: 9 .. 12 and 14 were the Metroid kinds - map cameras, Map Stations, enemies, Save Stations, grapple points - and load as props)
enum class ObjKind { Prop = 0, Door = 1, Platform = 2, Pickup = 3, Checkpoint = 4, Teleporter = 5, Trigger = 6, Light = 7, Particles = 8, Ambient = 13, Dummy = 15, Bed = 16, Spot = 17, Chest = 18, Lever = 19, LoadZone = 20, Contraption = 21, Enemy = 22, Beacon = 23, Button = 24, Plate = 25, Sign = 26, Mech = 27, COUNT = 28 };
inline bool isZoneKind(ObjKind k) { return k == ObjKind::Trigger || k == ObjKind::LoadZone; }   // a box, not a model: its own size, nothing to bump into
inline bool objKindUsed(int k) { return (k >= 0 && k <= 8) || k == 13 || (k >= 15 && k <= 27); }
// a bed: where its sleeper lies (an offset from the bed, turned with it, and which way the body points); a spot: an NPC's "stand here and
// do this" (act: an NpcActivity as a number, npcs.h), facing faceYaw (degrees)
struct BedSettings { V3 lie{ 0, 0.55, 0 }; float lieYaw = 0; };
struct SpotSettings { int act = 2; float faceYaw = 0; };
// a beacon (Use: he lights it, for good): its flame (its particles), its light and the dark zones tied to it (EnvZone::beacon) follow
// a chest (Use: he opens it, what is inside is his, it stays open) and a lever (Use: he pulls it, again: back) - see interact.h
struct ChestItem { int what = 0; std::string name; int amount = 1; };   // what: 0 an item (name: its id), 1 a key, 2 gold, 3 something counted
struct UseLink { std::string name; int place = 0; };   // one more thing it works, and where to (0: the next place, or the other way; -1: the place before; 1 ...: that place)
struct UseSettings {
    float faceYaw = 0;                                // where its front is, added to its turn (degrees): he stands there
    std::vector<ChestItem> items;                     // a chest: what is inside
    std::string key;                                  // needs this key ("": none)
    std::string opens;                                // a lever: what it works, by name - a door opens (and shuts again), a platform goes, a light goes on
    bool stays = false;                               // a lever, a button: once and for all
    int opensPlace = 0; std::vector<UseLink> also;    // where to (as UseLink's), and what else it works
    bool hold = true;                                 // a floor plate: only while something stands on it (else: each step onto it is a press)
    SoundUse sound;                                   // its own sound (none: the game's)
    std::string says;                                 // a sign: what is written on it (its first line the biggest, when there are more)
};
// an ambient light (like Skyrim's lighting templates): it fills the room it stands in (through the air, up to the walls and doors) with its
// own base light - a colour from each direction - its own fog, and its own colour look while you are in it
struct AmbientSettings {
    uint32_t up = 0x6F7F99, down = 0x2E2A26, north = 0x4A5466, south = 0x4A5466, east = 0x4A5466, west = 0x4A5466;   // the light from above, below, and each side
    float strength = 1;               // how bright
    float mix = 1;                    // how much it takes the place of the sky's light (0: only adds)
    uint32_t fog = 0x5A6E8A; float fogAmount = 0;   // its fog's colour and thickness (0: none)
    float reach = 48;                 // how far it fills (blocks)
    int blend = 3;                    // how many blocks it spills through doors and openings (soft change from one room to the next)
    bool throughGlass = false;        // shines through glass walls (and grates, leaves) into the room behind - normally they stop it
    std::string look;                 // its colour look while you are in it ("": the world's / the zone's)
    std::string preset;               // follows one of your presets (its colours, fog, look come from there; "": its own)
};
struct AmbientPreset { std::string name; AmbientSettings s; };   // your own ambient presets (the project's ambient_presets.txt)
bool saveAmbientPresets(const std::string& path, const std::vector<AmbientPreset>& v);
bool loadAmbientPresets(const std::string& path, std::vector<AmbientPreset>& v);
const char* ambientPresetName(int i);   // presets to start from (nullptr past the last)
AmbientSettings ambientPreset(int i);
const char* kindName(ObjKind k);

// a door: its model is stretched to fill Width x Height blocks; a forcefield sits in its opening
struct DoorSettings {
    double w = 2, h = 3;                              // blocks
    uint32_t color = 0x3AA0FF;                        // the forcefield's colour (later: which weapon opens it)
    float stayOpen = 3;                               // seconds before it closes again (it waits while you stand in it)
    bool field = true;                                // false: a plain door that opens when you walk up to it
    std::string key;                                  // needs this key (a pickup) to open; empty: no key needed
    int fieldSide = 0;                                // 0 both sides, 1 front (the model's -Z side), 2 back
    float fieldGap = 0.06f;                           // how far in front of the door the field floats (blocks)
    bool fieldOnParts = false;                        // the field shimmers on the door's moving parts instead of a flat sheet
    std::string fieldParts;                           // which moving parts (names, comma separated); empty: all of them
    SoundUse openSound, closeSound;                   // its own sounds (none: the game's door sounds, Player > Sounds)
    int hand = 0;                                     // by hand: 0 from both sides, 1 only from its front (then for good from both), 2 only from its back, 3 not at all (a lever, an event)
    bool heavy = false;                               // he pushes it open with both hands (door_push)
    bool walk = true;                                 // opened by hand, he runs through by himself
    bool keep = false;                                // once open it stays open (remembered in the save)
};

enum class PickupType { Health, Key, Collectible, Item };   // Item: an item of the game's items (name: its id, amount: how many)
struct PickupSettings {
    PickupType type = PickupType::Health;
    float amount = 25;                                // health it gives
    std::string name = "Gem";                         // keys and collectibles: what it is ("Red key", "Gem" ...)
    float respawn = 0;                                // seconds until it comes back (0: never)
    bool byHand = false;                              // he bends down and takes it (Use); off: walking into it is enough
};
struct TeleportSettings {
    std::string world;                                // empty: this world; else a world folder of this game
    std::string target;                               // the name of an object there (empty: that world's spawn point)
};
enum class TriggerAction { Message, Kill, Heal, Checkpoint, RoomEdge };   // RoomEdge: does nothing in the game - a wall only for the Room Manager (closes an open room's sea side, a canyon's mouth)
struct TriggerSettings {
    TriggerAction action = TriggerAction::Message;
    std::string text = "Hello!";
    float amount = 100;                               // heal: how much
    bool once = true;                                 // only the first time you walk in
};

// breakable objects: crates, rocks ... - hit (with what they need) they shatter, and what is in them comes out
enum class BreakLook { Dust, Splinters, Sparks, Shards, Goo, COUNT };        // rock, wood, metal, ice / crystal / glass, something alive
enum class BreakBack { Never, LeaveRoom, After, COUNT };                     // never (remembered in the save), when you have left its room, after some seconds
struct BreakDrop { std::string what = "Energy"; int amount = 10; float chance = 0.3f; };   // Energy (health), or a counter (the missiles' name ...)
struct BreakSettings {
    bool on = false;
    std::string by;                                   // what breaks it (as marked blocks): "" any shot or bomb, "Bomb", "Power Bomb", "Missile", "Charged shot", a beam's or missile kind's name
    float health = 0;                                 // 0: the first hit that can break it does; else hits wear it down (their damage)
    int pieces = 1;                                   // 0 none (only its burst), 1 a few big chunks, 2 little cubes
    BreakLook look = BreakLook::Dust; uint32_t color = 0;   // the burst (0: its look's own colours)
    float shake = 0;                                  // the screen shakes this much when it breaks (0: not)
    SoundUse hitSound, breakSound;                    // (none: the game's)
    std::vector<BreakDrop> drops;                     // what may fall out (each by its chance; nothing you couldn't use yet)
    std::string hides;                                // an object (its name) hidden until this breaks: an expansion in a rock, an enemy in a crate ...
    BreakBack back = BreakBack::Never; float backAfter = 30;
};
const char* breakLookName(BreakLook l);
const char* breakBackName(BreakBack b);
BreakSettings breakPreset(const std::string& name);   // "Crate", "Rock" (else: off)
// what a hit does to it: the damage it takes (0: not this weapon - it glances off). bomb: a bomb or Power Bomb (weapon says which)
float breakDamage(const BreakSettings& b, const std::string& weapon, bool missile, bool charged, float base);

// physics: a dynamic object has weight - it falls, tips over, rolls, bounces, stacks, floats or sinks; shots, bombs and Samus push it
struct PhysSettings {
    int mode = 0;                                     // 0 static (stays where it is put), 1 dynamic
    float mass = 1;                                   // its weight (1: a crate Samus pushes easily; 10: heavy)
    float bounce = 0.15f, friction = 0.6f;
    int water = 0;                                    // in water and lava: 0 sinks, 1 floats
    SoundUse hitSound;                                // when it hits something (louder the harder)
    float breakSpeed = 0;                             // breakable: a hit this hard (blocks a second) breaks it (0: never)
};

// a contraption: blocks that turn around a pivot together (contraption.h)
struct TurnSettings {
    int how = 0;                                      // 0 round and round, 1 opens and shuts (a drawbridge), 2 sways back and forth, 3 turns to places (stairs), 4 slides
    std::vector<float> stops{ 0, 90, 180, 270 };      // 3: its places (degrees from how it was built); the one it starts at; round the short way (0), always forwards (1), always back (2)
    int startAt = 0, way = 0;
    V3 slide{ 0, 3, 0 }; float slideSpeed = 2;        // 4: how far (blocks: right, up, front - it turns with it), blocks a second
    float back = 0;                                   // goes back to how it starts by itself after this many seconds there (0: never)
    int axis = 2;                                     // its axle: its own x, y or z
    V3 pivot{ 0.5, 0.5, 0.5 };                        // where the axle goes through, from its lowest corner (blocks; the middle of the pivot block)
    float speed = 45, angle = 90;                     // degrees a second (round and round: minus is the other way); how far it opens, or sways to each side
    float ease = 0.6f;                                // seconds to get up to speed
    bool on = true;                                   // at the start: moving (opens and shuts: turned). A lever or an event: the other one
    SoundUse moveSound, stopSound;                    // over and over while it moves; when it gets there
};

struct MechPlace { std::string mech; bool target = false; };   // a mech on the map (E1): which one; target: he only stands there, he never fights back
struct EnemyPlace { std::string type; bool heap = false; };   // an enemy on the map: its kind (EnemyDef::id); a heap of bones at the start

struct WorldObject {
    uint32_t id = 0;
    std::string name, folder = "Props", model;
    V3 pos{ 0, 0, 0 };                                // where the model's pivot sits
    double yaw = 0;                                   // degrees, around the up axis
    double pitch = 0, roll = 0;                       // degrees: nose up (tilt), right side down (roll) - as placed (saved), and a cutscene's or physics' (the gunship banking) while playing
    double scale = 1;                                 // props: the same in every direction (doors use Width x Height instead)
    Collide collide = Collide::Exact;
    ObjKind kind = ObjKind::Prop;
    DoorSettings door;
    PlatformSettings platform;                        // platforms and elevators: the path it follows
    PickupSettings pickup; TeleportSettings teleport; float spill = 3.5f;   // (a loading zone: how far the black comes out of it, blocks)
    TriggerSettings trigger;
    V3 size{ 2, 2, 2 };                               // trigger zones: their box (blocks)
    LightSettings light;                              // lights; and what any other object shines with while `lit`
    bool lit = false; V3 litAt{ 0, 0, 0 };             // a prop (a door, a platform ...) that gives light: from its middle, moved by this (blocks: right, up, front - it turns with it)
    bool ownGlow = false; GlowAnimSettings glowAnim;  // its own glow animation (off: its model's, from its material)
    ParticleSettings particles;                       // particle emitters
    AmbientSettings ambient;                          // ambient lights
    BreakSettings brk;                                // breakable: what breaks it, what is in it
    PhysSettings phys;                                // physics: static or dynamic
    BedSettings bed; SpotSettings spot;               // beds and NPC spots
    MechPlace mech;                                   // mechs
    EnemyPlace enemy;                                 // enemies
    TurnSettings turn;                                // contraptions
    UseSettings use;                                  // chests and levers
};
V3 bedLieWorld(const WorldObject& bed);               // where its sleeper lies, in the world
double bedLieYawDeg(const WorldObject& bed);          // (and which way, degrees)
V3 lightSpot(const WorldObject& o, const ModelFrame& m);   // where a lit object's light sits, in the world
// a light whose place is inside a full block (a lamp set into a wall) shines from the open side next to it: the way it faces, else up, else any side
V3 openSpot(const World& w, V3 p, V3 facing);
V3 objectStretch(const WorldObject& o, const ModelFrame& m);
// its own x (right), y (up), z (front) in the world, turned yaw, then tilted (pitch: the front up) and rolled (roll: the right side down); degrees
void turnAxes(double yawDeg, double pitchDeg, double rollDeg, V3& ax, V3& ay, V3& az);   // how much it is sized along its own x, y, z

const char* pickupName(PickupType t);
const char* triggerName(TriggerAction a);

struct Bag; struct ItemLibrary;   // (items.h)
// what you carry in Play mode: keys, collectibles; which pickups are gone (and when they come back)
struct PlayInventory {
    std::set<std::string> keys;
    std::map<std::string, int> counts;
    std::map<uint32_t, float> taken;                  // object id -> seconds until it is back (< 0: gone for good)
    bool has(uint32_t id) const { return taken.count(id) > 0; }
    // picks it up (false if it is not there): health goes up to at most maxHealth
    // items go into the bag's pack (not picked up when there is no room for any of it)
    bool collect(const WorldObject& o, float& health, float maxHealth, std::string& said, Bag* bag = nullptr, const ItemLibrary* lib = nullptr);
    void tick(float dt);
};

// a door in Play mode: shot -> the field dissolves -> it opens -> stays open -> closes -> the field comes back
struct DoorRuntime {
    enum State { Closed, Dissolving, Opening, Open, Closing, Restoring };
    State state = Closed; float t = 0;
    float field = 1;                                  // 1: the forcefield is fully there
    float hitU = 0.5f, hitV = 0.5f;                   // where it was hit (0..1 across the opening), the dissolve starts there
    static constexpr float dissolveTime = 0.35f, restoreTime = 0.45f;
    bool shoot(float u, float v);                     // true if the shot does something
    void open() { shoot(0.5f, 0.5f); }               // plain doors (no forcefield) open when you come near
    void tick(float dt, bool playerNear, float openLen, float closeLen, float stayOpen);
    bool blocks() const { return state != Opening && state != Open; }
    int clip = -1; float clipTime = 0;                // which animation to show: 0 open, 1 close, -1 none (as imported = closed)
};

// doors you open with Use (E): which way a door faces (flat, from its yaw), which side of it a point is on (rel: the point minus the door's
// middle; 0 right at it), whether it stands in the doorway, whether whoever opened it from openerSide has gone through (and `past` beyond),
// how well the hero reaches and faces it (-1: too far or not in front; up to 1 facing it straight)
V3 doorNormal(const WorldObject& o);
int doorSide(V3 rel, V3 n);
bool doorInDoorway(V3 rel, V3 n, double halfWidth);
bool doorPassedThrough(int openerSide, V3 rel, V3 n, double past = 1.5);
double doorReachScore(V3 rel, V3 heroForward, double reach = 2.0);
double doorReachSpan(V3 rel, V3 n, double halfWidth, V3 heroForward, double reach = 2.0);   // the same, to the nearest point along the door (a wide gate)

// the forcefield's place: a thin box filling the opening (opening: in model space)
Box3 fieldBox(const WorldObject& o, const ModelFrame& m, const Box3& opening);
void fieldQuad(const WorldObject& o, const ModelFrame& m, const Box3& opening, V3& origin, V3& across, V3& up, int side = 0);   // side 0 front, 1 back
Box3 turnedBoxPublic(const WorldObject& o, const ModelFrame& m, const Box3& modelBox);   // a model-space box, placed and turned like the object
bool fieldPartOn(const DoorSettings& d, const std::string& partName);    // is the field drawn on this moving part?
V3 objectPoint(const WorldObject& o, const ModelFrame& m, V3 local);              // model space -> world
std::vector<Box3> objectBoxes(const WorldObject& o, const ModelFrame& m, const std::vector<Box3>& mboxes);   // world space
Box3 objectBounds(const WorldObject& o, const ModelFrame& m);
bool rayBox(V3 o, V3 d, const Box3& b, double& t);                                  // t = where the ray enters

bool saveObjects(const std::string& path, const std::vector<WorldObject>& objs);
bool loadObjects(const std::string& path, std::vector<WorldObject>& objs);

// all block models of a project: <project>/models/<name>.txt
struct ModelLibrary {
    std::string dir;
    std::map<std::string, BlockModel> models;
    void loadAll(const std::string& folder);
    bool store(const BlockModel& m);                  // adds / replaces and saves
    bool remove(const std::string& name);
    std::string uniqueName(const std::string& base) const;
    const BlockModel* find(const std::string& n) const { auto it = models.find(n); return it == models.end() ? nullptr : &it->second; }
};

// selection box tool: what an action would change (for one undo step)
std::vector<Edit> fillEdits(const World& w, I3 lo, I3 hi, BlockId v);               // v = AIR deletes
std::vector<Edit> pasteEdits(const World& w, const BlockModel& m, I3 at, bool skipAir = true);   // at = the model's lowest corner

} // namespace mc
