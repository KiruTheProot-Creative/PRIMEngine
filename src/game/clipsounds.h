// clipsounds.h : sounds that belong to an animation's frames (Lorey's clip_sounds / movement_sounds files): a foot comes down on frame 9, a blade
// swishes on frame 0 of its strike. Read from JSON; a listener watches which clips play and says what sounds now. Plain C++, tested on Linux.
#pragma once
#include "heroanim.h"
#include "sound.h"
#include <map>
#include <string>
#include <vector>

namespace mc {

struct ClipMark {   // one sound on a clip
    float frame = 0; std::string set; float volume = 1, pitch = 1, chance = 1;
    bool ground = false;          // the set's name goes on with the ground he stands on ("step" -> "step_rock")
};
struct ClipSoundKind { SoundSet sounds; std::string group; bool positional = false, loop = false; };   // group: weapons, movement, enemies
struct ClipSounds {
    float fps = 24;
    std::map<std::string, ClipSoundKind> sets;
    std::map<std::string, std::vector<ClipMark>> clips, finishers;     // finishers: by the hero's clip
    std::map<std::string, std::string> events, playerSlots, skeletonSlots, grounds;   // what happens -> a set; grounds: a surface's name -> the ground's
    std::map<std::string, std::map<std::string, std::vector<std::string>>> enemySlots;   // by model: what happens -> its sets (several: all of them at once)
    std::string groundIfNone = "rock";
    bool empty() const { return sets.empty(); }
    bool read(const std::string& json, std::string* err = nullptr);    // adds a file to what is here (a set or a clip in both: the later one)
    std::string groundOf(const std::string& surface) const;            // "" (no surface) and unknown ones get the nearest there is
    const ClipSoundKind* find(const std::string& set) const { auto i = sets.find(set); return i == sets.end() ? nullptr : &i->second; }
    const ClipSoundKind* event(const std::string& what) const { auto i = events.find(what); return i == events.end() ? nullptr : find(i->second); }
    std::vector<std::string> files() const;                            // every sound file it names
};
bool looksLikeClipSounds(const std::string& fileName);                 // a .json with "sounds" in its name

struct ClipNow { std::string clip; float t = 0, length = 0; bool loop = false; float weight = 1; bool stride = false; };   // a clip playing; stride: one of the walking ones
// what of him is playing (after heroPose): his strides and their shares, the one-off clip, the ledge, swimming
std::vector<ClipNow> heroPlaying(const MeshModel& m, const HeroClips& c, const HeroState& s);

struct ClipListener {   // remembers where each clip was; tells what sounds now
    std::map<std::string, float> was; float sinceStep = 9;
    void clear() { was.clear(); sinceStep = 9; }
    // of several strides blended, only the strongest one's steps
    void step(const ClipSounds& c, const std::vector<ClipNow>& now, float dt, std::vector<const ClipMark*>& out);
};
// what a clip (or a finisher) sounds between two moments (seconds): marks after `from`, up to `to`
std::vector<ClipMark> clipMarksFrom(const struct Json& list);   // a clip's sounds as the files have them
void clipMarks(const std::vector<ClipMark>& marks, float fps, float from, float to, std::vector<const ClipMark*>& out);

}
