// replay.h : a recorded play session (like Source's demo files) - played back as a benchmark: the same route, the same actions, the
// game running for real around it (enemies, water, weather, loading). Each frame: Samus's exact place and view (so playing it back never
// drifts) and which keys and mouse buttons were held; plus the key presses and wheel turns between frames (beams, visors, the ball, the map).
// Plain C++, tested on Linux.
#pragma once
#include "../core/math.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace mc {

struct ReplayFrame {
    float t = 0;                                // seconds since the start
    V3 feet{ 0, 0, 0 }, vel{ 0, 0, 0 };
    float yaw = 0, pitch = 0;
    uint8_t ball = 0;                           // rolled up
    std::array<uint64_t, 4> keys{};             // which of the 256 keys / mouse buttons were held (Windows key codes)
    bool held(int vk) const { return vk > 0 && vk < 256 && ((keys[(size_t)vk >> 6] >> (vk & 63)) & 1); }
    void hold(int vk) { if (vk > 0 && vk < 256) keys[(size_t)vk >> 6] |= 1ull << (vk & 63); }
};
struct ReplayEvent { uint32_t frame = 0; uint8_t kind = 0; int32_t value = 0; uint8_t repeat = 0; };   // kind 0: a key pressed (value: its code), 1: the wheel (value: how far)

struct Replay {
    std::string world;                          // which world it was played in
    std::string build;                          // the engine build that recorded it
    std::string when;                           // the date and time it was recorded
    float hour = 12;                            // the time of day it started at
    int weather = -1; float wetness = 0, puddles = 0;   // the weather it started with (kept as it was while recording and playing back)
    std::vector<ReplayFrame> frames;
    std::vector<ReplayEvent> events;
    float length() const { return frames.empty() ? 0.f : frames.back().t; }
    // the frame at or just before t (playing back: from `hint` on - it only moves forward)
    size_t frameAt(float t, size_t hint = 0) const;
    // where Samus is at t: between the two frames around it
    void poseAt(float t, size_t i, V3& feet, float& yaw, float& pitch) const;
};

bool saveReplay(const std::string& path, const Replay& r);
bool loadReplay(const std::string& path, Replay& r);

} // namespace mc
