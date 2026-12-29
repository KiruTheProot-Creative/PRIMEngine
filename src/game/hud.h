// hud.h : the in-game HUD's plain parts (Lorey's HUD, 2026-12-14): stamina (spent by rolls, attacks, jumps and sprinting, coming back
// after a pause), the minimap (a top-down picture of the blocks around the hero, north up) and where things land on it.
// The app draws the HUD (app_hud.cpp). Plain C++, tested.
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

namespace mc {

struct PlayerRules;

// stamina: actions spend it, it comes back after a short pause (slower behind the shield, not while sprinting)
struct StaminaPool {
    float value = 100, max = 100;
    float sinceSpent = 99;           // seconds since something spent it
    bool winded = false;             // run dry while sprinting: no sprint until it is back above a fifth
    void reset(float maxValue) { max = maxValue; value = maxValue; sinceSpent = 99; winded = false; }
    // can an action that costs this start? (with stamina limiting actions: only while there is some left, as in the Souls games)
    bool can(float cost, bool limits) const { return !limits || cost <= 0 || value > 0.5f; }
    void spend(float cost);          // (it may go to 0, never below)
    // sprinting: drains (per second); otherwise it comes back after `delay` seconds at `regen` a second (blocking: 40% of that)
    void update(float dt, bool sprinting, bool blocking, float drainPerSec, float regen, float delay, float blockRegen = 0.4f);   // (blockRegen: behind his shield it comes back this fast)
    bool canSprint(bool limits) const { return !limits || !winded; }
};

// the minimap: a picture of the area around a point, a block a pixel, north (-z) up, east (+x) right
struct MinimapImage {
    int size = 0;                    // pixels across (square)
    int originX = 0, originZ = 0;    // the world block at its top left
    std::vector<uint32_t> px;        // RGBA (r in the low byte)
};
// the blocks' colour from above: topColor(x, z, &height) gives a column's top block colour (0: nothing there) and its height
using ColumnFn = std::function<uint32_t(int x, int z, int& height)>;
// fills rows [row0, row1) of `img` around (cx, cz) (the picture is rebuilt a few rows a frame); shades slopes so the land reads
void minimapRows(MinimapImage& img, int cx, int cz, int row0, int row1, const ColumnFn& top);
// where a world point lands on the round map: offset from its middle in map pixels (north up), pushed to the edge when outside
// (`inside` false then); blocksAcross: how many blocks the round map shows across
void minimapPoint(double heroX, double heroZ, double x, double z, float blocksAcross, float mapPx, float& ox, float& oy, bool& inside);

}
