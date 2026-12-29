// uikit.h : colour helpers for the game's dark fantasy look (app_uikit.cpp, the HUD, the menus)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "imgui.h"

namespace uik {
// a drawn outline filled, dents and all, whichever way round it was drawn (ImGui fills one that runs the other way straight across its dents)
inline void fillOutline(ImDrawList* dl, std::vector<ImVec2> v, ImU32 c) {
    double a = 0; for (size_t i = 0; i < v.size(); i++) { const ImVec2& p = v[i], & q = v[(i + 1) % v.size()]; a += (double)p.x * q.y - (double)q.x * p.y; }
    if (v.size() < 3) return; if (a < 0) std::reverse(v.begin(), v.end()); dl->AddConcavePolyFilled(v.data(), (int)v.size(), c);
}
// the game's colours (Lorey; the texts': stone and iron, 2026-12-29)
namespace pal {
constexpr uint32_t line = 0xACACAC, metalDark = 0x5B5B5B, metalHi = 0xBFBFBF, rim = 0x727272, edgeBright = 0xCFCFCF;   // frames, housings, rims
constexpr uint32_t text = 0xDCD6C8, textBright = 0xF4EFE2, textMuted = 0xA59F93, paperInk = 0x2C1D10, paperMuted = 0x6A4F30, plateText = 0xDEDEDE, icon = 0xB3B3B3, iconOpen = 0xE6E6E6;
constexpr uint32_t back = 0x101010, panelBack = 0x0E0E0E, plateBack = 0x171717, tipBack = 0x222222, shieldBack = 0x181818, ink = 0x0A0A0A, tick = 0x2C2C2C;
constexpr uint32_t medalInner = 0x2E2E2E, medalOuter = 0x101010, tabInner = 0x262626, tabOuter = 0x0F0F0F;
constexpr uint32_t activeInner = 0x3E3E3E, activeOuter = 0x121212, glow = 0xD8D8D8, crest = 0xEEEEEE, pale = 0xF2F2F2;   // the chosen / active thing: charcoal with a pale glow
constexpr uint32_t ring0 = 0xBFBFBF, ring1 = 0x636363, ring2 = 0x9D9D9D, ring3 = 0x3B3B3B;   // the minimap's iron ring, lit from the top left
constexpr uint32_t health0 = 0xD0524A, health1 = 0x9A2722, health2 = 0x5C1310, mana0 = 0x6F9FE0, mana1 = 0x355F9E, mana2 = 0x18315C;
constexpr uint32_t stamina0 = 0xC1C1C1, stamina1 = 0x888888, stamina2 = 0x4D4D4D, lost0 = 0xD0D0D0, lost1 = 0x8A8A8A;
constexpr uint32_t stunned = 0xD6D6D6, stun0 = 0xEAEAEA, stun1 = 0xA0A0A0, marker = 0xF0F0F0, heroArrow = 0xC0402E, heroArrowEdge = 0xEDEDED;
constexpr uint32_t better = 0xA9C491, worse = 0xD58B80;   // item compare
}
inline ImU32 col(uint32_t rgb, float a = 1) { return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); }
inline ImU32 mix(uint32_t a, uint32_t b, float t, float alpha = 1) {   // a to b (0xRRGGBB), as an ImGui colour
    auto c = [&](int sh) { int x = (int)((a >> sh) & 255), y = (int)((b >> sh) & 255); return (int)(x + (y - x) * std::clamp(t, 0.f, 1.f) + 0.5f); };
    return IM_COL32(c(16), c(8), c(0), (int)(std::clamp(alpha, 0.f, 1.f) * 255));
}
inline float bigPixelOf(float s) { return std::max(1.f, std::round(3 * s)); }   // the screen pixels of one picture pixel (nineslice.h)
// the menus' layout space: 1920 x 1080, scaled to the screen's height and centred
struct MenuSpace {
    float s = 1, ox = 0, oy = 0;
    ImVec2 P(float x, float y) const { return ImVec2(ox + x * s, oy + y * s); }
    ImVec2 Inv(ImVec2 p) const { return ImVec2((p.x - ox) / s, (p.y - oy) / s); }
};
inline bool inRectM(ImVec2 p, float x, float y, float w, float h) { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
}
