#include "flicker.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace mc {

const char* lampFlickerName(LampFlicker f) {
    static const char* n[] = { "Faulty (on, with stutters)", "Candle (a soft wobble)", "Dying (dark, sputtering up)", "Strobe (an alarm)", "Pulse (slow breathing)" };
    int i = (int)f; return i >= 0 && i < (int)LampFlicker::COUNT ? n[i] : "?";
}
float lampFlicker(const FlickerMark& m, double time, uint32_t seed) {
    double t = time * std::max(0.05f, m.speed) + (seed % 1000) * 0.731, x = 1;
    auto hash = [](double v) { double s = std::sin(v * 12.9898) * 43758.5453; return s - std::floor(s); };   // (a steady random value for each step)
    switch (m.style) {
    case LampFlicker::Faulty: {   // mostly on; now and then a burst of fast stutters
        double k = std::sin(t * 1.3) + std::sin(t * 3.1 + 2) + std::sin(t * 7.7 + 4);
        if (k > 1.5) { double step = std::floor(t * 24); x = hash(step + seed) < 0.55 ? 0 : 0.7; }
        else if (k > 1.25) x = 0.85;
        break; }
    case LampFlicker::Candle: x = std::clamp(0.78 + 0.12 * std::sin(t * 11.3) + 0.07 * std::sin(t * 23.7 + 1.3) + 0.05 * std::sin(t * 41.1), 0.0, 1.0); break;
    case LampFlicker::Dying: {   // dark; flickers up a moment, falls back
        double k = std::sin(t * 0.9) + std::sin(t * 2.3 + 1) + std::sin(t * 5.3 + 3);
        x = k > 1.7 ? (hash(std::floor(t * 18) + seed) < 0.6 ? 0.9 : 0.3) : 0.05 * hash(std::floor(t * 8) + seed);
        break; }
    case LampFlicker::Strobe: x = std::fmod(t * 3, 1.0) < 0.5 ? 1 : 0; break;
    case LampFlicker::Pulse: x = 0.5 + 0.5 * std::sin(t * 2.2); break;
    default: break;
    }
    float low = std::clamp(m.low, 0.f, 1.f);
    return low + (1 - low) * (float)std::clamp(x, 0.0, 1.0);
}
bool saveFlickers(const std::string& path, const FlickerMarks& f) {
    std::ofstream o(path); if (!o) return false;
    o << "# flickering lamp blocks: x y z style speed low\n";
    for (const auto& kv : f.marks) o << kv.first[0] << " " << kv.first[1] << " " << kv.first[2] << " " << (int)kv.second.style << " " << kv.second.speed << " " << kv.second.low << "\n";
    return (bool)o;
}
bool loadFlickers(const std::string& path, FlickerMarks& f) {
    f.marks.clear(); VIn in(path); if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream l(line); int x, y, z, st = 0; FlickerMark m;
        if (!(l >> x >> y >> z >> st >> m.speed >> m.low)) continue;
        m.style = (LampFlicker)std::clamp(st, 0, (int)LampFlicker::COUNT - 1); m.speed = std::clamp(m.speed, 0.05f, 10.f); m.low = std::clamp(m.low, 0.f, 1.f);
        f.marks[{ x, y, z }] = m;
    }
    return true;
}

} // namespace mc
