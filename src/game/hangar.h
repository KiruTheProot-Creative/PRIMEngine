#pragma once
// hangar.h : the mech game's menu (E1, Lorey's E1-menu-v2 and E1-workshop-v1), the parts of it that need no window: what the player chose
// (mech, paint, three loadouts each), the workshop's rules, painting a mech's picture by its mask, the line between x-ray and steel, the dark
// room he stands in, moving between buttons. The room's space: one unit is one pixel of a mech of size 4, y up, the camera looks along +z.
#include "mech.h"
#include <map>
#include <string>
#include <vector>

namespace mc {

// ---------------------------------------------------------------- what he chose
struct HangarFit { std::vector<std::string> guns, items; std::vector<char> full; bool operator==(const HangarFit& o) const { return guns == o.guns && items == o.items && full == o.full; } };   // a gun for each socket, full: fires both barrels at once; an item for each slot ("": empty)
struct HangarChoice {
    std::string mech; struct Own { uint32_t paint[2] = { 0, 0 }; bool painted = false; int load = 0; bool made[3] = { false, false, false }; HangarFit fits[3]; }; std::map<std::string, Own> own;   // three loadouts; one that was never touched: as he was built
    std::string text() const; void read(const std::string& t);
    int tidy(const MechBook& b);                         // takes off what doesn't fit any more (an arm is smaller now, a gun is gone). How many
    const MechDef* def(const MechBook& b) const;         // the chosen mech (one that is gone: the book's own)
    void paintOf(const MechDef& d, uint32_t out[2]) const;
    int loadOf(const MechDef& d) const; void setLoad(const MechDef& d, int k); HangarFit fitOf(const MechDef& d) const; void setFit(const MechDef& d, const HangarFit& f);   // the loadout in use
    std::string gunOf(const MechDef& d, size_t socket) const { const HangarFit f = fitOf(d); return socket < f.guns.size() ? f.guns[socket] : ""; }
    void setPaint(const MechDef& d, int which, uint32_t c); void swapPaint(const MechDef& d); void factory(const MechDef& d);
    MechDef worn(const MechDef& d) const;                // that mech with his paint, his guns and what is inside him
};
// ---------------------------------------------------------------- the workshop's rules
HangarFit factoryFit(const MechDef& d);
struct HangarSums { float tons = 0, most = 0, ammoFor = -1, heatFor = -1; int shots = 0, guns = 0; bool shells = false, inside = true; };   // ammoFor, heatFor: seconds with all guns firing (-1: never runs out, never overheats); inside: only what is in the guns themselves
HangarSums fitSums(const MechDef& d, const MechBook& b, const HangarFit& f);
// puts a gun or an item there (place: the sockets first, then the slots; "": empties it). Why not: what to tell him, and nothing has changed
std::string fitPut(const MechDef& d, const MechBook& b, HangarFit& f, int place, const std::string& what);
std::string fitSwap(const MechDef& d, const MechBook& b, HangarFit& f, int from, int to);
int fitFree(const MechDef& d, const MechBook& b, const HangarFit& f, int from, const std::string& what);   // the first empty place from there on where it would go (round again; -1: none)
// the mask's red is the first colour, its green the second, its blue how bright against the plain colour (128: the same). Everything else stays
bool paintPicture(const std::vector<uint8_t>& tex, const std::vector<uint8_t>& mask, const uint32_t paint[2], std::vector<uint8_t>& out);
void rgbToHsv(uint32_t c, float hsv[3]); uint32_t hsvToRgb(const float hsv[3]);   // 0..1 each; 0xRRGGBB

// ---------------------------------------------------------------- from light to steel: below the line he is real, above it an x-ray
struct PrintLine { float y = -5, from = -5, to = -5, t = 0, time = 0; bool moving = false; void go(float target, float seconds) { from = y; to = target; t = 0; time = seconds; moving = true; } bool step(float dt); };   // step: true when it has just arrived

// ---------------------------------------------------------------- the hall
enum HangarPic { HgFloor, HgWall, HgWhite, HgPics };
struct HangarVert { float p[3], n[3], uv[2]; };
struct HangarBatch { int pic = 0; float tint[3] = { 1, 1, 1 }; int glow = 0; bool cube = false; int first = 0, count = 0; };   // glow: 0 lit like the rest, 1..4 that pair of tubes. cube: no part of the room - one box, -0.5 .. 0.5, for what glows inside him
struct HangarHall { std::vector<HangarVert> v; std::vector<HangarBatch> batches; void make(); };
struct HangarLamp { V3 at; float power; uint32_t colour; }; const HangarLamp* hangarLamps();   // four
std::vector<uint8_t> hangarPlainPic(int pic, int& w, int& h);

enum class HgScreen { Splash, Warn, Title, Main, Sandbox, Credits, Workshop };
struct HangarCamera {   // glides from screen to screen
    V3 at{ 14, 24, -88 }, to{ 0, 21, 0 }; double side = 0.19;   // side: how far he stands right of the middle (share of the width)
    void step(HgScreen s, bool options, double tall, double tilt, double zoom, double dt);   // tall: his height
    static bool lit(HgScreen s, bool options) { return s == HgScreen::Sandbox && !options; }
};
struct HangarLights { bool want = false, slow = true; float t = 99, on[4] = { 0, 0, 0, 0 }; void set(bool w) { if (w != want) { want = w; t = 0; } } void step(float dt, bool flash); float all() const { return (on[0] + on[1] + on[2] + on[3]) / 4; } };

// ---------------------------------------------------------------- buttons
struct HgItem { std::string id; float x = 0, y = 0, w = 0, h = 0; bool dead = false; };   // 1920 x 1080
int hangarMove(const std::vector<HgItem>& items, int from, int dx, int dy);   // the nearest one that way (none: from)
int hangarAt(const std::vector<HgItem>& items, float x, float y);            // -1: none there

// the dark between the menu and the game: 0 none .. 1 black
struct HangarDoors { float shut = 0, t = 0; int way = 0; bool slam = false; void close() { way = 1; t = 0; slam = false; } void open() { way = -1; t = 0; } void step(float dt); bool any() const { return way != 0 || shut > 0; } };   // slam: it is just dark

} // namespace mc
