#include "map.h"
#include "../world/smooth.h"
#include <climits>
#include <tuple>
#include <unordered_map>
#include "../core/vfs.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace mc {

static int localIndex(int x, int y, int z) { return (floorMod(y, CS) * CS + floorMod(z, CS)) * CS + floorMod(x, CS); }

bool SeenMap::seen(int x, int y, int z) const {
    auto it = chunks.find(chunkOf(x, y, z)); if (it == chunks.end()) return false;
    int i = localIndex(x, y, z); return (it->second.bits[i >> 6] >> (i & 63)) & 1;
}
bool SeenMap::mine(int x, int y, int z) const {
    auto it = chunks.find(chunkOf(x, y, z)); if (it == chunks.end()) return false;
    int i = localIndex(x, y, z); return (it->second.mine[i >> 6] >> (i & 63)) & 1;
}
bool SeenMap::mark(int x, int y, int z, double now, bool own) {
    I3 c = chunkOf(x, y, z); ChunkBits& b = chunks[c];
    int i = localIndex(x, y, z); uint64_t bit = 1ull << (i & 63); bool changed = false;
    if (!(b.bits[i >> 6] & bit)) { b.bits[i >> 6] |= bit; b.count++; total++; changed = true; }
    if (own && !(b.mine[i >> 6] & bit)) { b.mine[i >> 6] |= bit; b.mineCount++; mineTotal++; changed = true; }
    if (changed) { b.changed = now; dirty.insert(c); }   // (faces belong to the seen block's own chunk: only it needs new panels)
    return changed;
}

static bool mappable(const World& w, int x, int y, int z) {   // a block that shows on the map (solid, and "Show on map": trees and leaves aren't - looking goes through them)
    BlockId v = w.get(x, y, z); if (v == AIR) return false; const BlockDef& d = w.reg.get(v); return d.solid && shownOnMap(d);
}
static bool openAt(const World& w, int x, int y, int z) {      // air (or water, or a block not on the map - the ground under a tree) next to a block: its face shows
    if (!w.loaded(x, y, z)) return false;
    return !mappable(w, x, y, z);
}

// walks block by block along a ray (Amanatides & Woo) to the first block that shows on the map; false if none in range
static bool firstSolid(const World& w, V3 o, V3 d, double range, int& hx, int& hy, int& hz, int& nx, int& ny, int& nz) {
    int x = (int)std::floor(o.x), y = (int)std::floor(o.y), z = (int)std::floor(o.z);
    int sx = d.x > 0 ? 1 : -1, sy = d.y > 0 ? 1 : -1, sz = d.z > 0 ? 1 : -1;
    auto first = [](double p, double dd, int c) { if (std::fabs(dd) < 1e-12) return 1e30; double edge = dd > 0 ? c + 1 - p : p - c; return edge / std::fabs(dd); };
    double tx = first(o.x, d.x, x), ty = first(o.y, d.y, y), tz = first(o.z, d.z, z);
    double dx = std::fabs(d.x) < 1e-12 ? 1e30 : 1 / std::fabs(d.x), dy = std::fabs(d.y) < 1e-12 ? 1e30 : 1 / std::fabs(d.y), dz = std::fabs(d.z) < 1e-12 ? 1e30 : 1 / std::fabs(d.z);
    nx = ny = nz = 0;
    range = w.sightBlocked(o, d, range);   // a shut door: the look stops there
    for (int steps = 0; steps < 1024; steps++) {
        double t;
        if (tx < ty && tx < tz) { x += sx; t = tx; tx += dx; nx = -sx; ny = nz = 0; }
        else if (ty < tz) { y += sy; t = ty; ty += dy; ny = -sy; nx = nz = 0; }
        else { z += sz; t = tz; tz += dz; nz = -sz; nx = ny = 0; }
        if (t > range) return false;
        if (!w.loaded(x, y, z)) return false;
        if (mappable(w, x, y, z)) { hx = x; hy = y; hz = z; return true; }
    }
    return false;
}

int mapSight(const World& w, SeenMap& m, V3 eye, V3 fwd, double coneCos, double range, int rays, uint32_t& seq, double now, bool own, uint32_t dirs) {
    // the directions: a golden-angle spiral of N points over the sphere (even), visited with a step that is coprime to N - each call carries on
    // where the last stopped, so a cone's rays are new ones every frame and in ~N/rays calls every direction in it has been tried
    const uint32_t N = std::max(64u, dirs), STEP = ((uint32_t)(N * 0.3819660113) | 1u);   // (odd: coprime with a power of two - every direction in turn)
    seq %= N;
    double fl = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z); V3 f = fl > 1e-9 ? fwd * (1.0 / fl) : V3{ 0, 0, 1 };
    int cast = 0, added = 0;
    for (uint32_t tries = 0; tries < N && cast < rays; tries++) {
        uint32_t k = seq; seq = (seq + STEP) % N;
        double y = 1 - 2 * (k + 0.5) / N, r = std::sqrt(std::max(0.0, 1 - y * y)), a = k * 2.39996322972865332;
        V3 d{ std::cos(a) * r, y, std::sin(a) * r };
        if (coneCos > -1 && d.x * f.x + d.y * f.y + d.z * f.z < coneCos) continue;
        cast++;
        int hx, hy, hz, nx, ny, nz;
        if (firstSolid(w, eye, d, range, hx, hy, hz, nx, ny, nz) && m.mark(hx, hy, hz, now, own)) added++;
    }
    return added;
}

int mapChunk(const World& w, SeenMap& m, I3 cp, double now, bool own) {
    if (!w.chunk(cp)) return 0;
    int added = 0; const int bx = cp.x * CS, by = cp.y * CS, bz = cp.z * CS;
    for (int y = by; y < by + CS; y++) for (int z = bz; z < bz + CS; z++) for (int x = bx; x < bx + CS; x++) {
        if (!mappable(w, x, y, z)) continue;
        if (!(openAt(w, x + 1, y, z) || openAt(w, x - 1, y, z) || openAt(w, x, y + 1, z) || openAt(w, x, y - 1, z) || openAt(w, x, y, z + 1) || openAt(w, x, y, z - 1))) continue;   // (buried: no face shows)
        if (m.mark(x, y, z, now, own)) added++;
    }
    return added;
}

int mapPulseStep(const World& w, SeenMap& m, MapPulse& p, V3 eye, double now, int cap) {
    p.started = false;
    if (now - p.t0 >= p.every || now < p.t0) { p.eye = eye; p.t0 = now; p.done = 0; p.started = true; }   // (a new pulse from where Samus is now)
    double f = std::min(1.0, std::max(0.0, (now - p.t0) / std::max(1e-3, p.duration())));
    int want = (int)std::ceil(p.rays * f), n = std::min(cap, want - p.done);
    if (n <= 0) return 0;
    mapSight(w, m, p.eye, { 0, 0, 1 }, -1, p.reach, n, p.seq, now, true, 65536);
    p.done += n; return n;
}

bool canSee(const World& w, V3 eye, V3 target, double range) {
    V3 d = target - eye; double len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (len > range) return false; if (len < 1e-6) return true;
    int hx, hy, hz, nx, ny, nz; V3 dir = d * (1.0 / len);
    if (w.sightBlocked(eye, dir, len - 0.3, &target) < len - 0.3) return false;   // another shut door in the way (not the one looked at)
    if (!firstSolid(w, eye, dir, len - 0.3, hx, hy, hz, nx, ny, nz)) return true;   // (stops just short of the target itself)
    return false;
}



// ---- the hologram's surfaces: every seen face, smooth ground with its corners moved as the game draws it; lines only where the surface bends
MapSurface mapSurface(const World& w, const SeenMap& m, I3 cp) {
    MapSurface out;
    auto it = m.chunks.find(cp); if (it == m.chunks.end() || it->second.count == 0) return out;
    const SeenMap::ChunkBits& cb = it->second; out.born = (float)cb.changed;
    const int P = 3, N = CS + 2 * P;   // the chunk and 3 blocks around it, read once (the corners look 2 blocks out, a neighbour's corners 3)
    const int bx = cp.x * CS, by = cp.y * CS, bz = cp.z * CS;
    std::vector<uint8_t> cls((size_t)N * N * N), shown((size_t)N * N * N), loaded((size_t)N * N * N);
    {
        I3 lastC{ INT_MIN, 0, 0 }; const Chunk* ch = nullptr;
        for (int y = 0; y < N; y++) for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
            int wx = bx + x - P, wy = by + y - P, wz = bz + z - P; I3 c = chunkOf(wx, wy, wz);
            if (!(c == lastC)) { lastC = c; ch = w.chunk(c); }
            size_t i = ((size_t)y * N + z) * N + x;
            if (!ch) { cls[i] = (uint8_t)SC_FIXED; shown[i] = 0; loaded[i] = 0; continue; }
            BlockId v = ch->get(floorMod(wx, CS), floorMod(wy, CS), floorMod(wz, CS));
            cls[i] = (uint8_t)smoothClass(w.reg, v); loaded[i] = 1;
            shown[i] = v != AIR && w.reg.get(v).solid && shownOnMap(w.reg.get(v));
        }
    }
    auto idx = [&](int x, int y, int z) -> int { int lx = x - bx + P, ly = y - by + P, lz = z - bz + P; if (lx < 0 || ly < 0 || lz < 0 || lx >= N || ly >= N || lz >= N) return -1; return (ly * N + lz) * N + lx; };
    auto isShown = [&](int x, int y, int z) { int i = idx(x, y, z); return i >= 0 ? shown[i] != 0 : mappable(w, x, y, z); };
    auto isOpen = [&](int x, int y, int z) { int i = idx(x, y, z); return i >= 0 ? (loaded[i] && !shown[i]) : openAt(w, x, y, z); };
    auto clsAt = [&](int x, int y, int z) -> uint8_t { int i = idx(x, y, z); return i >= 0 ? cls[i] : (uint8_t)SC_FIXED; };
    const bool smoothOn = w.reg.smoothUsed;
    std::unordered_map<int64_t, V3> cornerCache;
    auto corner = [&](int x, int y, int z) -> V3 {   // a lattice corner, moved like the game's smooth ground moves it
        V3 p{ (double)x, (double)y, (double)z }; if (!smoothOn) return p;
        int64_t key = ((int64_t)(x - bx + 8) << 40) | ((int64_t)(y - by + 8) << 20) | (int64_t)(z - bz + 8);
        auto c = cornerCache.find(key); if (c != cornerCache.end()) return c->second;
        float off[3], n[3]; if (smoothCorner(clsAt, x, y, z, off, n)) p = p + V3{ off[0], off[1], off[2] };
        cornerCache.emplace(key, p); return p;
    };
    static const int D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    auto faceCorners = [&](int x, int y, int z, int f, V3 c[4]) {   // (0,0) (1,0) (1,1) (0,1) over the face's two other axes
        int ax = f / 2, ua = ax == 0 ? 2 : 0, va = ax == 1 ? 2 : 1;
        for (int k = 0; k < 4; k++) {
            int u = (k == 1 || k == 2), v = (k >= 2); int l[3] = { x, y, z };
            l[ax] += D[f][ax] > 0 ? 1 : 0; l[ua] += u; l[va] += v;
            c[k] = corner(l[0], l[1], l[2]);
        }
    };
    auto faceNormal = [&](const V3 c[4], int f) { V3 n = cross(c[2] - c[0], c[3] - c[1]); double l = std::sqrt(dot(n, n)); n = l > 1e-9 ? n * (1.0 / l) : V3{ (double)D[f][0], (double)D[f][1], (double)D[f][2] };
        if (n.x * D[f][0] + n.y * D[f][1] + n.z * D[f][2] < 0) n = n * -1.0; return n; };
    auto dirFace = [](int a, int s) { return a * 2 + (s > 0 ? 0 : 1); };
    for (int ly = 0; ly < CS; ly++) for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
        int li = (ly * CS + lz) * CS + lx; if (!((cb.bits[li >> 6] >> (li & 63)) & 1)) continue;
        const bool mine = (cb.mine[li >> 6] >> (li & 63)) & 1;
        int x = bx + lx, y = by + ly, z = bz + lz;
        if (!isShown(x, y, z)) continue;
        for (int f = 0; f < 6; f++) {
            if (!isOpen(x + D[f][0], y + D[f][1], z + D[f][2])) continue;
            V3 c[4]; faceCorners(x, y, z, f, c); V3 n = faceNormal(c, f);
            for (int t = 0; t < 2; t++) {
                MapTri tr; const V3* q[3] = { &c[0], t ? &c[2] : &c[1], t ? &c[3] : &c[2] };
                V3 tn = cross(*q[1] - *q[0], *q[2] - *q[0]); bool flip = dot(tn, n) < 0;
                for (int k = 0; k < 3; k++) { const V3& p = *q[flip ? (k == 1 ? 2 : k == 2 ? 1 : 0) : k]; tr.p[k][0] = (float)p.x; tr.p[k][1] = (float)p.y; tr.p[k][2] = (float)p.z; }
                tr.n[0] = (float)n.x; tr.n[1] = (float)n.y; tr.n[2] = (float)n.z; tr.mine = mine; out.tris.push_back(tr);
            }
            // its 4 edges: the face on the other side of each - flat on (no line), or bending away (a line when it bends more than ~60 degrees)
            int ax = f / 2, ua = ax == 0 ? 2 : 0, va = ax == 1 ? 2 : 1;
            const int edges[4][3] = { { 0, 3, -1 }, { 1, 2, 1 }, { 0, 1, -1 }, { 3, 2, 1 } };   // corner a, corner b, which way it leaves (u, u, v, v)
            for (int e = 0; e < 4; e++) {
                int ea = e < 2 ? ua : va, es = edges[e][2]; int E[3] = { 0, 0, 0 }; E[ea] = es;
                int nx = x, ny = y, nz = z, nf;
                if (isShown(x + D[f][0] + E[0], y + D[f][1] + E[1], z + D[f][2] + E[2])) { nx += D[f][0] + E[0]; ny += D[f][1] + E[1]; nz += D[f][2] + E[2]; nf = dirFace(ea, -es); }   // a wall rising beside it
                else if (isShown(x + E[0], y + E[1], z + E[2])) { nx += E[0]; ny += E[1]; nz += E[2]; nf = f; }                                                          // the same floor going on
                else nf = dirFace(ea, es);                                                                                                                                 // over its own edge, down its side
                if (!m.seen(nx, ny, nz)) continue;   // (what lies beyond hasn't been seen: no line - the map just ends there)
                if (std::make_tuple(nx, ny, nz, nf) < std::make_tuple(x, y, z, f)) continue;   // (each edge once: from the face that comes first)
                V3 c2[4]; faceCorners(nx, ny, nz, nf, c2); V3 n2 = faceNormal(c2, nf);
                if (dot(n, n2) > 0.5) continue;   // (flat, or a gentle bend: no line)
                MapLine ln; const V3& A = c[edges[e][0]]; const V3& B = c[edges[e][1]];
                ln.a[0] = (float)A.x; ln.a[1] = (float)A.y; ln.a[2] = (float)A.z; ln.b[0] = (float)B.x; ln.b[1] = (float)B.y; ln.b[2] = (float)B.z;
                ln.mine = mine || m.mine(nx, ny, nz); out.lines.push_back(ln);
            }
        }
    }
    return out;
}

std::vector<MapQuad> mapPanels(const World& w, const SeenMap& m, I3 cp) {
    std::vector<MapQuad> out;
    auto it = m.chunks.find(cp); if (it == m.chunks.end() || it->second.count == 0) return out;
    const SeenMap::ChunkBits& cb = it->second; float born = (float)cb.changed;
    int bx = cp.x * CS, by = cp.y * CS, bz = cp.z * CS;
    auto seenL = [&](int x, int y, int z) { int i = (y * CS + z) * CS + x; return !((cb.bits[i >> 6] >> (i & 63)) & 1) ? 0 : ((cb.mine[i >> 6] >> (i & 63)) & 1) ? 1 : 2; };   // 0 not, 1 yours, 2 downloaded
    static const int D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    for (int f = 0; f < 6; f++) {
        int ax = f / 2;                                   // the face's axis; u, v: the two others
        int ua = ax == 0 ? 2 : 0, va = ax == 1 ? 2 : 1;
        for (int layer = 0; layer < CS; layer++) {
            unsigned char mask[CS][CS] = {};
            for (int a = 0; a < CS; a++) for (int b = 0; b < CS; b++) {
                int l[3]; l[ax] = layer; l[ua] = a; l[va] = b;
                int sv = seenL(l[0], l[1], l[2]); if (!sv) continue;
                int x = bx + l[0], y = by + l[1], z = bz + l[2];
                mask[a][b] = openAt(w, x + D[f][0], y + D[f][1], z + D[f][2]) ? (unsigned char)sv : 0;
            }
            for (int a = 0; a < CS; a++) for (int b = 0; b < CS;) {   // greedy: grow along b, then along a (only over the same kind: yours / downloaded)
                unsigned char kind = mask[a][b];
                if (!kind) { b++; continue; }
                int bl = 1; while (b + bl < CS && mask[a][b + bl] == kind) bl++;
                int al = 1; bool ok = true;
                while (a + al < CS && ok) { for (int k = 0; k < bl; k++) if (mask[a + al][b + k] != kind) { ok = false; break; } if (ok) al++; }
                for (int i = 0; i < al; i++) for (int k = 0; k < bl; k++) mask[a + i][b + k] = 0;
                MapQuad q; double off = D[f][ax] > 0 ? 1 : 0;
                double c0[3], du[3] = { 0, 0, 0 }, dv[3] = { 0, 0, 0 };
                c0[ax] = (ax == 0 ? bx : ax == 1 ? by : bz) + layer + off; c0[ua] = (ua == 0 ? bx : ua == 1 ? by : bz) + a; c0[va] = (va == 0 ? bx : va == 1 ? by : bz) + b;
                du[ua] = al; dv[va] = bl;
                for (int k = 0; k < 3; k++) { q.p[0][k] = (float)c0[k]; q.p[1][k] = (float)(c0[k] + du[k]); q.p[2][k] = (float)(c0[k] + du[k] + dv[k]); q.p[3][k] = (float)(c0[k] + dv[k]); }   // (drawn from both sides)
                q.n[0] = (float)D[f][0]; q.n[1] = (float)D[f][1]; q.n[2] = (float)D[f][2]; q.w = (float)al; q.h = (float)bl; q.born = born; q.mine = kind == 1;
                out.push_back(q);
                b += bl;
            }
        }
    }
    return out;
}

bool saveSeenMap(const std::string& path, const SeenMap& m) {
    std::ofstream f(path, std::ios::binary); if (!f) return false;
    uint32_t magic = 0x32414D54, n = (uint32_t)m.chunks.size(); f.write((const char*)&magic, 4); f.write((const char*)&n, 4);   // version 2: yours and downloaded
    for (auto& kv : m.chunks) { int32_t c[3] = { kv.first.x, kv.first.y, kv.first.z }; f.write((const char*)c, 12); f.write((const char*)kv.second.bits, sizeof kv.second.bits); f.write((const char*)kv.second.mine, sizeof kv.second.mine); }
    uint32_t nd = (uint32_t)m.doors.size(); f.write((const char*)&nd, 4); for (uint32_t d : m.doors) f.write((const char*)&d, 4);
    return (bool)f;
}
bool loadSeenMap(const std::string& path, SeenMap& m) {
    VIn f(path, std::ios::binary); if (!f) return false;
    uint32_t magic = 0, n = 0; f.read((char*)&magic, 4); f.read((char*)&n, 4); if (magic != 0x50414D54 && magic != 0x32414D54) return false;
    bool v2 = magic == 0x32414D54;
    m.clear();
    for (uint32_t i = 0; i < n && f; i++) {
        int32_t c[3]; f.read((char*)c, 12); SeenMap::ChunkBits b; f.read((char*)b.bits, sizeof b.bits);
        if (v2) f.read((char*)b.mine, sizeof b.mine); else std::copy(std::begin(b.bits), std::end(b.bits), std::begin(b.mine));   // (old maps: all yours)
        if (!f) break;
        for (uint64_t v : b.bits) { while (v) { b.count++; v &= v - 1; } }
        for (uint64_t v : b.mine) { while (v) { b.mineCount++; v &= v - 1; } }
        m.total += b.count; m.mineTotal += b.mineCount; I3 k{ c[0], c[1], c[2] }; m.chunks[k] = b; m.dirty.insert(k);
    }
    uint32_t nd = 0; if (f.read((char*)&nd, 4)) for (uint32_t i = 0; i < nd; i++) { uint32_t d; if (f.read((char*)&d, 4)) m.doors.insert(d); }
    return true;
}

} // namespace mc
