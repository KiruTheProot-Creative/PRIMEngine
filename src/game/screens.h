#pragma once
// screens.h : what a mech's cockpit screens show (E1, Lorey's E1-cockpit-screens): weapons and ammunition, the mech by his parts, heat.
// Painted pixel by pixel into small pictures; the engine only lays them onto the glass. No Windows code here.
#include "mech.h"
#include <cstdint>
#include <string>
#include <vector>

namespace mc {

struct ScreenPic {
    int w = 0, h = 0; std::vector<uint32_t> px;            // 0xAABBGGRR, black where nothing shines
    void size(int W, int H) { w = W; h = H; px.assign((size_t)W * H, 0xFF000000u); }
    void dot(int x, int y, uint32_t rgb, float k = 1);     // rgb: 0xRRGGBB
    void box(int x, int y, int W, int H, uint32_t rgb, float k = 1);
    void text(int x, int y, const std::string& t, uint32_t rgb, int big = 1, float k = 1);   // small letters, 5 x 7 pixels each (big: times that)
    static int wide(const std::string& t, int big = 1) { return t.empty() ? 0 : ((int)t.size() * 6 - 1) * big; }
};
struct ScreenGun { std::string name; bool none = false, firing = false, spinning = false; int left = 0, full = 0; bool laser = false; float ready = -1; int barrels = 1; bool both = false; };   // ready: a cannon's, 0 just fired .. 1 (-1: no cannon)
struct ScreenNow { std::vector<ScreenGun> guns; std::vector<float> zones; float legs = 0, heat = 0; double time = 0; };   // zones: how whole each part is, 1 .. 0; legs: degrees his legs point to the right of his torso; heat: 1 - he overheats
// how he looks from the front: for every pixel how bright he is there, and which of his parts it is (255: none)
struct MechFace { int w = 0, h = 0; std::vector<uint8_t> zone; std::vector<float> light; void make(const MechDef& d, const MechBook& book, const MechRig& rig, const MeshModel* const gun[2], int W, int H); };
void screenSize(double wide, double high, int& w, int& h);   // pixels for a glass of this size (the cabin's own pixels), at most 160 x 72
void screenWeapons(ScreenPic& p, const ScreenNow& n); void screenMech(ScreenPic& p, const ScreenNow& n, const MechFace& f); void screenHeat(ScreenPic& p, const ScreenNow& n);
int lampOf(const ScreenNow& n, int lamp, int lamps);        // is this lamp on (1 red, 2 amber, 3 green, 0 off)? Six: three for each arm; three: for the whole mech

} // namespace mc
