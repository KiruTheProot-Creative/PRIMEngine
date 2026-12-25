// Facing tests: a chunk's triangles sorted by side (facing.h) - nothing lost, and nothing left out that could show, also in the wind.
// facing_test --measure : how much is left to draw in a big forest (counts and processor time; slow)
#include "../src/world/mesher.h"
#include "../src/world/lod.h"
#include "../src/world/smooth.h"
#include "../src/world/terrain.h"
#include "../src/world/visibility.h"
#include "../src/game/forest.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <unordered_map>
#include <unordered_set>
using namespace mc;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } else { printf("ok:   " __VA_ARGS__); printf("\n"); } } while (0)

struct P { double x, y, z; };
// block.hlsl's sway(), the same sums
static P swayed(const Vtx& v, P o, double t, double wind) {
    P w{ o.x + v.x, o.y + v.y, o.z + v.z }; const double kind = std::floor(v.layer / 16384.f); if (kind < 0.5 || kind > 2.5) return w;
    const double k = (kind > 1.5 ? 0.09 * (1 - v.v) : 0.035) * wind;
    return { w.x + k * (std::sin(t * 1.9 + w.x * 0.6 + w.z * 0.3) + 0.4 * std::sin(t * 3.7 + w.z * 1.3)), w.y + k * 0.35 * std::sin(t * 2.3 + w.x * 0.9 + w.y),
             w.z + k * (std::sin(t * 1.6 + w.z * 0.6 - w.x * 0.2) + 0.4 * std::sin(t * 4.1 + w.x * 1.1)) };
}
static bool facesEye(P a, P b, P c, P e) {
    P u{ b.x - a.x, b.y - a.y, b.z - a.z }, v{ c.x - a.x, c.y - a.y, c.z - a.z }, d{ e.x - a.x, e.y - a.y, e.z - a.z };
    return (u.y * v.z - u.z * v.y) * d.x + (u.z * v.x - u.x * v.z) * d.y + (u.x * v.y - u.y * v.x) * d.z > 0;
}
using Tri = std::array<std::array<char, sizeof(Vtx)>, 3>;
static std::vector<Tri> trisOf(const MeshData& m, size_t n) {
    std::vector<Tri> r; for (size_t i = 0; i + 2 < n; i += 3) { Tri t; for (int k = 0; k < 3; k++) std::memcpy(t[k].data(), &m.v[m.i[i + k]], sizeof(Vtx)); r.push_back(t); }
    std::sort(r.begin(), r.end()); return r;
}
struct Tally { long long tris = 0, sent = 0, missed = 0, wrong = 0, views = 0, two = 0; };
static void tryMesh(const MeshData& before, double size, P origin, std::mt19937& rng, Tally& T, bool& same, int eyes) {
    if (before.i.empty()) return;
    MeshData m = before; FaceSort s; sortByFacing(m, s);
    if (!s.on || s.all() != before.i.size() || trisOf(m, s.all()) != trisOf(before, before.i.size())) same = false;
    std::uniform_real_distribution<double> U(0, 1);
    for (int e = 0; e < eyes; e++) {
        const double far = e % 3 == 0 ? size * 1.5 : e % 3 == 1 ? 60 : 260, wind = e % 2 ? 0 : 0.5 + 2 * U(rng), t = U(rng) * 500;
        P eye{ size / 2 + (U(rng) - 0.5) * 2 * far, size / 2 + (U(rng) - 0.5) * far * (e % 4 == 0 ? 0.1 : 1), size / 2 + (U(rng) - 0.5) * 2 * far };
        const float ef[3] = { (float)eye.x, (float)eye.y, (float)eye.z }; FaceRange r[2]; const int n = facingRanges(s, facingSides(s, ef, (float)size, (float)wind), r);
        { FaceRange o[6]; const int k = leftOutRanges(s, facingSides(s, ef, (float)size, (float)wind), o); uint32_t sum = 0, sent = 0; for (int q = 0; q < k; q++) sum += o[q].count; for (int q = 0; q < n; q++) sent += r[q].count; if (sum + sent < s.all()) same = false; }
        std::vector<char> in(m.i.size() / 3, 0); for (int k = 0; k < n; k++) for (uint32_t q = r[k].first / 3; q < (r[k].first + r[k].count) / 3; q++) in[q]++;
        P we{ eye.x + origin.x, eye.y + origin.y, eye.z + origin.z }; T.views++; T.two += n == 2;
        // each triangle once is enough: look a triangle up by its corners (what is drawn twice would be wrong too)
        std::vector<std::array<uint32_t, 4>> shown; for (size_t q = 0; q < in.size(); q++) if (in[q]) { T.sent++; T.wrong += in[q] > 1; shown.push_back({ m.i[q * 3], m.i[q * 3 + 1], m.i[q * 3 + 2], 0 }); }
        std::sort(shown.begin(), shown.end()); for (size_t q = 1; q < shown.size(); q++) T.wrong += shown[q] == shown[q - 1];
        for (uint32_t q = 0; q < s.all() / 3; q++) {
            T.tris++; std::array<uint32_t, 4> key{ m.i[q * 3], m.i[q * 3 + 1], m.i[q * 3 + 2], 0 }; if (std::binary_search(shown.begin(), shown.end(), key)) continue;
            if (facesEye(swayed(m.v[key[0]], origin, t, wind), swayed(m.v[key[1]], origin, t, wind), swayed(m.v[key[2]], origin, t, wind), we)) T.missed++;
        }
    }
}
static void grow(World& w, int R, uint32_t seed) {   // the land, its forest
    ForestSettings f = builtinForests()[0]; f.radius = 16; std::vector<Edit> all;
    for (int z = -R; z < R; z += 28) for (int x = -R; x < R; x += 28) {
        int y = 90; while (y > -40 && (w.get(x, y, z) == AIR || w.get(x, y, z) == UNKNOWN)) y--;
        auto e = forestEdits(w, f, planForest(w, f, { x, y, z }, seed + (uint32_t)(x * 31 + z))); for (auto& q : e) w.set(q.x, q.y, q.z, q.after); }
}
static void land(World& w, int r, int v) {
    w.gen.kind = Generator::Terrain; w.gen.terrain = std::make_shared<TerrainGen>(terrainPreset("Overgrown"), w.reg);
    for (int y = -v; y <= v; y++) for (int z = -r; z <= r; z++) for (int x = -r; x <= r; x++) w.loadChunk({ x, y, z });
    grow(w, r * CS, 7);
}

int main(int argc, char** argv) {
    BlockRegistry reg; registerBuiltinBlocks(reg); std::mt19937 rng(5);
    {   // where a view looks from: straight, moved, mirrored; the sun's view: nowhere
        const float px = 1.3f, py = 2.1f, zn = 0.05f, zf = 900, A = zf / (zf - zn), B = -zn * zf / (zf - zn); const float ex = 3, ey = -7, ez = 11;
        const float m[16] = { px, 0, 0, 0, 0, py, 0, 0, 0, 0, A, 1, -ex * px, -ey * py, -ez * A + B, -ez }; float e[3];
        CHECK(eyeOf(m, e) && std::fabs(e[0] - ex) + std::fabs(e[1] - ey) + std::fabs(e[2] - ez) < 1e-3, "the eye of a view: %.3f %.3f %.3f", e[0], e[1], e[2]);
        float mir[16]; std::memcpy(mir, m, sizeof m); const float w = 4;   // (mirrored in y = 4 first: y' = 8 - y)
        for (int k = 0; k < 4; k++) { mir[4 + k] = -m[4 + k]; mir[12 + k] = m[12 + k] + 2 * w * m[4 + k]; }
        CHECK(eyeOf(mir, e) && std::fabs(e[1] - (2 * w - ey)) < 1e-3 && std::fabs(e[0] - ex) < 1e-3, "a mirror's view: the mirrored eye");
        const float sun[16] = { 0.1f, 0, 0, 0, 0, 0.1f, 0, 0, 0, 0, 0.01f, 0, 0, 0, 0, 1 }; CHECK(!eyeOf(sun, e), "the sun's view has no eye");
    }
    World w(reg); const bool measure = argc > 1 && !std::strcmp(argv[1], "--measure"); const int R = measure ? 16 : 4, V = measure ? 5 : 2; land(w, R, V);
    if (!measure) {
        {   // a corner with everything in it: shapes, water, plants, lamps
            int n = 0; for (int id = 1; id < 400 && n < 60; id++) if (reg.has((BlockId)id) && reg.get((BlockId)id).render != Render::Air) { w.set(-20 + (n % 8) * 2, 60 + n / 32 * 2, 4 + (n / 8 % 4) * 2, (BlockId)id); n++; } }
        Tally O, C, L, S; bool same = true;
        for (auto& kv : w.chunks) { if (std::abs(kv.first.x) >= R || std::abs(kv.first.z) >= R) continue; MeshInput in; if (!gatherInput(w, kv.first, in)) continue; ChunkMesh m; buildMesh(reg, in, m);
            P o{ kv.first.x * 16.0, kv.first.y * 16.0, kv.first.z * 16.0 }; tryMesh(m.opaque, CS, o, rng, O, same, 6); tryMesh(m.cutout, CS, o, rng, C, same, 18); }
        CHECK(same, "sorting keeps every triangle, each once in the part that draws everything");
        CHECK(O.missed == 0 && O.wrong == 0 && O.tris > 100000, "solid blocks: no triangle that could show is left out, none drawn twice (%lld looked at, %.0f %% sent)", O.tris, 100.0 * O.sent / O.tris);
        CHECK(C.missed == 0 && C.wrong == 0 && C.tris > 100000, "leaves and plants, still and in any wind: the same (%lld looked at, %lld missed, %.0f %% sent)", C.tris, C.missed, 100.0 * C.sent / C.tris);
        CHECK(O.sent < O.tris * 7 / 10 && C.sent < C.tris * 7 / 10, "and well under all of them are sent");
        std::unordered_map<I3, LodSummary, I3Hash> sums;
        for (auto& kv : w.chunks) sums[kv.first] = lodSummarize(reg, *kv.second);
        for (int k = 1; k <= 3; k++) for (int gy = -1; gy <= 0; gy++) for (int gz = -1; gz <= 0; gz++) for (int gx = -1; gx <= 0; gx++) {   // the far copies too
            std::vector<uint16_t> cells, fill; lodGroupCells(reg, k, { gx, gy, gz }, [&](I3 c) -> const LodSummary* { static const LodSummary air; auto it = sums.find(c); return it == sums.end() ? &air : &it->second; }, cells, &fill);
            MeshData m; if (lodMesh(reg, k, cells, m, &fill)) tryMesh(m, CS << k, { gx * 16.0 * (1 << k), gy * 16.0 * (1 << k), gz * 16.0 * (1 << k) }, rng, L, same, 40); }
        CHECK(same && L.missed == 0 && L.wrong == 0 && L.tris > 10000, "far copies: the same (%lld looked at, %.0f %% sent)", L.tris, 100.0 * L.sent / L.tris);
        for (const char* n : { "grass", "dirt", "stone" }) { BlockDef d = reg.get(reg.find(n)); d.smooth = true; reg.put(reg.find(n), d); }
        for (auto& kv : w.chunks) { if (std::abs(kv.first.x) >= 2 || std::abs(kv.first.z) >= 2) continue; MeshInput in; if (!gatherInput(w, kv.first, in)) continue; ChunkMesh m; buildMesh(reg, in, m); tryMesh(m.opaque, CS, { kv.first.x * 16.0, kv.first.y * 16.0, kv.first.z * 16.0 }, rng, S, same, 12); }
        CHECK(same && S.missed == 0 && S.wrong == 0 && S.tris > 10000, "smooth ground: the same (%lld looked at, %.0f %% sent)", S.tris, 100.0 * S.sent / S.tris);
    } else {
        struct G { I3 c; FaceSort o, l; uint32_t nO, nC; uint16_t see; }; std::vector<G> g; double build = 0, sort = 0; size_t verts = 0, idx = 0, most = 0;
        auto now = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
        std::unordered_map<I3, uint16_t, I3Hash> see;
        for (auto& kv : w.chunks) { MeshInput in; if (!gatherInput(w, kv.first, in)) continue; ChunkMesh m; double t0 = now(); buildMesh(reg, in, m); double t1 = now(); G q; q.c = kv.first; q.nO = (uint32_t)m.opaque.i.size(); q.nC = (uint32_t)m.cutout.i.size();
            verts += m.opaque.v.size() + m.cutout.v.size(); idx += m.opaque.i.size() + m.cutout.i.size(); most = std::max({ most, m.opaque.v.size(), m.cutout.v.size() }); double t2 = now(); sortByFacing(m.opaque, q.o); sortByFacing(m.cutout, q.l); sort += now() - t2; build += t1 - t0; see[q.c] = m.see; if (q.nO || q.nC) g.push_back(q); }
        printf("chunks with something in them %zu, corners %zu (%.0f MB), indices %zu (%.0f MB as 32 bit), biggest mesh %zu corners\n", g.size(), verts, verts * 48 / 1048576.0, idx, idx * 4 / 1048576.0, most);
        printf("building a chunk %.3f ms, sorting it %.3f ms (both on the workers)\n", build / w.chunks.size(), sort / w.chunks.size());
        int gy = 90; while (gy > -40 && w.get(0, gy, 0) == AIR) gy--; double tO = 0, tC = 0, sO = 0, sC = 0, d0 = 0, d1 = 0, cull = 0;
        for (double eyeH : { 1.7, 30.0 }) { tO = tC = sO = sC = d0 = d1 = cull = 0; for (int dir = 0; dir < 8; dir++) {
            const double yaw = dir * 0.785398 + 0.2; const V3 e{ 0.5, gy + 1 + eyeH, 0.5 }; const double sy = std::sin(yaw), cy = std::cos(yaw), tx = 1.0, ty = 0.5625;   // (90 degrees wide, 16:9)
            auto inView = [&](I3 c) { double cx = (c.x + 0.5) * CS - e.x, cY = (c.y + 0.5) * CS - e.y, cz = (c.z + 0.5) * CS - e.z, z = cx * sy + cz * cy, x = cx * cy - cz * sy; const double r = 13.9; return z > -r && std::fabs(x) < z * tx + r * 1.42 && std::fabs(cY) < z * ty + r * 1.15; };
            std::vector<I3> vis; visibleChunks(chunkOf((int)std::floor(e.x), (int)std::floor(e.y), (int)std::floor(e.z)), R, V, [&](I3 c) { auto it = see.find(c); return it == see.end() ? (uint16_t)SEE_ALL : it->second; }, inView, vis);
            std::unordered_set<I3, I3Hash> on(vis.begin(), vis.end()); double t0 = now();
            for (auto& q : g) { if (!on.count(q.c)) continue; const float o[3] = { (float)(e.x - q.c.x * 16.0), (float)(e.y - q.c.y * 16.0), (float)(e.z - q.c.z * 16.0) }; FaceRange r[2];
                if (q.nO) { tO += q.nO / 3; d0++; int n = facingRanges(q.o, facingSides(q.o, o, CS, 0.8f), r); for (int k = 0; k < n; k++) { sO += r[k].count / 3; d1++; } }
                if (q.nC) { tC += q.nC / 3; d0++; int n = facingRanges(q.l, facingSides(q.l, o, CS, 0.8f), r); for (int k = 0; k < n; k++) { sC += r[k].count / 3; d1++; } } }
            cull += now() - t0; }
            printf("eye %.1f above the ground, average of 8 directions: solid %.0f -> %.0f triangles (%.0f %% fewer), leaves and plants %.0f -> %.0f (%.0f %% fewer), all %.0f %% fewer; draws %.0f -> %.0f; %.3f ms\n", eyeH, tO / 8, sO / 8, 100 - 100 * sO / tO, tC / 8, sC / 8, 100 - 100 * sC / tC, 100 - 100 * (sO + sC) / (tO + tC), d0 / 8, d1 / 8, cull / 8); }
    }
    printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails); return fails ? 1 : 0;
}
