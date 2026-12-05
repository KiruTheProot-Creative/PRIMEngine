#include "sound.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>

namespace mc {

// ------------------------------------------------------------------ WAV
static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
bool readWav(const std::vector<uint8_t>& b, WavData& out, std::string& err) {
    out = WavData{};
    if (b.size() < 12 || std::memcmp(b.data(), "RIFF", 4) || std::memcmp(b.data() + 8, "WAVE", 4)) { err = "not a WAV file"; return false; }
    int fmt = 0, ch = 0, bits = 0; uint32_t rate = 0; const uint8_t* data = nullptr; size_t dataLen = 0;
    for (size_t at = 12; at + 8 <= b.size();) {
        uint32_t len = rd32(&b[at + 4]); const uint8_t* body = &b[at + 8]; size_t avail = std::min<size_t>(len, b.size() - at - 8);
        if (!std::memcmp(&b[at], "fmt ", 4) && avail >= 16) {
            fmt = rd16(body); ch = rd16(body + 2); rate = rd32(body + 4); bits = rd16(body + 14);
            if (fmt == 0xFFFE && avail >= 26) fmt = rd16(body + 24);   // WAVE_FORMAT_EXTENSIBLE: the real format is in the sub-format
        } else if (!std::memcmp(&b[at], "data", 4)) { data = body; dataLen = avail; }
        at += 8 + len + (len & 1);
    }
    if (!ch || !rate || !data) { err = "no sound data in the file"; return false; }
    if (!(fmt == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) && !(fmt == 3 && bits == 32)) { err = "only PCM or 32-bit float WAV files (this one is format " + std::to_string(fmt) + ", " + std::to_string(bits) + " bit)"; return false; }
    int bytes = bits / 8; size_t n = dataLen / bytes; out.samples.resize(n); out.channels = ch; out.rate = (int)rate;
    for (size_t i = 0; i < n; i++) {
        const uint8_t* p = data + i * bytes; float v = 0;
        if (fmt == 3) { float f; std::memcpy(&f, p, 4); v = f; }
        else if (bits == 8) v = (p[0] - 128) / 128.f;
        else if (bits == 16) v = (int16_t)rd16(p) / 32768.f;
        else if (bits == 24) { int32_t x = (p[0] << 8) | (p[1] << 16) | ((uint32_t)p[2] << 24); v = (x >> 8) / 8388608.f; }
        else { int32_t x = (int32_t)rd32(p); v = x / 2147483648.f; }
        out.samples[i] = v;
    }
    out.samples.resize(n - n % ch);
    return true;
}
std::vector<uint8_t> wavBytes(const WavData& w) {
    std::vector<uint8_t> o; auto p32 = [&](uint32_t v) { for (int k = 0; k < 4; k++) o.push_back((uint8_t)(v >> (8 * k))); }; auto p16 = [&](uint16_t v) { o.push_back((uint8_t)v); o.push_back((uint8_t)(v >> 8)); };
    uint32_t data = (uint32_t)w.samples.size() * 2;
    o.insert(o.end(), { 'R', 'I', 'F', 'F' }); p32(36 + data); o.insert(o.end(), { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' }); p32(16);
    p16(1); p16((uint16_t)w.channels); p32((uint32_t)w.rate); p32((uint32_t)w.rate * w.channels * 2); p16((uint16_t)(w.channels * 2)); p16(16);
    o.insert(o.end(), { 'd', 'a', 't', 'a' }); p32(data);
    for (float s : w.samples) p16((uint16_t)(int16_t)std::lround(std::clamp(s, -1.f, 1.f) * 32767));
    return o;
}

float randomPitch(const SoundUse& s, uint32_t& seed) {
    seed = seed * 1664525u + 1013904223u; float r = ((seed >> 8) & 0xFFFF) / 65535.f * 2 - 1;
    return std::clamp(s.pitch * (1 + r * s.pitchVar), 0.05f, 4.f);
}

const SoundUse* SoundSet::pick(uint32_t& seed) {
    std::vector<int> ok; for (int i = 0; i < (int)sounds.size(); i++) if (!sounds[i].empty()) ok.push_back(i);
    if (ok.empty()) return nullptr;
    if (ok.size() == 1) { last = ok[0]; return &sounds[ok[0]]; }
    int i;
    do { seed = seed * 1664525u + 1013904223u; i = ok[(seed >> 8) % ok.size()]; } while (i == last);
    last = i; return &sounds[i];
}

// ------------------------------------------------------------------ timelines
float Timeline::length(float animLength, const std::vector<float>& soundLengths) const {
    float L = std::max(animLength / std::max(0.05f, animSpeed), shotAt);
    for (size_t i = 0; i < sounds.size(); i++) {
        const SoundUse& s = sounds[i].sound; float full = i < soundLengths.size() ? soundLengths[i] : 0;
        float len = s.length > 0 ? s.length : std::max(0.f, full - s.trimStart);
        L = std::max(L, sounds[i].at + len / std::max(0.05f, s.pitch));
    }
    return L;
}
void TimelinePlay::step(double dt, std::vector<int>& soundsNow, bool& shotNow, double until) {
    soundsNow.clear(); shotNow = false;
    if (!running()) return;
    for (size_t i = 0; i < tl->sounds.size() && i < started.size(); i++) if (!started[i] && tl->sounds[i].at <= t + 1e-9) { started[i] = 1; soundsNow.push_back((int)i); }
    if (!shotDone && tl->shotAt <= t + 1e-9) { shotDone = true; shotNow = true; }
    t += dt;
    bool more = !shotDone; for (char c : started) more |= !c;
    if (t > until && !more) { t = -1; tl = nullptr; }
}

// ------------------------------------------------------------------ the player's sounds
void PlayerSounds::rollMix(float speed, float top, float& volume, float& pitch) const {
    float t = std::clamp(speed / std::max(0.1f, top), 0.f, 1.f);
    volume = speed < 0.15f ? 0.f : 0.25f + 0.75f * t;   // still: silent; slow: soft; full speed: full volume
    pitch = 1.f + rollPitch * (t - 0.5f);                // a bit lower when slow, a bit higher when fast
}
float PlayerSounds::landVolume(float v) const { return v >= landQuiet ? 1.f : 0.f; }   // always the same volume (only very small drops are silent)
static std::string esc(const std::string& s) { std::string o; for (char c : s) { if (c == '%') o += "%25"; else if (c == ' ') o += "%20"; else if (c == '\n') o += "%0A"; else o += c; } return o.empty() ? "-" : o; }
static std::string unesc(const std::string& s) {
    if (s == "-") return ""; std::string o;
    for (size_t i = 0; i < s.size(); i++) { if (s[i] == '%' && i + 2 < s.size()) { o += (char)std::stoi(s.substr(i + 1, 2), nullptr, 16); i += 2; } else o += s[i]; }
    return o;
}
std::string soundUseText(const SoundUse& s) {
    std::ostringstream o; o << esc(s.file) << " " << s.volume << " " << s.pitch << " " << s.pitchVar << " " << s.trimStart << " " << s.length; return o.str();
}
bool soundUseFrom(const std::string& text, SoundUse& s) {
    std::istringstream l(text); std::string f; SoundUse r;
    if (!(l >> f >> r.volume >> r.pitch >> r.pitchVar >> r.trimStart >> r.length)) return false;
    r.file = unesc(f); s = r; return true;
}
float PlayerSounds::lowHealthVolume(float t) const {
    if (lowHealthFade <= 0.01f) return 1;
    float k = std::clamp(t / lowHealthFade, 0.f, 1.f); k = k * k * (3 - 2 * k);
    return 1 + (std::clamp(lowHealthQuiet, 0.f, 1.f) - 1) * k;
}
const std::vector<GameSoundSlot>& gameSoundSlots() {
    static const std::vector<GameSoundSlot> v = {
        { "visor", "Switching visors (all)", &PlayerSounds::visor, "Visors and scanning" }, { "visor_combat", "  to the Combat Visor", &PlayerSounds::visorCombat, "Visors and scanning" },
        { "visor_scan", "  to the Scan Visor", &PlayerSounds::visorScan, "Visors and scanning" }, { "visor_thermal", "  to the Thermal Visor", &PlayerSounds::visorThermal, "Visors and scanning" },
        { "visor_xray", "  to the X-Ray Visor", &PlayerSounds::visorXRay, "Visors and scanning" },
        { "scan_target", "Onto something to scan", &PlayerSounds::scanTarget, "Visors and scanning" }, { "scan_loop", "Scanning (a loop)", &PlayerSounds::scanLoop, "Visors and scanning" },
        { "scan_done", "Scan done", &PlayerSounds::scanDone, "Visors and scanning" }, { "scan_new", "A new scan entry", &PlayerSounds::scanNew, "Visors and scanning" },
        { "scan_open", "Scan text comes up", &PlayerSounds::scanOpen, "Visors and scanning" }, { "scan_close", "Scan text goes away", &PlayerSounds::scanClose, "Visors and scanning" },
        { "menu_open", "Pause menu opens", &PlayerSounds::menuOpen, "Menu and map" }, { "menu_close", "Pause menu closes", &PlayerSounds::menuClose, "Menu and map" },
        { "map_open", "Map opens", &PlayerSounds::mapOpen, "Menu and map" }, { "map_close", "Map closes", &PlayerSounds::mapClose, "Menu and map" },
        { "beam_switch", "Another beam", &PlayerSounds::beamSwitch, "Weapons" }, { "missile_switch", "Another missile", &PlayerSounds::missileSwitch, "Weapons" },
        { "empty", "Firing with none left", &PlayerSounds::empty, "Weapons" }, { "lock_on", "Locking on", &PlayerSounds::lockOn, "Weapons" }, { "lock_off", "Letting go", &PlayerSounds::lockOff, "Weapons" },
        { "grapple_fire", "Grapple Beam: shooting out", &PlayerSounds::grappleFire, "Weapons" }, { "grapple_latch", "Grapple Beam: latching on", &PlayerSounds::grappleLatch, "Weapons" },
        { "grapple_hum", "Grapple Beam: on (a loop)", &PlayerSounds::grappleHum, "Weapons" }, { "grapple_let_go", "Grapple Beam: letting go", &PlayerSounds::grappleLetGo, "Weapons" },
        { "pick_health", "Energy picked up", &PlayerSounds::pickHealth, "Pickups and alerts" }, { "pick_ammo", "Missiles / bombs picked up", &PlayerSounds::pickAmmo, "Pickups and alerts" },
        { "item_get", "An item (upgrade, tank)", &PlayerSounds::itemGet, "Pickups and alerts" }, { "saved", "The game is saved", &PlayerSounds::saved, "Pickups and alerts" },
        { "message", "A message", &PlayerSounds::message, "Pickups and alerts" },
        { "loop_combat", "In the Combat Visor (a loop)", &PlayerSounds::loopCombat, "Visors and scanning" }, { "loop_scan", "In the Scan Visor (a loop)", &PlayerSounds::loopScan, "Visors and scanning" },
        { "loop_thermal", "In the Thermal Visor (a loop)", &PlayerSounds::loopThermal, "Visors and scanning" }, { "loop_xray", "In the X-Ray Visor (a loop)", &PlayerSounds::loopXRay, "Visors and scanning" },
        { "door_open", "A door opens", &PlayerSounds::doorOpen, "Doors" }, { "door_close", "A door closes", &PlayerSounds::doorClose, "Doors" },
        { "door_field", "Its forcefield is shot away", &PlayerSounds::doorField, "Doors" }, { "door_locked", "It won't open (locked, wrong weapon, no key)", &PlayerSounds::doorLocked, "Doors" },
        { "hurt", "Getting hurt", &PlayerSounds::hurt, "Pickups and alerts" }, { "low_health", "Low energy (an alarm, a loop)", &PlayerSounds::lowHealth, "Pickups and alerts" },
        { "water_in", "Into the water", &PlayerSounds::waterIn, "Water" }, { "water_out", "Out of the water", &PlayerSounds::waterOut, "Water" },
        { "underwater", "Under water (a loop)", &PlayerSounds::underwater, "Water" }, { "shot_water", "A shot hitting the water", &PlayerSounds::shotWater, "Water" },
        { "death", "Dying: the hit", &PlayerSounds::death, "Death" }, { "death_static", "Static in the visor (a loop)", &PlayerSounds::deathStatic, "Death" },
        { "death_power", "The suit powering down", &PlayerSounds::deathPowerDown, "Death" }, { "death_off", "The picture switching off", &PlayerSounds::deathOff, "Death" },
    };
    return v;
}
bool savePlayerSounds(const std::string& path, const PlayerSounds& p) {
    std::ofstream f(path); if (!f) return false;
    f << "sounds 1";
    auto put = [&](const char* k, const SoundSet& s) { for (const SoundUse& u : s.sounds) if (!u.empty()) f << "\n" << k << " " << soundUseText(u); };   // one line per sound
    put("step", p.step); put("jump", p.jump); put("land", p.land); put("morph", p.morph); put("unmorph", p.unmorph); put("bomb", p.bomb); put("boom", p.boom); put("crumble", p.crumble);
    put("roll", p.roll); put("ball_land", p.ballLand); put("boost_charge", p.boostCharge); put("boost", p.boostGo); f << "\nroll_pitch " << p.rollPitch;
    for (const GameSoundSlot& g : gameSoundSlots()) put(g.key, p.*g.set);
    f << "\nscan_pitch " << p.scanPitch << "\nlow_health_at " << p.lowHealthAt << " " << p.lowHealthEvery << "\nvisor_loop_volume " << p.visorLoopVolume << "\nlow_health_fade " << p.lowHealthFade << " " << p.lowHealthQuiet << "\npower_down_fall " << p.powerDownFall << "\nmuffle_hz " << p.muffleHz;
    if (!p.spawnMusic.empty()) f << "\nspawn_music " << soundUseText(p.spawnMusic);
    f << "\nspawn_waits " << (p.spawnWaits ? 1 : 0);
    f << "\nevery " << p.stepEvery << "\nlanding " << p.landQuiet << " " << p.landLoud << "\n";
    return (bool)f;
}
bool loadPlayerSounds(const std::string& path, PlayerSounds& p) {
    VIn f(path); if (!f) return false;
    p = PlayerSounds{}; std::string line;
    while (std::getline(f, line)) {
        std::istringstream l(line); std::string k; l >> k; std::string rest; std::getline(l, rest);
        SoundSet* set = k == "step" ? &p.step : k == "jump" ? &p.jump : k == "land" ? &p.land : k == "morph" ? &p.morph : k == "unmorph" ? &p.unmorph : k == "bomb" ? &p.bomb : k == "boom" ? &p.boom : k == "crumble" ? &p.crumble : k == "roll" ? &p.roll : k == "ball_land" ? &p.ballLand : k == "boost_charge" ? &p.boostCharge : k == "boost" ? &p.boostGo : nullptr;
        if (!set) for (const GameSoundSlot& g : gameSoundSlots()) if (k == g.key) { set = &(p.*g.set); break; }
        if (set) { SoundUse u; if (soundUseFrom(rest, u) && !u.empty()) set->sounds.push_back(u); }
        else if (k == "scan_pitch") { std::istringstream r(rest); r >> p.scanPitch; }
        else if (k == "low_health_at") { std::istringstream r(rest); r >> p.lowHealthAt >> p.lowHealthEvery; }
        else if (k == "roll_pitch") { std::istringstream r(rest); r >> p.rollPitch; }
        else if (k == "visor_loop_volume") { std::istringstream r(rest); r >> p.visorLoopVolume; }
        else if (k == "low_health_fade") { std::istringstream r(rest); r >> p.lowHealthFade >> p.lowHealthQuiet; }
        else if (k == "power_down_fall") { std::istringstream r(rest); r >> p.powerDownFall; }
        else if (k == "spawn_music") soundUseFrom(rest, p.spawnMusic);
        else if (k == "spawn_waits") { std::istringstream r(rest); int w = 1; r >> w; p.spawnWaits = w != 0; }
        else if (k == "muffle_hz") { std::istringstream r(rest); r >> p.muffleHz; }
        else if (k == "every") { std::istringstream r(rest); r >> p.stepEvery; }
        else if (k == "landing") { std::istringstream r(rest); r >> p.landQuiet >> p.landLoud; }
    }
    return true;
}

} // namespace mc
