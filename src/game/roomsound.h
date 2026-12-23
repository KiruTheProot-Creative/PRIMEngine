// roomsound.h : echo and reverb worked out from the world. Rays from the listener's ears feel out the place around him (how far the walls are,
// what they are made of, how much of it is open sky); that gives how long it rings, how loud, and which far walls throw an echo back.
// RoomReverb makes the sound: 8 delay lines feeding each other, and separate echoes. Plain C++, tested on Linux; the app runs it in XAudio2.
#pragma once
#include "../world/world.h"
#include <string>
#include <vector>

namespace mc {

struct RoomSoundSet {   // the project's settings
    bool on = true; float reverb = 1, echo = 1, dark = 1;   // how much (0..2): the ringing, the echoes, what the dark zones add
};
struct RoomSound {   // how a place sounds
    float t60 = 0.3f;             // seconds until the ringing has died away (60 dB down)
    float wet = 0;                // how loud the ringing is, next to the sound itself
    float bright = 0.6f;          // 0 dull .. 1 bright: how long the highs last
    float pre = 0.01f;            // seconds until the first of it comes back
    struct Echo { float delay = 0, gain = 0, pan = 0; } echo[3];   // pan: -1 left .. 1 right
    float again = 0;              // each echo comes back again, this much quieter
};

double soundSwallowed(const std::string& surface);   // how much of a sound this surface keeps (0..1): stone little, leaves and snow a lot
double soundBright(const std::string& surface);      // how well the highs come back from it (0..1)

struct RoomView {   // what the rays found (for the settings window)
    float open = 1;               // how much of it is open (0 shut in .. 1 nothing around)
    float path = 0;               // blocks between one wall and the next, on average
    float keeps = 0;              // how much the walls swallow
    std::string mostly;           // the surface most of them hit
    float echoFrom = 0;           // blocks to the wall of the loudest echo (0: none)
};
class RoomProbe {   // feels out the place a few rays a frame
public:
    static const int RAYS = 96;
    void look(const World& w, V3 ears, int rays);        // the next few (all of them the first time, or after a jump to somewhere else)
    RoomSound sound(V3 right) const;                     // right: the listener's right (where the echoes come from)
    RoomView view() const;
    void clear() { rays_.clear(); next_ = 0; }
private:
    struct Ray { bool out = true; float first = 0, path = 0, keep = 1, bright = 0.5f, facing = 0; bool wall = false; int hits = 0; V3 dir{ 0, 0, 0 }; std::string surface; };
    std::vector<Ray> rays_; int next_ = 0; V3 last_{ 0, 0, 0 };
    Ray cast(const World& w, V3 from, V3 dir) const;
};
// a dark zone's own ring and a slow, dull echo on top (in: 0 outside .. 1 inside, deep: 0 its side .. 1 its deepest)
RoomSound darkRoom(RoomSound s, float in, float deep, float amount);
RoomSound roomMix(const RoomSound& s, const RoomSoundSet& set);   // with the project's settings
std::string roomWords(const RoomSound& s, const RoomView& v);      // "a stone hall, rings for 2.4 s, an echo from 24 blocks away"

class RoomReverb {   // the sound itself: stereo in, only what the room adds out
public:
    void start(float rate);
    void aim(const RoomSound& s) { want_ = s; }          // glides there
    void run(const float* in, float* out, int frames);   // interleaved left, right (in may be null: silence)
    void clear();
private:
    static const int LINES = 8;
    float rate_ = 48000; RoomSound want_, now_; bool started_ = false;
    std::vector<float> line_[LINES]; int at_[LINES] = {}; float low_[LINES] = {};
    std::vector<float> pre_; int preAt_ = 0; std::vector<float> ap_[2]; int apAt_[2] = {};
    std::vector<float> echoL_, echoR_; int echoAt_ = 0;
    struct Head { float delay = 0, next = 0, fade = 1, gain = 0, pan = 0, lowL = 0, lowR = 0; } head_[3];
};

}
