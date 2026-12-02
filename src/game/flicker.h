#pragma once
// Flickering lamp blocks: single lamp blocks marked in the editor (the Flicker tool) flicker - their light and their glow. Plain C++ (tested on Linux).
#include <array>
#include <cstdint>
#include <map>
#include <string>

namespace mc {

enum class LampFlicker { Faulty, Candle, Dying, Strobe, Pulse, COUNT };   // a bad tube (on, with stutters), a flame, nearly gone (sputtering up now and then), an alarm strobe, slow breathing
struct FlickerMark { LampFlicker style = LampFlicker::Faulty; float speed = 1, low = 0.08f; };   // low: how dark it gets (0 off .. 1 never darker)
struct FlickerMarks {
    std::map<std::array<int, 3>, FlickerMark> marks;
    const FlickerMark* at(int x, int y, int z) const { auto it = marks.find({ x, y, z }); return it == marks.end() ? nullptr : &it->second; }
};
const char* lampFlickerName(LampFlicker f);
float lampFlicker(const FlickerMark& m, double time, uint32_t seed);   // how bright now (low .. 1)
bool saveFlickers(const std::string& path, const FlickerMarks& f);
bool loadFlickers(const std::string& path, FlickerMarks& f);

} // namespace mc
