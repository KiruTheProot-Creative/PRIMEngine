// game.h : creative-mode player, undo history, world info file and settings. No Windows code: testable anywhere.
#pragma once
#include "titleworld.h"
#include "gamepad.h"
#include <map>
#include <set>
#include <array>
#include "../world/world.h"
#include "environment.h"
#include "packrule.h"
#include "items.h"
#include "weapons.h"
#include <cmath>
#include <string>
#include <vector>

namespace mc {

// what the player's keys do (Options > Controls): two keys each (Windows key codes: 1 left mouse, 2 right mouse, 'W'...; 0: none)
enum class Act { Forward, Back, Left, Right, Jump, Sprint, Walk, Attack, LockOn, Use, Map, Dodge, Crouch, Block, Parry, Bash, Finisher, Menu, Wheel, Cast, COUNT };   // (keys are saved by name: the order may change)
const char* actName(Act a);   // "Move forward"...
const char* actKey(Act a);    // "forward"... (in settings.txt)
struct KeyBinds {
    int key[(int)Act::COUNT][2];
    KeyBinds();               // the usual keys
    bool down(Act a, bool (*isDown)(int)) const { for (int k : key[(int)a]) if (k && isDown(k)) return true; return false; }
    bool uses(Act a, int vk) const { return vk && (key[(int)a][0] == vk || key[(int)a][1] == vk); }
    void set(Act a, int slot, int vk);   // another action using that key loses it (no key does two things)
};
const char* keyNameFallback(int vk);   // "Left mouse", "Space", "W", "F5"... ("" when unknown: the app asks Windows)

struct Settings {
    int renderDistance = 10;   // chunks around you, sideways
    int verticalDistance = 5;  // chunks above and below you
    int maxFps = 0;            // frame cap: at most this many frames a second, evenly spaced (0: no cap)
    int targetFps = 0;         // auto resolution: the render scale goes down (and back up) to keep this many frames a second (0 off)
    bool hideHidden = true;    // chunks hidden behind other things are not drawn (the depth of a frame or two before)
    int distantDetail = 2;     // far copies of the world past the render distance: 0 off, 1 to 2x, 2 to 4x, 3 to 8x as far
    float fov = 70, mouseSensitivity = 1.f, uiScale = 1.f;
    float soundVolume = 1.f;   // all sounds
    bool vsync = true;
    bool shareCard = true;     // other programs go first on the graphics card (a video on the second screen); the editor rests at 30 pictures a second while nobody touches anything
    bool blockPreview = true;  // see-through preview where the next block goes
    float timeOfDay = 10.f;    // hours, 0 .. 24
    bool dayCycle = false;     // the sun moves (one day = dayMinutes)
    float dayMinutes = 120;    // how long a whole day lasts, in real minutes
    int shadowQuality = 1;     // 0 off, above: on (four maps, sharp near you, coarser farther out; their size: shadowRes)
    float shadowDistance = 160; // blocks: how far shadows reach (the sharpness near you does not depend on it, nor on the render distance)
    int shadowSoft = 2;        // shadow edges: 0 sharp, 1 smooth, 2 soft like real sunlight (sharp near what casts them, softer farther away)
    float shadowSoftness = 1;  // how soft (smooth / realistic)
    float cloudCover = 0.5f;   // 0 = no clouds, 1 = overcast
    float groundFog = 1.0f;    // 0 = none, 1 = normal (thick in the morning), 2 = a lot
    bool cloudShadows = true;
    float bloom = 0.5f;        // glow around bright things, 0 = off
    int capePhysics = 2;       // capes: 0 low .. 3 ultra (cape.h)
    bool swaying = true;       // leaves and plants move in the wind
    int reflections = 1;       // 0 off, 1 normal, 2 high
    float renderScale = 1;     // the 3D world drawn at this part of the screen's size (0.5 .. 2: below 1 faster, above 1 supersampled); the HUD and menus stay sharp
    int antiAlias = 0;
    int upscaler = 1;          // fitting the world to the screen: 0 Sharp (this frame only), 1 PrimeScaler (rebuilt from several frames; at 100% the smoothest edges)
    float upSharp = 0.5f;      // PrimeScaler's sharpening
    int renderMode = 0;        // the look of the whole picture: 0 Normal, 1 DS (a low picture on top, a second smaller screen below with the HUD parts the DS screen takes), 2 Wee (the world at 720p)
    int dsHeight = 384;        // DS: how tall the top screen's world is drawn (pixels, 144 .. 720), enlarged with hard pixel edges
    float dsBottom = 0.6f;     // DS: the bottom screen's size, as part of the top screen's (0.3 .. 1)
    int pixelShadows = 0;      // shadows snapped to the texture's pixels: 0 off, 16 or 32 a block
    int probes = 0;            // light probes (bounce light everywhere, through the blocks): 0 off, 1 wide (every 4 blocks), 2 fine (every 2 blocks)
    bool showFps = false;      // frames a second in the corner         // smoothing jagged edges: 0 off, 1 smooth, 2 smoother (looks further along each edge)
    int reflectRes = 0;        // reflection resolution: 0 full, 1 three quarters, 2 half, 3 a quarter (rays traced smaller, laid over the full picture)
    int ambientOcclusion = 1;  // soft shadow in corners and under things, for everything on screen: 0 off, 1 normal, 2 high
    float aoStrength = 1.0f;
    bool connectTextures = true; // blocks set to connect creep over their neighbours with a jagged, pixel border (Blocks: Connects)
    float grassDistance = 32;  // grass blades on blocks that have them, out to this far (blocks; 0 off)
    float bumps = 1.0f;        // generated normals: a bumpy surface made from each texture's light and dark pixels (0 = off)
    float coat = 1.0f;         // coated textures: a fine noise over each pixel (0 = off)
    bool materials = true;     // texture materials: shiny, metal, glowing
    bool hudGlow = true;
    bool guessMaterials = true; // textures nobody set up get a material guessed from their name       // the HUD's glow, and its light on the helmet's 3D parts
    int shadowRes = 2048;      // each shadow map's size (pixels)
    float brightness = 1.0f;   // the whole picture
    bool fullscreen = false;   // borderless, over the whole screen
    float volWeapons = 1, volMovement = 1, volEnemies = 1, volWorld = 1;   // sound groups (times soundVolume, the master)
    float volMenus = 1, volMusic = 0.8f;
    bool invertY = false;      // the mouse: up looks down
    int lockMode = 0;          // lock-on: 0 as the game says, 1 hold the button, 2 a press locks / the next lets go
    int crouchMode = 0;        // the Crouch key: 0 hold it, 1 press to crouch / press again to stand
    bool caveCulling = true;   // chunks hidden behind walls / in rock are not drawn
    float flashes = 1;        // bright flashes (finishers, lightning, being hurt) this strong (0: none)
    float screenShake = 1;     // bosses, slams, roars shake the view this much (0: never)
    bool eyeAdapt = true;      // the picture gets brighter in dark places and darker in bright ones (as the world's look says)
    bool filmFx = true;        // the look's film grain and lens colour fringes
    bool rayTracing = true;    // rays through the blocks (a copy of the world on the graphics card): off: only what is on screen and shadow maps
    bool rtReflect = true, rtObjects = true, rtShadows = true;   // ... reflections of the blocks (off screen too), objects and enemies in them, lamp shadows through the blocks
    int lampBlocks = 2;        // glowing blocks: 0 classic (light spreads block by block), 1 real light, 2 real light and shadows
    float lampFill = 0.35f;    // real lamp blocks: how much of the classic spreading light stays as a soft fill (0 none .. 1 all)
    float focusBlur = 0.5f;    // depth of field: what is out of focus goes soft (0 off .. 1 strong; focus.h)
    float motionBlur = 0;      // the picture smeared as the camera moves (0 off .. 1: as long as a sixtieth of a second)
    bool lightFog = true;
    bool fogGrid = true;
    float lavaLight = 1;        // how strongly lava lights what is around it (and the air over it)        // smooth fog: a 3D grid built up over frames (off: every pixel marches through the air each frame)
    bool planarFloors = true;
    bool reflectWater = true;  // reflections: only on water. Everything else gets the sky's glimmer and its lamps' glints, as with them off (E1: painted metal needs no mirror; in a hall of it they were 6 to 7 ms)
    bool reflectReuse = true;  // reflections: half the pixels traced each frame (a checkerboard), the other half kept from the frame before
    int reflectChunks = 32;    // floor / water reflections: how many chunks far they mirror (the render distance or more: as far as the world is drawn)
    bool reflectFar = true;    // ... and then the far land too (its far copies)
    bool lensFlares = true;    // the sun makes a lens flare (as much as the area's look says)  // the shiny floor or water near you is reflected exactly (the world drawn once more)
    int bounce = 1;            // bounce light (screen-space GI): 0 off, 1 normal, 2 far-reaching      // lights glow in the air (beams, halos)
    int lightShadows = 4;      // how many lights (the nearest that cast shadows) get real shadows (shadow maps): 0 .. 128
    float lightShadowDist = 48; // ... only lights this near (blocks); they fade out toward it
    int lightShadowRes = 512;  // each side of a light's shadow map: 128, 256, 512
    float lampDistance = 64;   // real lamp blocks shine this far away (blocks), fading out toward it
    int waterCaustics = 2;     // water: light patterns on what is under it (0 off, 1 low, 2 high: two layers and colour fringes)
    bool waterCausticsAbove = true;   // ... and the waves' reflected light dancing on walls and undersides above the water
    bool waterShafts = true;   // light shafts when you are under water
    bool waterFoam = true;     // foam where the water meets the shore, and soft edges there
    bool visorDrops = true;    // water drops on the visor after you come out of the water (and in the rain)
    float causticStrength = 1.5f;   // how bright the caustics' lines are (0 .. 3)
    float godrays = 1;         // how strong the sun's light shafts are in fog and haze, and under water (0 off .. 3)
    KeyBinds keys;
    PadBinds pad;              // the controller's buttons (gamepad.h)
    float padDeadzone = 0.15f; // how far a stick must move before it counts (0..0.6)
    float padLookSpeed = 1;    // how fast the right stick turns the camera
    bool padInvertY = false;   // the right stick: up looks down
    int padConfirm = 0;        // the menus' yes button: 0 by the controller (Switch: A on the right), 1 the bottom one, 2 the right one
    bool load(const std::string& path);
    bool save(const std::string& path) const;
};
// the sun moves on: the hour (0 .. 24) by dt seconds of a day that lasts `minutes` - added up in small steps
// first (the hour is a float: adding a frame's sliver of a long day to it would lose part of it)
inline void dayAdvance(float& hour, double& carry, double dt, float minutes) {
    carry += dt * 24.0 / (60.0 * (minutes < 1 ? 1.0 : (double)minutes)); if (carry < 0.0002) return;
    double t = hour + carry; while (t >= 24) t -= 24; hour = (float)t; carry = t - (double)hour;
}

struct Controls { bool forward = false, back = false, left = false, right = false, jump = false, sneak = false, sprint = false;
                  bool crouch = false;                              // crouched: the crouch speed (the body's size: Player::crouched)
                  bool targeting = false;                           // the target button held (Zelda style): the targeting speed
                  bool orbit = false; V3 orbitAround{ 0, 0, 0 };   // lock-on: strafing alone circles this point at the same distance
                  double groundMul = 1;                             // on foot, walking or sprinting: his speed times this (stairs)
                  double targetMul = 1;                             // ... times this (Lorey's v34 locked-on clips are made for a quicker step)
                  bool push = false; V3 pushVel{ 0, 0, 0 };         // moved by something else this frame (a roll): this sideways speed, nothing from the keys
                  bool stick = false; float stickX = 0, stickY = 0;   // a controller's stick: which way (x right, y ahead) and how far (a little: slower)
                  int swim = 0; V3 swimVel{ 0, 0, 0 }; double floatFeetY = 0;   // swimming with the body's swim clips: 1 on the surface (the feet held at floatFeetY), 2 under it; the speed eases to swimVel
};

// the rules of the player while playing (the game maker sets these)
struct PlayerRules {
    float walkSpeed = 3.02f, sprintSpeed = 5.61f;   // blocks per second: the jog (30% slower than the first one, 4.32) and the sprint
    float accelTime = 0.12f, stopTime = 0.25f;        // seconds to get up to speed / to stop from walking speed (0: at once)
    float airControl = 0.6f;                          // how much you can steer and slow down in the air (1: as on the ground, 0: not at all)
    float jumpHeight = 1.25f;                         // blocks
    float gravity = 32;                               // blocks per second per second
    float maxHealth = 100;
    float lavaDamage = 40;                            // health per second in lava
    float voidDepth = -64;                            // fall below this height and you die
    float respawnDelay = 2;                           // seconds before you come back at the spawn point
    float fallDamage = 0;                             // health per block fallen beyond 4 blocks (0 = off)
    bool canSprint = true;
    float width = 0.6f, height = 1.8f, eyeHeight = 1.62f;   // the player's size (blocks): it fits through gaps wider and taller than this
    float stepHeight = 0.6f;                          // walks up ledges this high by itself
    float crouchHeight = 0.83f;                       // crouched: this much of his height (the crouch clips: 83 %)
    float crouchSpeed = 0.64f;                        // crouched: this fast (blocks per second; the crouch_walk clip's own 11.3 px/s at 1.8 blocks tall)
    float targetSpeed = 1.3f;                         // with the target button held (strafing, walking back): this fast (blocks per second)
    // stamina and mana (the HUD's bars; hud.h): what each action costs, how it comes back
    float maxStamina = 100, maxMana = 100;
    float staminaRegen = 45, staminaDelay = 0.8f;     // a second, after this pause since it was last spent
    float costRoll = 22, costBackstep = 14, costLight = 14, costHeavy = 26, costBash = 12, costJump = 8, costSprint = 16;   // (sprint: a second)
    bool staminaLimits = true;                        // with none left: no rolls, attacks, jumps, nor sprinting until a fifth is back (the Souls way)
    // the hero's body (an imported model with bones), posed by the hero animator (heroanim.h)
    std::string bodyModel;                            // "": none
    std::string hairStyle;                            // the body model's hair style by name (hair_<style>_... in Blockbench); "": the one the file shows
    float bodyScale = 0;                              // 0: as tall as the hero
    float headFollow = 0.5f;                          // his head turns after the camera (0 not at all .. 1 all the way a neck goes)
    float bodyTurn = 180;                             // added to where he faces (degrees): 180 for a model whose front is its own -z
    // set while playing (armour, gear - from the hero's things later); not saved with the rules
    float damageTaken = 1;                            // how much of the damage gets through
    bool freeInLiquid = false;                        // water and lava do not slow him
    float jumpSpeed() const { return std::sqrt(2 * gravity * std::max(0.1f, jumpHeight)); }
};

// the lantern at his hip (hiplantern.h swings it)
struct HipLantern {
    std::string model; float size = 0.62f;           // "": none; size against the hero's pixels
    float at[3] = { 6.25f, 17.8f, 0.3f };            // where it hangs: the hero's model at rest (pixels; + his right, up, behind him), carried by his hips
    float light = 1; uint32_t color = 0xFFB852;      // the light it gives (0: none)
};

// the game being made: its name, where it starts, the player's rules (game/game.txt)
struct GameSettings {
    std::string name = "My Game";
    std::string startWorld;                           // world folder the game starts in
    std::string lastWorld;                            // the world the editor had open last
    PlayerRules player;
    std::vector<WeaponDef> weapons;                   // ZS-Engine: swords, shields, bows - where each sits on the hero (weapons.h)
    PlayGear playGear;                               // (play tests from the editor)
    HipLantern lantern;                              // hangs from his hip (hiplantern.h)
    std::string equipSword, equipShield;              // what he carries (weapon names; empty: nothing)
    float sheatheAfter = 6;                           // with nothing to fight, he puts his weapons away after this long (seconds; 0: never)
    bool titleScreen = true;                          // the built game starts with the title screen (titlescreen.h)
    std::string titleFont, titleMusic;                // its font (in the project's fonts folder) and music (in sounds); empty: the first one there
    float titleLoop = 0;                              // where the title music starts again when it ends (seconds; 0: from the start)
    std::string titleWorld; TitleNight titleNight;     // the world behind the title (titleworld.h; empty: one called "menu..." or "title...", "none": the fog) and its times
    float titleBloom = 8.86f, titleBurnIn = 13.1f, titleMenuIn = 17.65f;   // timed to the music: the series blooms in, E1 starts burning in, the menu appears (seconds)
    std::string titleSplash1 = "Made by Kiru", titleSplash2 = "Powered by Claude Code's E1-Engine", titleFranchise = "PROJECT", titleName = "E1";
    bool load(const std::string& path);
    bool save(const std::string& path) const;
};

struct Player {
    static constexpr double HALF_W = 0.3, HEIGHT = 1.8, EYE = 1.62;    // the default size (blocks)
    double halfW = HALF_W, height = HEIGHT, eyeH = EYE, stepH = 0.6;   // this player's size (from the game's player rules)
    void applySize(const PlayerRules& r);
    bool jumpPrev = false;
    bool crouched = false;                            // crouched: shorter (PlayerRules::crouchHeight) - set by the game, applied by applySize
    bool jumpedOut = false;                           // this update: jumped up out of water / lava (for the jump sound)
    V3 feet{ 0.5, 0, 0.5 }, vel{ 0, 0, 0 };
    double yaw = 0, pitch = 0;      // radians; yaw 0 looks toward +Z
    bool flying = true, onGround = false;
    V3 eye() const { return { feet.x, feet.y + eyeH, feet.z }; }
    V3 forward() const { return { std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch) }; }
    void look(double dx, double dy);                     // mouse movement in radians
    void update(const World& w, const Controls& c, double dt, const PlayerRules& rules = PlayerRules{});
    void toggleFly() { flying = !flying; vel.y = 0; }
    V3 dashVel{ 0, 0, 0 }; double dashT = 0; bool dashAir = false;   // a hop to the side (locked on) until you land
    void dash(V3 sideways, double maxTime = 0.9) { dashVel = { sideways.x, 0, sideways.z }; dashT = maxTime; dashAir = false; }
};

// Play mode: health, lava, falling out of the world, coming back at the spawn point
struct PlayState {
    enum Event { Nothing, Hurt, Died, Respawned };
    float health = 100; double deadFor = -1, hurtFlash = 0; int deaths = 0; const char* cause = "";
    double fallStart = 0; bool falling = false;
    bool dead() const { return deadFor >= 0; }
    void start(Player& p, const PlayerRules& r, V3 spawn, double spawnYaw);   // health full, standing at the spawn point
    Event tick(const World& w, Player& p, const PlayerRules& r, V3 spawn, double spawnYaw, double dt);
};

struct Edit { int x, y, z; BlockId before, after; };
class EditHistory {
public:
    void push(std::vector<Edit>&& group);               // one click (or one tool use) = one undo step
    bool undo(World& w);
    bool redo(World& w);
    size_t undoCount() const { return undos.size(); }
    void clear() { undos.clear(); redos.clear(); }
private:
    std::vector<std::vector<Edit>> undos, redos;
};

// how light itself is worked out (not only its colours): the engine's own; Unreal-like (physically based); Metroid Prime's
// (GameCube: soft painted light, baked lamp shadows, big glow); Prime Hunters' (DS: light from block to block, stepped)
enum class LightStyle { Classic, UE, Prime, Hunters, COUNT };
const char* lightStyleName(LightStyle s);
const char* lightStyleHint(LightStyle s);
// fog hanging in the hills: banks and scraps of cloud in a band of heights - the valley below stays clear, the ridges look out above
struct HillFog {
    float amount = 0;                               // how thick (0: none, 1: nothing to be seen through a bank)
    float low = 16, high = 44;                      // from which height to which (world Y)
    float cover = 0.55f, patch = 90;                // how much of the band is fog (0 a few scraps .. 1 closed), how large a bank is (blocks)
    float drift = 1; bool comes = false;            // how fast it creeps along; only in the morning, the evening and wet weather
    float now(float hour, float rain, float wet, float weatherFog) const;   // how thick at this hour, in this weather
    float billows() const;                          // a low layer (fog on the ground): how many billows go into one pattern. 0: a tall band
    float denser() const;                           // a low layer is thicker, or nothing of it would be seen
    float period() const;                           // the size of its pattern: goes into 14400 blocks a whole number of times (the picture's world repeats there)
};
struct WorldInfo {
    std::string name = "New World";
    int genKind = Generator::Flat;
    std::vector<std::pair<std::string, int>> layers = { { "stone", 3 }, { "dirt", 2 }, { "grass", 1 } };
    TerrainSettings terrain;                        // the generator's settings (genKind Terrain)
    Player player;
    std::string hotbar[9]; int hotSel = 0;
    std::string weather = "partly_cloudy"; bool autoWeather = false;
    std::string environment = "temperate";
    std::string look = "Natural";                   // the colour look (Looks: tone curve, exposure, bloom, grading ...)
    LightStyle lightStyle = LightStyle::Classic;    // how light is worked out here
    bool smoothFaceted = true;                      // smooth ground (blocks ticked Smooth): flat-shaded triangles (the Prime Hunters look) or rounded
    bool trueDark = true;                           // no sky light under roofs and in caves: only lights, lamps and glowing things light them
    float nightDark = 0.85f;                        // how dark nights are: 0 bright (the old nights) .. 1 pitch dark (only the moon, faintly, and your lights)
    float minLight = 0; uint32_t minLightColor = 0x8C9AB0;   // true darkness: the least light in closed spaces (0 none .. 1 bright), in this colour
    int darkOutline = 0;                            // the dark zones' outline: 0 purple, 1 black (Lorey's two pictures)
    float startHour = 10; bool keepClock = false;   // the clock when the world opens (and play starts): this hour, or (keepClock) where it was left
    bool hasSpawn = false; V3 spawn{ 0.5, 0, 0.5 }; double spawnYaw = 0;   // where the player starts when playing
    std::vector<EnvZone> zones;
    std::vector<PackRule> packs;                    // enemies that turn up by themselves
    HillFog hillFog;
    bool load(const std::string& dir);
    bool save(const std::string& dir) const;
    void applyGenerator(Generator& g, const BlockRegistry& r) const;
};

// text in a one-line file field: spaces, % and line breaks escaped ("-": empty)
std::string escText(const std::string& s);
std::string unescText(const std::string& s);

// what happened in a world this play session (going to another world and coming back keeps it): blocks broken, event cards
// that ran (an "only once" one never again), objects events hid / showed / switched off / locked, doors events opened, platforms
// they set moving, trigger zones used up
struct WorldMemory {
    struct Fired { int card = 0; std::string name; int count = 0; bool counted = false; };   // (the card's name: still the same card?)
    std::vector<std::array<int, 4>> broken;            // x, y, z, the block that was there
    std::vector<Fired> fired;
    std::set<uint32_t> hidden, off, locked, held, kicked;   // object ids
    std::map<uint32_t, int> places;                     // contraptions that turn to places: which one
    std::set<uint32_t> slain;                           // enemies beaten since he last rested
    std::set<uint32_t> triggered;                       // trigger zones that work only once, used up
    bool empty() const { return broken.empty() && fired.empty() && hidden.empty() && off.empty() && locked.empty() && held.empty() && kicked.empty() && triggered.empty() && slain.empty() && places.empty(); }
};

} // namespace mc
