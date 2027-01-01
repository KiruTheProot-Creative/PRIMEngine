#pragma once
// hangar.h : the mech game's menu (E1, Lorey's E1-menu-v1), the parts of it that need no window: what the player chose (mech, paint, guns),
// painting a mech's picture by its mask, the light that prints him into steel, the hall he stands in, moving between buttons, the doors.
// The hall's space: one unit is one pixel of a mech, y up, the camera looks along +z, he looks at it (-z). No Windows code here.
#include "mech.h"
#include <map>
#include <string>
#include <vector>

namespace mc {

// ---------------------------------------------------------------- what he chose
struct HangarChoice {
    std::string mech; struct Own { uint32_t paint[2] = { 0, 0 }; bool painted = false; std::map<std::string, std::string> guns; }; std::map<std::string, Own> own;   // guns: socket's name -> gun's name ("-": stays empty)
    std::string text() const; void read(const std::string& t);
    const MechDef* def(const MechBook& b) const;         // the chosen mech (one that is gone: the book's own)
    void paintOf(const MechDef& d, uint32_t out[2]) const;
    std::string gunOf(const MechDef& d, size_t socket) const;
    void setPaint(const MechDef& d, int which, uint32_t c); void setGun(const MechDef& d, size_t socket, const std::string& gun); void swapPaint(const MechDef& d); void factory(const MechDef& d);
    MechDef worn(const MechDef& d) const;                // that mech with his paint and his guns
};
// the mask's red is the first colour, its green the second, its blue how bright against the plain colour (128: the same). Everything else stays
bool paintPicture(const std::vector<uint8_t>& tex, const std::vector<uint8_t>& mask, const uint32_t paint[2], std::vector<uint8_t>& out);
void rgbToHsv(uint32_t c, float hsv[3]); uint32_t hsvToRgb(const float hsv[3]);   // 0..1 each; 0xRRGGBB

// ---------------------------------------------------------------- from light to steel: below the line he is steel, above it a hologram
struct PrintLine { float y = -5, from = -5, to = -5, t = 0, time = 0; bool moving = false; void go(float target, float seconds) { from = y; to = target; t = 0; time = seconds; moving = true; } bool step(float dt); };   // step: true when it has just arrived

// ---------------------------------------------------------------- the hall
enum HangarPic { HgPlate, HgFloor, HgRib, HgHazard, HgDeep, HgWhite, HgPics };
struct HangarVert { float p[3], n[3], uv[2]; };
struct HangarBatch { int pic = 0; float tint[3] = { 1, 1, 1 }; int glow = 0; bool table = false; int first = 0, count = 0; };   // glow: 0 lit like the rest, 1..4 that lamp, 5 the ring. table: turns with him
struct HangarHall { std::vector<HangarVert> v; std::vector<HangarBatch> batches; void make(); };
struct HangarLamp { V3 at; float power; uint32_t colour; }; const HangarLamp* hangarLamps();   // four
std::vector<uint8_t> hangarPlainPic(int pic, int& w, int& h);   // a plain picture of each, when the project has none

enum class HgScreen { Splash, Warn, Title, Main, Sandbox, Credits };
struct HangarCamera {   // glides from screen to screen
    V3 at{ 0, 24, -90 }, to{ 0, 22, 0 }; double side = 0, holo = 0; float quake = 0;   // side: how far he stands right of the middle (share of the width); holo: how strong his light is
    void step(HgScreen s, bool options, double tall, double tilt, double zoom, double dt);   // tall: his height in pixels
    static bool lit(HgScreen s, bool options) { return s == HgScreen::Sandbox && !options; }
};
struct HangarLights { bool want = false; float t = 99, on[4] = { 0, 0, 0, 0 }; void set(bool w) { if (w != want) { want = w; t = 0; } } void step(float dt, bool flash); float all() const { return (on[0] + on[1] + on[2] + on[3]) / 4; } };

// ---------------------------------------------------------------- buttons
struct HgItem { std::string id; float x = 0, y = 0, w = 0, h = 0; bool dead = false; };   // 1920 x 1080
int hangarMove(const std::vector<HgItem>& items, int from, int dx, int dy);   // the nearest one that way (none: from)
int hangarAt(const std::vector<HgItem>& items, float x, float y);            // -1: none there

// the steel doors between the menu and the game: 0 open .. 1 shut
struct HangarDoors { float shut = 0, t = 0; int way = 0; bool slam = false; void close() { way = 1; t = 0; slam = false; } void open() { way = -1; t = 0; } void step(float dt); bool any() const { return way != 0 || shut > 0; } };   // slam: it has just hit

} // namespace mc
