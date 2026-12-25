#include "lumenlight.h"
#include <algorithm>
#include <cmath>

namespace mc {

int LumenLight::count() const { return std::min(260, 50 + std::max(0, lumen) * 2); }

void LumenLight::fill(const std::vector<V3>& from, V3 mid, uint32_t seed) {
    uint32_t r = seed * 2654435761u | 1; auto rnd = [&] { r = r * 1664525u + 1013904223u; return (r >> 8) / 16777216.0; };
    const int n = count(); motes.assign((size_t)n, LumenMote{});
    for (int i = 0; i < n; i++) {
        LumenMote& m = motes[i]; m.pos = from.empty() ? mid + V3{ rnd() - 0.5, rnd() - 0.5, rnd() - 0.5 } * 0.5 : from[std::min(from.size() - 1, (size_t)(rnd() * from.size()))];
        V3 out = m.pos - mid; out.y = 0; const double l = std::max(0.05, length(out));
        m.vel = out * (0.35 / l) + V3{ rnd() - 0.5, 0.5 + rnd() * 0.9, rnd() - 0.5 }; m.born = GLOW + MELT * (i + rnd()) / n; m.size = (float)(0.6 + 0.8 * rnd() * rnd()); m.wait = (float)(0.3 + 0.5 * rnd());
    }
}

int LumenLight::step(double dt, V3 hero) {
    if (!on) { waited += dt; return 0; }
    const double t0 = t; t += dt; int e = 0; if (t0 < GLOW && t >= GLOW) e |= Melt;
    int left = 0, first = 0;
    for (LumenMote& m : motes) {
        if (m.taken) { first++; continue; }
        left++; if (t < m.born) continue;
        const double d = std::min(dt, t - m.born); m.age += d;
        if (m.age <= m.wait) { m.vel = m.vel * std::exp(-1.6 * d); m.pos = m.pos + m.vel * d; continue; }   // (rising off him, slower and slower)
        const V3 to = hero - m.pos; const double away = length(to), a = m.age - m.wait, fast = 1.5 + 13 * a + 6 * a * a;   // (drawn to him, faster and faster: nobody outruns it)
        if (away <= fast * d + 0.3 || a > 5) { m.taken = true; left--; if (!first++ && !paid) e |= Arrive; continue; }
        m.vel = m.vel + (to * (fast / away) - m.vel) * (1 - std::exp(-(3 + 9 * a) * d)); m.pos = m.pos + m.vel * d;
        if (length(hero - m.pos) < 0.3) { m.taken = true; left--; if (!first++ && !paid) e |= Arrive; }
    }
    if (e & Arrive) paid = true;
    if (!left && !(e & Melt) && t > GLOW + MELT) e |= Over;
    return e;
}

float LumenLight::body() const {
    if (!on) return 0; if (t < GLOW) { const double k = t / GLOW; return (float)(k * k * (3 - 2 * k)); }
    return (float)std::min(2.0, 1 + (t - GLOW) / MELT);
}
float LumenLight::bright() const {
    if (!on) return 0; if (t < GLOW) return body(); if (motes.empty()) return 0;
    int left = 0; for (const LumenMote& m : motes) left += !m.taken; return (float)left / motes.size();
}
V3 LumenLight::middle(V3 body) const {
    V3 s{ 0, 0, 0 }; double w = 0; for (const LumenMote& m : motes) { if (m.taken) continue; s = s + (t < m.born ? body : m.pos); w++; } return w > 0 ? s * (1 / w) : body;
}

}
