#pragma once
// Sounds (WAV), the player's sounds, and timelines (an animation, sounds and the moment the shot leaves, laid out in time).
// Plain C++, tested on Linux; the app plays them with XAudio2.
#include <cstdint>
#include <string>
#include <vector>

namespace mc {

// a WAV file, read into floats (-1..1), channels interleaved
struct WavData { int channels = 0, rate = 0; std::vector<float> samples; float seconds() const { return channels && rate ? (float)samples.size() / channels / rate : 0.f; } };
bool readWav(const std::vector<uint8_t>& bytes, WavData& out, std::string& err);   // PCM 8 / 16 / 24 / 32 bit or 32-bit float, any rate, mono or more
std::vector<uint8_t> wavBytes(const WavData& w);                                     // 16-bit PCM (for tests and tools)

// one use of a sound: which file (in the project's sounds folder), how loud, pitch (and a random spread), and a cut of it
struct SoundUse {
    std::string file;
    float volume = 1, pitch = 1, pitchVar = 0.05f;      // pitchVar: random up / down by this much each time (steps don't sound robotic)
    float trimStart = 0, length = 0;                    // seconds into the file to start, how long (0: to the end)
    bool empty() const { return file.empty(); }
};
float randomPitch(const SoundUse& s, uint32_t& seed);   // pitch with the random spread

// sounds placed on a timeline
struct SoundClip { SoundUse sound; float at = 0; };     // at: seconds after the timeline starts
struct Timeline {
    float animSpeed = 1;                                // the animation plays this much faster (2: twice as fast)
    float shotAt = 0;                                   // seconds: when the shot leaves (fire / charged / missile)
    std::vector<SoundClip> sounds;
    // how long it runs (the animation at its speed, the last sound, the shot)
    float length(float animLength, const std::vector<float>& soundLengths) const;
};
// plays a timeline: tells when each sound starts and when the shot leaves
struct TimelinePlay {
    const Timeline* tl = nullptr; double t = -1; std::vector<char> started; bool shotDone = false;
    void start(const Timeline& timeline) { tl = &timeline; t = 0; started.assign(timeline.sounds.size(), 0); shotDone = false; }
    bool running() const { return tl && t >= 0; }
    // advances; fills which sounds start now and whether the shot leaves now; stops after `until` seconds
    void step(double dt, std::vector<int>& soundsNow, bool& shotNow, double until);
};

// several sounds for one thing: each time one of them, picked at random (never the same one twice in a row)
struct SoundSet {
    std::vector<SoundUse> sounds; mutable int last = -1;
    bool empty() const { for (const SoundUse& s : sounds) if (!s.empty()) return false; return true; }
    const SoundUse* pick(uint32_t& seed) const;      // a random one, never the same twice running
};

// the player's own sounds
struct PlayerSounds {
    SoundSet step, jump, land, crumble;                 // the hero's steps, jumping, landing; a breakable block breaking
    float stepEvery = 1.7f;                             // blocks walked per step sound
    float landQuiet = 4, landLoud = 20;                 // a landing plays from this falling speed on (landLoud: older files, not used)
    float landVolume(float fallSpeed) const;            // 0 below landQuiet, else 1 (always the same volume)
    // the game's own sounds while playing: the menus, pickups, doors, water
    SoundSet menuOpen, menuClose;                       // the pause menu
    SoundSet uiHover, uiClick, uiBack;                  // in a menu: picking something, using it, going back
    SoundSet pickHealth, message, hurt, death;          // health picked up, a message, getting hurt, dying
    SoundSet shrineRest, shrineFound;                   // resting at a shrine (its burst of light), the first time there
    SoundSet lumenGlow, lumenTaken;                     // a fallen enemy turning into light, its light reaching the hero
    SoundSet waterIn, waterOut, underwater;             // water: jumping in, climbing out, a loop while your head is under
    float cabinHz = 1500;                               // in a mech's cockpit: what is outside comes through the hull, muffled down to this (menus, music and the system's voice stay clear; 20000: not at all)
    float stepPan = 0.6f;                               // in a mech's cockpit: how far his left and right steps come from their side (0: both from the middle .. 1)
    float muffleHz = 700;                               // under water every sound (but menus and music) is muffled down to this (Hz; 20000: not at all)
    bool rooms = true; float roomReverb = 1, roomEcho = 1, roomDark = 1;   // echo and reverb from the world (roomsound.h): how much of the ringing, the echoes, the dark zones' own
    SoundSet doorOpen, doorClose, doorLocked, chestOpen, leverPull, itemTaken;   // (a chest opening, a lever, something picked up)
                                                        // doors (each door can have its own open / close): opening, closing, won't open
    // the screens (the Screens window): each screen's own sounds; an empty one: every menu's (uiHover / uiClick / uiBack)
    SoundSet titleMove, titleConfirm, titleBack, titleBurn;                  // the title screen (titleBurn: New Game burning the screen away)
    SoundSet pauseMove, pauseConfirm, pauseBack;                             // the pause menu (it opening and closing: menuOpen / menuClose)
    SoundSet optionsOpen, optionsClose, optionsMove, optionsConfirm, optionsBack;   // Options (from the title or the pause menu)
    SoundSet talkLetter, talkNext, talkChoose;                               // talking: a letter appearing, text confirm (next), choice confirm
    SoundSet hudPrompt, hudLowHealth;                                        // the HUD: a prompt appearing, health getting low (and pickHealth, message, hurt, death)
};
// the Screens window's pages
enum ScreenPage { ScreenTitle, ScreenPause, ScreenOptions, ScreenHud, ScreenEveryMenu, ScreenDialogue, SCREEN_PAGES };
float muffleTarget(const PlayerSounds& p, bool under, bool cabin);   // what the game's sounds are muffled down to now (Hz)
const char* screenPageName(int page);
// the sound a screen plays: its own, else every menu's (`every` may be null: no fallback)
const SoundSet& screenSound(const PlayerSounds& p, SoundSet PlayerSounds::* own, SoundSet PlayerSounds::* every);
// the game's own sounds (above): their keys in the file, for the editor and saving
struct GameSoundSlot { const char* key; const char* label; SoundSet PlayerSounds::* set; const char* group; int screen = -1; };   // screen: its page in the Screens window (ScreenPage; -1: the Audio window's)
const std::vector<GameSoundSlot>& gameSoundSlots();
bool savePlayerSounds(const std::string& path, const PlayerSounds& p);
bool loadPlayerSounds(const std::string& path, PlayerSounds& p);
std::string soundUseText(const SoundUse& s);            // one line (for saving with other things)
bool soundUseFrom(const std::string& text, SoundUse& s);

} // namespace mc
