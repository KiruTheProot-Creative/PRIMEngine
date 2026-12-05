#include "planets.h"
#include "../core/vfs.h"
#include "visors.h"   // escText / unescText
#include <algorithm>
#include <fstream>
#include <sstream>

namespace mc {

Planet defaultPlanet() { return planetPreset("Earth-like"); }

const std::vector<std::string>& planetPresetNames() {
    static const std::vector<std::string> n = { "Earth-like", "Desert", "Ice", "Lava", "Gas giant", "Alien jungle", "Corrupted world", "Veyra" };
    return n;
}
Planet planetPreset(const std::string& kind) {
    Planet p; p.name = kind;
    if (kind == "Desert") {
        p.ocean = true; p.seaLevel = 0.3f; p.oceanColor = 0x2A7A8A; p.deepColor = 0x124050; p.ice = false; p.cloudCover = 0.15f; p.atmoColor = 0xFFB878; p.landScale = 1.3f;
        p.bands = { { 0xD8B070, 0 }, { 0xC08848, 0.25f }, { 0x9A5A30, 0.55f }, { 0x6A3A22, 0.8f } };
    } else if (kind == "Ice") {
        p.seaLevel = 0.45f; p.oceanColor = 0x3A7AA8; p.deepColor = 0x163A5A; p.iceCaps = 0.55f; p.cloudCover = 0.5f; p.atmoColor = 0xA8E0FF;
        p.bands = { { 0xC8DCE8, 0 }, { 0xA8C0D0, 0.35f }, { 0xF4FAFF, 0.6f } };
    } else if (kind == "Lava") {
        p.seaLevel = 0.42f; p.oceanColor = 0xFF6A18; p.deepColor = 0xC02808; p.oceanShine = 0.1f; p.ice = false; p.cloudColor = 0x3A302C; p.cloudCover = 0.35f;
        p.atmoColor = 0xFF5A20; p.night = true; p.nightColor = 0xFF5A10; p.nightAmount = 0.8f; p.roughness = 0.75f;
        p.bands = { { 0x2A2220, 0 }, { 0x3E322C, 0.4f }, { 0x18120F, 0.75f } };
    } else if (kind == "Gas giant") {
        p.ocean = false; p.ice = false; p.landScale = 0.6f; p.roughness = 0.2f; p.cloudCover = 0.2f; p.cloudSpeed = 0.8f; p.atmoColor = 0xFFD8A0; p.rings = true;
        p.bands = { { 0xC89A68, 0 }, { 0xE8C898, 0.2f }, { 0xA87048, 0.4f }, { 0xF0DEC0, 0.55f }, { 0xB88458, 0.75f }, { 0xE0BC8C, 0.9f } };
    } else if (kind == "Alien jungle") {
        p.seaLevel = 0.48f; p.oceanColor = 0x6A2A8A; p.deepColor = 0x2A0E40; p.iceCaps = 0.08f; p.iceColor = 0xC8FFE8; p.cloudColor = 0xE0FFD8; p.atmoColor = 0x7CFF9A;
        p.night = true; p.nightColor = 0x60FFC0; p.nightAmount = 0.5f;
        p.bands = { { 0x2E8A5A, 0 }, { 0x1E6A48, 0.3f }, { 0x5AC878, 0.55f }, { 0x8A5AC8, 0.82f } };
    } else if (kind == "Veyra") {   // MP4R's planet: not Earth - small ragged land in odd, muted colours (pale ochre shores, dull olive, mauve-brown highlands, ash-grey peaks)
        // under teal-grey seas and a thin pale-teal sky; the Phazon came down in one place: a bright core, cracks thinning out across the globe
        p.seed = 23; p.landScale = 2.9f; p.roughness = 0.85f; p.seaLevel = 0.5f; p.oceanColor = 0x2E5C66; p.deepColor = 0x0F2A33; p.oceanShine = 0.35f;
        p.bands = { { 0x9C9272, 0 }, { 0x6E7652, 0.06f }, { 0x56604A, 0.25f }, { 0x7A6670, 0.5f }, { 0x8E8A84, 0.72f }, { 0xD4DADA, 0.9f } };
        p.iceCaps = 0.06f; p.iceColor = 0xDCE6E8; p.cloudColor = 0xDDE6EA; p.cloudCover = 0.32f; p.cloudPuff = 0.35f; p.cloudShadows = 0.45f;
        p.atmoColor = 0x7FC0C8; p.atmoThick = 0.07f; p.atmoGlow = 1.0f;
        p.corrupt = true; p.corruptColor = 0x0A1C6E; p.veinColor = 0x4AA8FF; p.corruptAmount = 0.3f; p.veins = 0.9f; p.veinPulse = 0.4f;
        p.impact = 0.55f; p.impactLat = 18; p.impactLon = -28;
        p.tendrils = 0.18f; p.tendrilLength = 0.55f; p.tendrilSpeed = 0.4f; p.tendrilCount = 7;
    } else if (kind == "Corrupted world") {   // lush and green under a blue sky - streaked with Phazon, veins glowing
        p.seed = 7; p.landScale = 1.7f; p.roughness = 0.6f; p.seaLevel = 0.47f; p.oceanColor = 0x1E62A8; p.deepColor = 0x08244E; p.iceCaps = 0.1f;
        p.cloudCover = 0.4f; p.cloudShadows = 0.6f; p.atmoColor = 0x4A9CFF; p.atmoThick = 0.1f; p.atmoGlow = 1.3f;
        p.bands = { { 0xC8C48A, 0 }, { 0x3E9A3A, 0.05f }, { 0x22702A, 0.28f }, { 0x1A5224, 0.5f }, { 0x6A6A5A, 0.72f }, { 0xEEF4FA, 0.9f } };
        p.corrupt = true; p.corruptColor = 0x0A1E8C; p.veinColor = 0x3AA0FF; p.corruptAmount = 0.62f; p.veins = 0.95f; p.veinPulse = 0.5f;
        p.tendrils = 0.85f; p.tendrilLength = 0.95f; p.tendrilSpeed = 0.55f; p.tendrilCount = 9; p.atmoColor = 0x3A7CFF;
    } else {
        p.name = "Earth-like";
        p.bands = { { 0xD8C890, 0 }, { 0x5A9A48, 0.06f }, { 0x2E6A34, 0.3f }, { 0x7A6A58, 0.6f }, { 0xF2F4F8, 0.85f } };
    }
    return p;
}

int PlanetSet::find(const std::string& name) const { for (int i = 0; i < (int)planets.size(); i++) if (planets[i].name == name) return i; return -1; }

bool savePlanets(const std::string& path, const PlanetSet& set) {
    std::ofstream f(path); if (!f) return false;
    f << "planets 1\n";
    for (const Planet& p : set.planets) {
        f << "planet " << escText(p.name) << " " << p.seed << " " << p.landScale << " " << p.roughness << " " << p.pixels << "\n";
        f << "ocean " << (p.ocean ? 1 : 0) << " " << p.oceanColor << " " << p.deepColor << " " << p.seaLevel << " " << p.oceanShine << "\n";
        for (const PlanetBand& b : p.bands) f << "band " << b.color << " " << b.from << "\n";
        f << "ice " << (p.ice ? 1 : 0) << " " << p.iceColor << " " << p.iceCaps << "\n";
        f << "clouds " << (p.clouds ? 1 : 0) << " " << p.cloudColor << " " << p.cloudCover << " " << p.cloudPuff << " " << p.cloudSpeed << " " << p.cloudShadows << "\n";
        f << "atmo " << (p.atmo ? 1 : 0) << " " << p.atmoColor << " " << p.atmoThick << " " << p.atmoGlow << "\n";
        f << "night " << (p.night ? 1 : 0) << " " << p.nightColor << " " << p.nightAmount << "\n";
        if (p.corrupt) f << "corrupt 1 " << p.corruptColor << " " << p.veinColor << " " << p.corruptAmount << " " << p.veins << " " << p.veinPulse << "\n";
        if (p.impact > 0) f << "impact " << p.impact << " " << p.impactLat << " " << p.impactLon << "\n";
        if (p.tendrils > 0) f << "tendrils " << p.tendrils << " " << p.tendrilLength << " " << p.tendrilSpeed << " " << p.tendrilCount << "\n";
        f << "rings " << (p.rings ? 1 : 0) << " " << p.ringColor << " " << p.ringColor2 << " " << p.ringInner << " " << p.ringOuter << " " << p.ringTilt << "\n";
    }
    return (bool)f;
}
bool loadPlanets(const std::string& path, PlanetSet& set) {
    VIn f(path); if (!f) return false;
    set = PlanetSet{}; std::string line; Planet* cur = nullptr;
    while (std::getline(f, line)) {
        std::istringstream l(line); std::string k; l >> k; int on = 1;
        if (k == "planet") { Planet p; std::string n; l >> n >> p.seed >> p.landScale >> p.roughness >> p.pixels; p.name = unescText(n); p.bands.clear(); set.planets.push_back(p); cur = &set.planets.back(); continue; }
        if (!cur) continue;
        Planet& p = *cur;
        if (k == "ocean") { l >> on >> p.oceanColor >> p.deepColor >> p.seaLevel >> p.oceanShine; p.ocean = on != 0; }
        else if (k == "band") { PlanetBand b; if (l >> b.color >> b.from && (int)p.bands.size() < PLANET_BANDS) p.bands.push_back(b); }
        else if (k == "ice") { l >> on >> p.iceColor >> p.iceCaps; p.ice = on != 0; }
        else if (k == "clouds") { l >> on >> p.cloudColor >> p.cloudCover >> p.cloudPuff >> p.cloudSpeed >> p.cloudShadows; p.clouds = on != 0; }
        else if (k == "atmo") { l >> on >> p.atmoColor >> p.atmoThick >> p.atmoGlow; p.atmo = on != 0; }
        else if (k == "night") { l >> on >> p.nightColor >> p.nightAmount; p.night = on != 0; }
        else if (k == "impact") { l >> p.impact >> p.impactLat >> p.impactLon; p.impact = std::clamp(p.impact, 0.f, 1.f); }
        else if (k == "tendrils") { l >> p.tendrils >> p.tendrilLength >> p.tendrilSpeed >> p.tendrilCount; p.tendrilCount = std::clamp(p.tendrilCount, 1, 16); }
        else if (k == "corrupt") { l >> on >> p.corruptColor >> p.veinColor >> p.corruptAmount >> p.veins >> p.veinPulse; p.corrupt = on != 0; }
        else if (k == "rings") { l >> on >> p.ringColor >> p.ringColor2 >> p.ringInner >> p.ringOuter >> p.ringTilt; p.rings = on != 0; }
    }
    for (Planet& p : set.planets) { std::sort(p.bands.begin(), p.bands.end(), [](const PlanetBand& a, const PlanetBand& b) { return a.from < b.from; }); p.pixels = std::clamp(p.pixels, 0, 1024); }
    return true;
}

} // namespace mc
