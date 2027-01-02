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

const SoundUse* SoundSet::pick(uint32_t& seed) const {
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
const std::vector<GameSoundSlot>& gameSoundSlots() {
    static const std::vector<GameSoundSlot> v = {
        { "title_move", "Moving between buttons", &PlayerSounds::titleMove, "Menus", ScreenTitle }, { "title_confirm", "Choosing one", &PlayerSounds::titleConfirm, "Menus", ScreenTitle },
        { "title_back", "Going back (Esc)", &PlayerSounds::titleBack, "Menus", ScreenTitle }, { "title_burn", "New Game: the screen burns away", &PlayerSounds::titleBurn, "Menus", ScreenTitle },
        { "menu_open", "Opens", &PlayerSounds::menuOpen, "Menus", ScreenPause }, { "menu_close", "Closes", &PlayerSounds::menuClose, "Menus", ScreenPause },
        { "pause_move", "Moving between buttons", &PlayerSounds::pauseMove, "Menus", ScreenPause }, { "pause_confirm", "Choosing one", &PlayerSounds::pauseConfirm, "Menus", ScreenPause },
        { "pause_back", "Going back (Esc)", &PlayerSounds::pauseBack, "Menus", ScreenPause },
        { "options_open", "Opens", &PlayerSounds::optionsOpen, "Menus", ScreenOptions }, { "options_close", "Closes", &PlayerSounds::optionsClose, "Menus", ScreenOptions },
        { "options_move", "Moving between settings or tabs", &PlayerSounds::optionsMove, "Menus", ScreenOptions }, { "options_confirm", "Changing a setting, applying", &PlayerSounds::optionsConfirm, "Menus", ScreenOptions },
        { "options_back", "Going back (Esc)", &PlayerSounds::optionsBack, "Menus", ScreenOptions },
        { "hud_prompt", "A prompt appears (a finisher, a lift)", &PlayerSounds::hudPrompt, "HUD", ScreenHud }, { "hud_low_health", "Health gets low (under a quarter)", &PlayerSounds::hudLowHealth, "HUD", ScreenHud },
        { "shrine_rest", "Resting at a shrine", &PlayerSounds::shrineRest, "HUD", ScreenHud }, { "shrine_found", "Shrine discovered", &PlayerSounds::shrineFound, "HUD", ScreenHud },
        { "pick_health", "Health picked up", &PlayerSounds::pickHealth, "HUD", ScreenHud }, { "message", "A message", &PlayerSounds::message, "HUD", ScreenHud },
        { "hurt", "Getting hurt", &PlayerSounds::hurt, "HUD", ScreenHud }, { "death", "Dying", &PlayerSounds::death, "HUD", ScreenHud },
        { "ui_hover", "Moving between buttons", &PlayerSounds::uiHover, "Menus", ScreenEveryMenu }, { "ui_click", "Choosing one", &PlayerSounds::uiClick, "Menus", ScreenEveryMenu },
        { "ui_back", "Going back", &PlayerSounds::uiBack, "Menus", ScreenEveryMenu },
        { "talk_letter", "Every letter as it appears", &PlayerSounds::talkLetter, "Dialogue", ScreenDialogue }, { "talk_next", "Text confirm (next)", &PlayerSounds::talkNext, "Dialogue", ScreenDialogue },
        { "talk_choose", "Choice confirm (an answer picked)", &PlayerSounds::talkChoose, "Dialogue", ScreenDialogue },
        { "door_open", "A door opens", &PlayerSounds::doorOpen, "Doors" }, { "door_close", "A door closes", &PlayerSounds::doorClose, "Doors" },
        { "door_locked", "It won't open (locked, no key)", &PlayerSounds::doorLocked, "Doors" },
        { "chest_open", "A chest opens (none: as a door)", &PlayerSounds::chestOpen, "Doors" }, { "lever_pull", "A lever is pulled (none: as a door)", &PlayerSounds::leverPull, "Doors" },
        { "item_taken", "Something picked up or found in a chest", &PlayerSounds::itemTaken, "Doors" },
        { "lumen_glow", "A fallen enemy turns into light", &PlayerSounds::lumenGlow, "Enemies" }, { "lumen_taken", "Its light reaches the hero (Lumen)", &PlayerSounds::lumenTaken, "Enemies" },
        { "water_in", "Into the water", &PlayerSounds::waterIn, "Water" }, { "water_out", "Out of the water", &PlayerSounds::waterOut, "Water" },
        { "underwater", "Under water (a loop)", &PlayerSounds::underwater, "Water" },
    };
    return v;
}
float muffleTarget(const PlayerSounds& p, bool under, bool cabin) {   // (both: the darker one)
    float hz = 20000; if (under) hz = std::min(hz, p.muffleHz); if (cabin) hz = std::min(hz, p.cabinHz); return std::clamp(hz, 100.f, 20000.f);
}
const char* screenPageName(int page) {
    static const char* n[SCREEN_PAGES] = { "Title screen", "Pause menu", "Options", "HUD", "Every menu", "Dialogue" };
    return page >= 0 && page < SCREEN_PAGES ? n[page] : "";
}
const SoundSet& screenSound(const PlayerSounds& p, SoundSet PlayerSounds::* own, SoundSet PlayerSounds::* every) {
    const SoundSet& o = p.*own; return o.empty() && every ? p.*every : o;
}
bool savePlayerSounds(const std::string& path, const PlayerSounds& p) {
    SafeOut f(path); if (!f) return false;
    f << "sounds 1";
    auto put = [&](const char* k, const SoundSet& s) { for (const SoundUse& u : s.sounds) if (!u.empty()) f << "\n" << k << " " << soundUseText(u); };   // one line per sound
    put("step", p.step); put("jump", p.jump); put("land", p.land); put("crumble", p.crumble);
    for (const GameSoundSlot& g : gameSoundSlots()) put(g.key, p.*g.set);
    f << "\nmuffle_hz " << p.muffleHz << "\ncabin_hz " << p.cabinHz << "\nstep_pan " << p.stepPan << "\nrooms " << (p.rooms ? 1 : 0) << " " << p.roomReverb << " " << p.roomEcho << " " << p.roomDark << "\nevery " << p.stepEvery << "\nlanding " << p.landQuiet << " " << p.landLoud << "\n";
    return f.done();
}
bool loadPlayerSounds(const std::string& path, PlayerSounds& p) {   // (lines for the Metroid sounds in older files are skipped)
    VIn f(path); if (!f) return false;
    p = PlayerSounds{}; std::string line;
    while (std::getline(f, line)) {
        std::istringstream l(line); std::string k; l >> k; std::string rest; std::getline(l, rest);
        SoundSet* set = k == "step" ? &p.step : k == "jump" ? &p.jump : k == "land" ? &p.land : k == "crumble" ? &p.crumble : nullptr;
        if (!set) for (const GameSoundSlot& g : gameSoundSlots()) if (k == g.key) { set = &(p.*g.set); break; }
        if (set) { SoundUse u; if (soundUseFrom(rest, u) && !u.empty()) set->sounds.push_back(u); }
        else if (k == "rooms") { std::istringstream r(rest); int on = 1; r >> on >> p.roomReverb >> p.roomEcho >> p.roomDark; p.rooms = on != 0; }
        else if (k == "muffle_hz") { std::istringstream r(rest); r >> p.muffleHz; }
        else if (k == "cabin_hz") { std::istringstream r(rest); r >> p.cabinHz; }
        else if (k == "step_pan") { std::istringstream r(rest); r >> p.stepPan; }
        else if (k == "every") { std::istringstream r(rest); r >> p.stepEvery; }
        else if (k == "landing") { std::istringstream r(rest); r >> p.landQuiet >> p.landLoud; }
    }
    return true;
}

} // namespace mc
