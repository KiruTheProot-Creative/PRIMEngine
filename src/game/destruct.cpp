#include "destruct.h"
#include <algorithm>
#include <cmath>

namespace mc {

void Destruct::gone(World& w, I3 b, bool fell, std::vector<Broke>& out) { const BlockId was = w.get(b.x, b.y, b.z); if (was == AIR) return; out.push_back({ b, was, fell }); hurt.erase(b); w.set(b.x, b.y, b.z, AIR); check.push_back(b); }

void Destruct::hit(World& w, V3 at, I3 b, float power, float splash, std::vector<Broke>& out) {
    auto take = [&](I3 q, float p) { const BlockId id = w.get(q.x, q.y, q.z); if (id == AIR || p <= 0) return; const BlockDef& d = w.reg.get(id); if (d.breaks <= 0) return; float& h = hurt[q]; h += p; if (h >= d.breaks - 1e-4f) gone(w, q, false, out); };
    take(b, power); if (splash <= 0.01f) return; const int r = (int)std::ceil(splash);
    for (int x = -r; x <= r; x++) for (int y = -r; y <= r; y++) for (int z = -r; z <= r; z++) {
        const I3 q{ b.x + x, b.y + y, b.z + z }; if (!x && !y && !z) continue; const double l = length(V3{ q.x + 0.5, q.y + 0.5, q.z + 0.5 } - at); if (l >= splash + 0.5) continue;
        const float k = (float)std::clamp(1 - (l - 0.5) / splash, 0.0, 1.0); take(q, power * k * k); }
}
void Destruct::smash(World& w, V3 lo, V3 hi, std::vector<Broke>& out) {
    for (int y = (int)std::floor(lo.y); y <= (int)std::floor(hi.y); y++) for (int x = (int)std::floor(lo.x); x <= (int)std::floor(hi.x); x++) for (int z = (int)std::floor(lo.z); z <= (int)std::floor(hi.z); z++) {
        const BlockId id = w.get(x, y, z); if (id != AIR && w.reg.get(id).flimsy) gone(w, { x, y, z }, false, out); }
}
// from every block beside a hole: everything that hangs together with it. It stands when it reaches a block that can't break, land that isn't
// loaded, or is simply too big to fall. Soft things (leaves, branches) also hold on over an edge, hard ones only face to face
int Destruct::look(World& w) {
    if (check.empty()) return 0; int seen = 0; std::unordered_set<I3, I3Hash> safe; const std::vector<I3> from = std::move(check); check.clear();
    auto stands = [&](const BlockDef& d) { return d.solid && !d.liquid && d.breaks <= 0; };
    for (const I3& hole : from) for (int f = 0; f < 18; f++) {
        static const int N[18][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 1, 1, 0 }, { 1, -1, 0 }, { -1, 1, 0 }, { -1, -1, 0 }, { 1, 0, 1 }, { 1, 0, -1 }, { -1, 0, 1 }, { -1, 0, -1 }, { 0, 1, 1 }, { 0, 1, -1 }, { 0, -1, 1 }, { 0, -1, -1 } };
        const I3 s{ hole.x + N[f][0], hole.y + N[f][1], hole.z + N[f][2] }; if (safe.count(s) || loose.count(s)) continue; const BlockId id = w.get(s.x, s.y, s.z); if (id == AIR) continue; const BlockDef& d0 = w.reg.get(id); if (d0.breaks <= 0 || d0.liquid) continue; if (f >= 6 && !d0.flimsy) continue;
        std::vector<I3> piece{ s }; std::unordered_set<I3, I3Hash> in{ s }; bool held = false;
        for (size_t i = 0; i < piece.size() && !held; i++) { const I3 c = piece[i]; const bool soft = w.reg.get(w.get(c.x, c.y, c.z)).flimsy;
            for (int k = 0; k < (soft ? 18 : 6) && !held; k++) { const I3 n{ c.x + N[k][0], c.y + N[k][1], c.z + N[k][2] }; if (in.count(n)) continue; if (safe.count(n) || !w.loaded(n.x, n.y, n.z)) { held = true; break; }
                const BlockId v = w.get(n.x, n.y, n.z); if (v == AIR) continue; const BlockDef& d = w.reg.get(v); if (d.liquid) continue; if (k >= 6 && !d.flimsy) continue; if (stands(d)) { held = true; break; } if (d.breaks <= 0) continue;   // (a plant holds nothing)
                in.insert(n); piece.push_back(n); if ((int)piece.size() > most) held = true; } }
        seen += (int)piece.size(); if (held) { safe.insert(in.begin(), in.end()); continue; }
        for (const I3& q : piece) if (loose.insert(q).second) falling.push_back({ q, 0, true }); }
    return seen;
}
void Destruct::drop(World& w, int count, std::vector<Broke>& out) {
    while (count-- > 0 && !falling.empty()) { const I3 q = falling.front().at; falling.pop_front(); loose.erase(q); const size_t n = check.size(); gone(w, q, true, out); check.resize(std::min(check.size(), n)); }   // (the whole piece is known already: no need to look again)
    if (falling.empty()) loose.clear();
}

} // namespace mc
