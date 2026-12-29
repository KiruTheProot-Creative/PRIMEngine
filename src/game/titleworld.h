// titleworld.h : the title screen over a living world (Lorey's title screen v2, 2026-12-29). A map of the project stands behind the title:
// its spawn point is the camera, the hero's model placed there is the keeper, sitting before a lantern. Night fades in, the lantern lights,
// the sky follows, the series' name, the title burning in, the menu. Only the times and curves are here (seconds from the music's start),
// so they can be checked without a graphics card; the app draws (app_titleworld.cpp).
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace mc {

struct TitleNight {   // when things happen, in step with the music
    float nightIn = 7.3f;     // the dark world fades in out of black
    float lantern = 10.6f;    // the lantern lights
    float series = 14.3f;     // the series' name
    float burn = 17.6f;       // the title burns in, left to right
    float menu = 20.8f;       // the menu
    float entry = 27.65f;     // the music's big entry: the lantern swells, something looks back out of the dark
    void tidy() {   // (typed by hand, or a damaged file: in order, sensibly apart)
        auto in = [](float v, float lo, float hi, float d) { return std::isfinite(v) ? std::clamp(v, lo, hi) : d; };
        nightIn = in(nightIn, 0.f, 120.f, 7.3f); lantern = in(lantern, nightIn, 180.f, nightIn + 3.3f); series = in(series, nightIn, 200.f, nightIn + 7.f);
        burn = in(burn, series + 0.5f, 220.f, series + 3.3f); menu = in(menu, burn + 1, 240.f, burn + 3.2f); entry = in(entry, 0.f, 600.f, menu + 6.85f);
    }
};

inline float titleEase(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }

inline float titleLamp(float t, const TitleNight& n) {   // the lantern's light (1: as it was made): out, a try, a dip, up past itself, settled; it flickers; the big entry swells it
    const float d = t - n.lantern; if (d <= 0) return 0;
    static const float K[][2] = { { 0, 0 }, { 0.25f, 0.5f }, { 0.5f, 0.28f }, { 1.7f, 1.55f }, { 3.5f, 1.f } };
    float k = 1; for (int i = 0; i < 4; i++) if (d < K[i + 1][0]) { k = K[i][1] + (K[i + 1][1] - K[i][1]) * titleEase((d - K[i][0]) / (K[i + 1][0] - K[i][0])); break; }
    const float e = t - n.entry; if (e > 0 && e < 2.4f) k *= 1 + 0.28f * titleEase(e / 0.18f) * (1 - titleEase((e - 0.18f) / 2.f));
    return k * (1 + 0.035f * std::sin(t * 2.3f) + 0.028f * std::sin(t * 5.9f + 1.1f) + 0.022f * std::sin(t * 13.7f + 2.6f));
}
constexpr float kTitleSkyBefore = 0.13f;
inline float titleSky(float t, const TitleNight& n) { return kTitleSkyBefore + (1 - kTitleSkyBefore) * titleEase((t - n.lantern) / 4.8f); }   // the sky's light: nearly none, then with the lantern up to its own
inline float titleNight(float t, float readyFor, const TitleNight& n) { return 1 - std::min(titleEase((t - n.nightIn) / 2.2f), titleEase(readyFor / 1.2f)); }   // black over the world: till its time, and till it has loaded (readyFor: how long it has been)

inline float titleEyes(float t, const TitleNight& n) {   // two eyes in the dark: how far open (0..1). At the big entry, then again every 45 to 90 s; 4.4 s each time, one blink
    float at = n.entry; uint32_t h = 2166136261u;
    for (int i = 0; i < 100000 && t >= at; i++) {
        const float d = t - at;
        if (d < 4.4f) { float o = std::min(titleEase(d / 0.5f), titleEase((4.4f - d) / 0.35f)); if (d > 2.3f && d < 2.5f) o *= std::fabs((d - 2.4f) / 0.1f); return o; }
        h = (h ^ (uint32_t)(i + 7)) * 16777619u; at += 4.4f + 45.f + (float)((h >> 12) % 4500) / 100.f;
    }
    return 0;
}

// the hero's model put into the map as a stand-in: the same model, or another version of it (name_M_v38 for name_F_v47)
inline std::string titleBodyFamily(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    size_t v = s.rfind("_v"); if (v != std::string::npos && v + 2 < s.size() && std::all_of(s.begin() + (long)v + 2, s.end(), [](unsigned char c) { return std::isdigit(c) || c == '.'; })) s.erase(v);
    if (s.size() > 2 && (s.compare(s.size() - 2, 2, "_m") == 0 || s.compare(s.size() - 2, 2, "_f") == 0)) s.erase(s.size() - 2);
    return s;
}
inline bool titleStandIn(const std::string& model, const std::string& hero) { return !model.empty() && !hero.empty() && titleBodyFamily(model) == titleBodyFamily(hero); }

// the world behind the title: the one picked; else the first called "menu..." or "title..." ("none": no world, the fog)
inline std::string titleWorldOf(const std::string& picked, std::vector<std::string> worlds) {
    if (picked == "none") return "";
    if (!picked.empty() && std::find(worlds.begin(), worlds.end(), picked) != worlds.end()) return picked;
    std::sort(worlds.begin(), worlds.end());
    for (const std::string& w : worlds) { std::string l; for (char c : w) l += (char)std::tolower((unsigned char)c); l.erase(0, std::min(l.size(), l.find_first_of("abcdefghijklmnopqrstuvwxyz")));   // ("-0- Menu map": numbered to stand first in the list)
        if (l.rfind("menu", 0) == 0 || l.rfind("title", 0) == 0) return w; }
    return "";
}

// the menu, in the 1920 x 1080 layout: the middle of button i's line (Continue has the newest save's line under it)
inline float titleMenuY(int i, bool hasContinue) { return 566 + 22 + 76.f * i + (hasContinue && i > 0 ? 34 : 0); }

}
