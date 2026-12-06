#include "replay.h"
#include <cmath>
#include <cstring>
#include <fstream>

namespace mc {

size_t Replay::frameAt(float t, size_t hint) const {
    if (frames.empty()) return 0;
    size_t i = std::min(hint, frames.size() - 1);
    if (frames[i].t > t) i = 0;
    while (i + 1 < frames.size() && frames[i + 1].t <= t) i++;
    return i;
}

void Replay::poseAt(float t, size_t i, V3& feet, float& yaw, float& pitch) const {
    if (frames.empty()) return;
    const ReplayFrame& a = frames[std::min(i, frames.size() - 1)];
    feet = a.feet; yaw = a.yaw; pitch = a.pitch;
    if (i + 1 >= frames.size()) return;
    const ReplayFrame& b = frames[i + 1];
    float span = b.t - a.t; if (span <= 1e-6f) return;
    double u = std::min(1.0, std::max(0.0, (double)(t - a.t) / span));
    feet = a.feet + (b.feet - a.feet) * u;
    double dy = b.yaw - a.yaw; while (dy > 3.14159265358979) dy -= 2 * 3.14159265358979; while (dy < -3.14159265358979) dy += 2 * 3.14159265358979;   // (the short way round)
    yaw = (float)(a.yaw + dy * u); pitch = (float)(a.pitch + (b.pitch - a.pitch) * u);
}

namespace {
template <class T> void put(std::ofstream& f, const T& v) { f.write((const char*)&v, sizeof v); }
template <class T> bool get(std::ifstream& f, T& v) { return (bool)f.read((char*)&v, sizeof v); }
void putS(std::ofstream& f, const std::string& s) { uint32_t n = (uint32_t)s.size(); put(f, n); f.write(s.data(), n); }
bool getS(std::ifstream& f, std::string& s) { uint32_t n; if (!get(f, n) || n > 4096) return false; s.resize(n); return (bool)f.read(&s[0], n); }
}

bool saveReplay(const std::string& path, const Replay& r) {
    std::ofstream f(path, std::ios::binary); if (!f) return false;
    f.write("PRR1", 4);
    putS(f, r.world); putS(f, r.build); putS(f, r.when);
    put(f, r.hour); put(f, r.weather); put(f, r.wetness); put(f, r.puddles);
    uint32_t nf = (uint32_t)r.frames.size(), ne = (uint32_t)r.events.size(); put(f, nf); put(f, ne);
    for (const ReplayFrame& fr : r.frames) {
        put(f, fr.t); put(f, fr.feet.x); put(f, fr.feet.y); put(f, fr.feet.z); put(f, (float)fr.vel.x); put(f, (float)fr.vel.y); put(f, (float)fr.vel.z);
        put(f, fr.yaw); put(f, fr.pitch); put(f, fr.ball); for (uint64_t k : fr.keys) put(f, k);
    }
    for (const ReplayEvent& e : r.events) { put(f, e.frame); put(f, e.kind); put(f, e.value); put(f, e.repeat); }
    return (bool)f;
}

bool loadReplay(const std::string& path, Replay& r) {
    std::ifstream f(path, std::ios::binary); if (!f) return false;
    char magic[4]; if (!f.read(magic, 4) || std::memcmp(magic, "PRR1", 4) != 0) return false;
    Replay o;
    if (!getS(f, o.world) || !getS(f, o.build) || !getS(f, o.when)) return false;
    if (!get(f, o.hour) || !get(f, o.weather) || !get(f, o.wetness) || !get(f, o.puddles)) return false;
    uint32_t nf, ne; if (!get(f, nf) || !get(f, ne) || nf > 10000000 || ne > 10000000) return false;
    o.frames.resize(nf);
    for (ReplayFrame& fr : o.frames) {
        float vx, vy, vz;
        if (!get(f, fr.t) || !get(f, fr.feet.x) || !get(f, fr.feet.y) || !get(f, fr.feet.z) || !get(f, vx) || !get(f, vy) || !get(f, vz) || !get(f, fr.yaw) || !get(f, fr.pitch) || !get(f, fr.ball)) return false;
        fr.vel = { vx, vy, vz }; for (uint64_t& k : fr.keys) if (!get(f, k)) return false;
    }
    o.events.resize(ne);
    for (ReplayEvent& e : o.events) if (!get(f, e.frame) || !get(f, e.kind) || !get(f, e.value) || !get(f, e.repeat)) return false;
    r = std::move(o); return true;
}

} // namespace mc
