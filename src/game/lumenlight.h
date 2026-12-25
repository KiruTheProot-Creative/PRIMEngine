// lumenlight.h : the light a fallen enemy turns into (2026-12-24): he glows up white, dissolves into white-gold motes, and they fly into the hero.
// That is how the Lumen he gains are shown: they count when the first of the light reaches him. Plain C++, tested on Linux.
#pragma once
#include "game.h"
#include <cstdint>
#include <vector>

namespace mc {

struct LumenMote { V3 pos{ 0, 0, 0 }, vel{ 0, 0, 0 }; double born = 0, age = 0; float size = 1, wait = 0.4f; bool taken = false; };
struct LumenLight {
    enum { Melt = 1, Arrive = 2, Over = 4 };         // what a step began: he dissolves now (give it its motes), the first light reached the hero, nothing is left
    static constexpr double GLOW = 0.5, MELT = 1.1;  // seconds: he brightens; he comes apart
    int lumen = 0; bool on = false, paid = false;    // on: it has begun (else he is still falling); paid: its Lumen are his
    double t = 0, waited = 0; std::vector<LumenMote> motes;
    int count() const;                               // how many motes it wants: more Lumen, more light
    void fill(const std::vector<V3>& from, V3 middle, uint32_t seed);   // its motes, at these places on his body, let go one after another while he dissolves
    int step(double dt, V3 heroChest);
    float body() const;                              // how he is drawn: 0 as he is .. 1 all white, .. 2 dissolved
    float bright() const;                            // how much light it gives (0..1)
    V3 middle(V3 body) const;                        // where that light is: in him at first, then with the motes
};

}
