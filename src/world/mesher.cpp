#include <atomic>
#include <climits>
#include "mesher.h"
#include "shapes.h"
#include "smooth.h"
#include "visibility.h"

namespace mc {

static std::atomic<int> gLampDrop{ 0 };
void setLampFillDrop(int levels) { gLampDrop = levels < 0 ? 0 : levels > 15 ? 15 : levels; }
int lampFillDrop() { return gLampDrop; }
void multiTileAt(const World& w, int x, int y, int z, BlockId b, const BlockDef& d, int face, int& col, int& row) {
    const FaceMulti& m = d.multi[face]; col = row = 0; if (!m.on()) return;
    int ua, us, va, vs; faceAxes(face, ua, us, va, vs); int p[3] = { x, y, z };
    if (d.multiWorld) { col = floorMod(us * p[ua], m.w); row = floorMod(vs * p[va], m.h); return; }
    // lined up with the group's corner: how many of the same block (same turn) come before it along the texture's u and v
    auto run = [&](int axis, int sgn) {
        int k = 0, q[3] = { x, y, z };
        while (k < World::MULTI_REACH) { q[axis] -= sgn; BlockId o = w.get(q[0], q[1], q[2]); if (typeOf(o) != typeOf(b) || rotOf(o) != rotOf(b)) break; k++; }
        return k;
    };
    col = run(ua, us) % m.w; row = run(va, vs) % m.h;
}
bool gatherInput(const World& w, I3 pos, MeshInput& out) {
    const Chunk* self = w.chunk(pos); if (!self) return false;
    out.pos = pos; out.blocks.assign(PAD * PAD * PAD, UNKNOWN); out.extra.clear(); out.multi.clear();
    for (int cy = -1; cy <= 1; cy++) for (int cz = -1; cz <= 1; cz++) for (int cx = -1; cx <= 1; cx++) {
        const Chunk* c = w.chunk({ pos.x + cx, pos.y + cy, pos.z + cz }); if (!c) continue;
        // the part of this neighbour that falls inside our padded box
        int x0 = cx < 0 ? CS - 1 : 0, x1 = cx > 0 ? 0 : CS - 1, y0 = cy < 0 ? CS - 1 : 0, y1 = cy > 0 ? 0 : CS - 1, z0 = cz < 0 ? CS - 1 : 0, z1 = cz > 0 ? 0 : CS - 1;
        for (int ly = y0; ly <= y1; ly++) for (int lz = z0; lz <= z1; lz++) for (int lx = x0; lx <= x1; lx++)
            out.blocks[padIdx(lx + cx * CS, ly + cy * CS, lz + cz * CS)] = c->get(lx, ly, lz);
        for (const auto& e : c->extra) {   // overlays turned by hand
            int lx = e.first % CS, lz = (e.first / CS) % CS, ly = e.first / (CS * CS);
            if (lx < x0 || lx > x1 || ly < y0 || ly > y1 || lz < z0 || lz > z1) continue;
            out.extra[padIdx(lx + cx * CS, ly + cy * CS, lz + cz * CS)] = e.second;
        }
    }
    out.smooth.clear();
    if (w.reg.smoothUsed) {   // smooth ground: its classes two blocks out (its corners read that far); none near: left empty
        bool any = false; std::vector<uint8_t> s((size_t)SPAD * SPAD * SPAD, SC_FIXED);
        I3 cc{ INT_MIN, INT_MIN, INT_MIN }; const Chunk* ch = nullptr;
        for (int y = -2; y <= CS + 1; y++) for (int z = -2; z <= CS + 1; z++) for (int x = -2; x <= CS + 1; x++) {
            int wx = pos.x * CS + x, wy = pos.y * CS + y, wz = pos.z * CS + z; I3 k = chunkOf(wx, wy, wz);
            if (k != cc) { cc = k; ch = w.chunk(k); }
            uint8_t c = (uint8_t)smoothClass(w.reg, ch ? ch->get(floorMod(wx, CS), floorMod(wy, CS), floorMod(wz, CS)) : SMOOTH_UNKNOWN);
            s[smooth2Idx(x, y, z)] = c; any = any || c == SC_SMOOTH;
        }
        if (any) out.smooth.swap(s);
    }
    for (int y = -1; y <= CS; y++) for (int z = -1; z <= CS; z++) for (int x = -1; x <= CS; x++) {   // pictures over several blocks: each face's tile
        BlockId b = out.blocks[padIdx(x, y, z)]; if (b == AIR || b == UNKNOWN) continue;
        const BlockDef& d = w.reg.get(b); if (!d.hasMulti()) continue;
        std::array<uint16_t, 6> t{}; int wx = pos.x * CS + x, wy = pos.y * CS + y, wz = pos.z * CS + z;
        for (int f = 0; f < 6; f++) { int col, row; multiTileAt(w, wx, wy, wz, b, d, f, col, row); t[f] = (uint16_t)(col | row << 8); }
        out.multi[padIdx(x, y, z)] = t;
    }
    out.lightSrc.clear(); out.lightColors.clear();
    if (w.emittersNear(pos)) {   // a lamp nearby: hand the mesh thread what it needs to spread the light
        out.lightSrc.assign((size_t)LPAD * LPAD * LPAD, 0);
        out.lightColors.push_back({ 0, 0, 0 });
        std::unordered_map<BlockId, uint8_t> slot;   // block type -> its colour entry
        auto colorOf = [&](BlockId t, const BlockDef& d) -> uint8_t {
            auto it = slot.find(t); if (it != slot.end()) return it->second;
            if (out.lightColors.size() >= 254) return 1;
            int lv[3]; d.lightLevels(lv);
            if (int drop = gLampDrop; drop > 0 && d.isReal() && !d.liquid) for (int& c : lv) c = c > drop ? c - drop : 0;   // (a real lamp: only a soft fill spreads)
            out.lightColors.push_back({ (uint8_t)lv[0], (uint8_t)lv[1], (uint8_t)lv[2] });
            return slot[t] = (uint8_t)(out.lightColors.size() - 1);
        };
        const BlockId lavaB = w.reg.liquidBlock(2);   // (blocks standing in lava glow like it)
        for (int cy = -1; cy <= 1; cy++) for (int cz = -1; cz <= 1; cz++) for (int cx = -1; cx <= 1; cx++) {
            const Chunk* c = w.chunk({ pos.x + cx, pos.y + cy, pos.z + cz });
            for (int ly = 0; ly < CS; ly++) for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
                uint8_t v = 255;   // not loaded: blocks light
                if (c) {
                    BlockId b = c->get(lx, ly, lz);
                    if (b != AIR) {
                        bool hot = soakOf(b) == 2 && lavaB && w.reg.get(lavaB).lightOf();
                        const BlockDef& d = hot ? w.reg.get(lavaB) : w.reg.get(b);
                        v = d.lightOf() ? colorOf(hot ? typeOf(lavaB) : typeOf(b), d) : (d.render == Render::Opaque && resolveShape(b, d) == Shapes::FULL) ? 255 : 0;
                    }
                    else v = 0;
                }
                out.lightSrc[lpadIdx(lx + cx * CS, ly + cy * CS, lz + cz * CS)] = v;
            }
        }
    }
    return true;
}

// what a neighbour covers on the side facing us (0 = nothing)
static const SideMask ALL = SideMask().set();
static const SideMask& coverOf(const BlockRegistry& reg, BlockId nb, int side) {
    static const SideMask NONE;
    const BlockDef& d = reg.get(nb); int s = resolveShape(nb, d);
    if (s == Shapes::FULL) return ALL;
    return Shapes::get().variant(s, rotOf(nb)).mask[side];
}
static bool isPlainCube(const BlockRegistry& reg, BlockId v) { return v != UNKNOWN && v != AIR && !reg.get(v).liquid && resolveShape(v, reg.get(v)) == Shapes::FULL; }

// spreads light from glowing blocks: each step away is one level darker, solid blocks stop it (Minecraft-style).
// Done once per colour channel, so a red and a blue lamp make purple where their light meets.
static void spreadLight(const std::vector<uint8_t>& src, const std::vector<std::array<uint8_t, 3>>& colors, int ch, std::vector<uint8_t>& L) {
    L.assign(src.size(), 0);
    std::vector<int> q; q.reserve(4096);
    for (size_t i = 0; i < src.size(); i++) if (src[i] > 0 && src[i] < 255) { uint8_t lv = colors[src[i] < colors.size() ? src[i] : 0][ch]; if (lv) { L[i] = lv; q.push_back((int)i); } }
    const int step[6] = { 1, -1, LPAD * LPAD, -LPAD * LPAD, LPAD, -LPAD };
    for (size_t h = 0; h < q.size(); h++) {
        int i = q[h], lv = L[i]; if (lv <= 1) continue;
        int x = i % LPAD, z = (i / LPAD) % LPAD, y = i / (LPAD * LPAD);
        for (int k = 0; k < 6; k++) {
            if ((k == 0 && x == LPAD - 1) || (k == 1 && x == 0) || (k == 2 && y == LPAD - 1) || (k == 3 && y == 0) || (k == 4 && z == LPAD - 1) || (k == 5 && z == 0)) continue;
            int j = i + step[k];
            if (src[j] == 255 || L[j] >= lv - 1) continue;
            L[j] = (uint8_t)(lv - 1); q.push_back(j);
        }
    }
}

void buildMesh(const BlockRegistry& reg, const MeshInput& in, ChunkMesh& out) {
    out.pos = in.pos; out.seq = in.seq; out.opaque = {}; out.cutout = {}; out.water = {}; out.grass.clear();
    std::vector<uint8_t> lightMap[3]; bool lit = !in.lightSrc.empty();
    if (lit) for (int c = 0; c < 3; c++) spreadLight(in.lightSrc, in.lightColors, c, lightMap[c]);
    auto lightAt = [&](int c, int x, int y, int z) { return lit ? (int)lightMap[c][lpadIdx(x, y, z)] : 0; };
    auto blocksLight = [&](int x, int y, int z) { return lit && in.lightSrc[lpadIdx(x, y, z)] == 255; };
    const auto& B = in.blocks;
    const Shapes& shapes = Shapes::get();
    auto at = [&](int x, int y, int z) { return B[padIdx(x, y, z)]; };
    auto occludes = [&](BlockId id) { return isPlainCube(reg, id) && reg.get(id).render == Render::Opaque; };   // corner shading
    {   // cave culling: which of the chunk's sides are joined by things you can see through
        std::vector<uint8_t> solid(CS3);
        for (int y = 0; y < CS; y++) for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) { BlockId id = at(x, y, z); solid[Chunk::idx(x, y, z)] = id != UNKNOWN && occludes(id); }
        out.see = chunkSeeMask(solid.data());
    }
    // is the part `need` of our side `f` hidden by the neighbour there?
    auto hidden = [&](BlockId self, const BlockDef& d, BlockId nb, int f, const SideMask& need) {
        if (nb == UNKNOWN) return true;
        if (nb == AIR) return false;
        const BlockDef& nd = reg.get(nb);
        bool coverType = nd.render == Render::Opaque || (typeOf(nb) == typeOf(self) && d.cullSame);
        if (!coverType || nd.render == Render::Air) return false;
        return (need & ~coverOf(reg, nb, f ^ 1)).none();   // f^1 = the opposite side
    };
    // smooth terrain (smooth.h): each padded block's class, filled at the first smooth block
    std::vector<uint8_t> smoothCls;   // (from the input's two-block ring when there is one; else from the padded blocks)
    auto clsAt = [&](int x, int y, int z) -> uint8_t {
        if (!in.smooth.empty()) return x < -2 || y < -2 || z < -2 || x > CS + 1 || y > CS + 1 || z > CS + 1 ? (uint8_t)SC_FIXED : in.smooth[smooth2Idx(x, y, z)];
        if (x < -1 || y < -1 || z < -1 || x > CS || y > CS || z > CS) return SC_FIXED;
        return smoothCls[padIdx(x, y, z)];
    };
    const bool faceted = smoothFaceted();
    auto fillSmooth = [&]() { if (smoothCls.empty()) { smoothCls.resize((size_t)PAD * PAD * PAD); for (size_t k = 0; k < smoothCls.size(); k++) smoothCls[k] = (uint8_t)smoothClass(reg, B[k] == UNKNOWN ? SMOOTH_UNKNOWN : B[k]); } };
    auto topHeights = [&](int bx, int by, int bz, float dy[4]) {   // a smooth block's top corners: how far each moved up or down (x0z0, x1z0, x1z1, x0z1)
        const int cxz[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
        for (int k = 0; k < 4; k++) { float off[3] = { 0, 0, 0 }, nn[3]; smoothCorner(clsAt, bx + cxz[k][0], by + 1, bz + cxz[k][1], off, nn); dy[k] = off[1]; }
    };
    const BlockDef* waterDef = reg.liquidBlock(1) ? &reg.get(reg.liquidBlock(1)) : nullptr;   // (blocks standing in water)
    const BlockDef* lavaDef = reg.liquidBlock(2) ? &reg.get(reg.liquidBlock(2)) : nullptr;    // (... and in lava)
    for (int y = 0; y < CS; y++) for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) {
        BlockId id = at(x, y, z); if (id == AIR) continue;
        const BlockDef& d = reg.get(id); if (d.render == Render::Air) continue;
        bool cut = d.render == Render::Cutout;
        MeshData& md = cut ? out.cutout : out.opaque;
        // water / lava: a surface at the liquid's height, smooth between neighbours (d: the liquid; a block standing in water draws the water around it too)
        auto meshLiquid = [&](const BlockDef& d) {
            auto same = [&](BlockId b) { return b != UNKNOWN && b != AIR && (reg.get(b).liquid == d.liquid || soakOf(b) == d.liquid); };
            auto solidCube = [&](BlockId b) { return b == UNKNOWN || (isPlainCube(reg, b) && reg.get(b).render == Render::Opaque && !reg.get(b).smooth); };   // (smooth ground may pull back from the water: its side is drawn)
            auto height = [&](int cx, int cy, int cz) -> float {   // -1 = no liquid there
                BlockId b = at(cx, cy, cz); if (!same(b)) return -1;
                if (same(at(cx, cy + 1, cz))) return 1;
                return ((b & WET) ? 16 : liquidLevel(b)) / 16.f * 0.92f;
            };
            bool coveredTop = same(at(x, y + 1, z));
            auto corner = [&](int dx, int dz) -> float {   // average of the up to 4 liquid blocks around a top corner
                if (coveredTop) return 1;
                float sum = 0; int n = 0;
                for (int ox = dx - 1; ox <= dx; ox++) for (int oz = dz - 1; oz <= dz; oz++) {
                    if (same(at(x + ox, y + 1, z + oz))) return 1;
                    float h = height(x + ox, y, z + oz); if (h >= 0) { sum += h; n++; }
                }
                return n ? sum / n : height(x, y, z);
            };
            float h[2][2] = { { corner(0, 0), corner(0, 1) }, { corner(1, 0), corner(1, 1) } };   // [x][z]
            bool lava = d.liquid == 2;
            MeshData& lm = lava ? out.opaque : out.water;
            int own[3]; if (d.lightOf()) d.lightLevels(own); else for (int c = 0; c < 3; c++) own[c] = lightAt(c, x, y, z);
            uint32_t litv = packLit(1.f, own, lava, lava ? 0.f : d.shine, false);
            float kind = lava ? 4.f : 3.f;
            float rimC[4] = { 0, 0, 0, 0 };   // lava: how much each top corner touches a block (its hot rim; carried in the corner-shade byte)
            if (lava) {
                auto solidCell = [&](int cx, int cy, int cz) {
                    BlockId b = at(cx, cy, cz); if (b == AIR || b == UNKNOWN) return false; if (soakOf(b)) return true;
                    const BlockDef& bd = reg.get(b); return !bd.liquid && bd.render != Render::Air;
                };
                const int cxz[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
                for (int k = 0; k < 4; k++) for (int oz = cxz[k][1] - 1; oz <= cxz[k][1]; oz++) for (int ox = cxz[k][0] - 1; ox <= cxz[k][0]; ox++) if (solidCell(x + ox, y, z + oz)) rimC[k] = 1;
            }
            auto quad = [&](const float p[4][3], int f) {   // corners in order around the face; wound to face along f
                int n[3] = { 0, 0, 0 }; n[f / 2] = (f % 2 == 0) ? 1 : -1;
                uint32_t base = (uint32_t)lm.v.size();
                for (int k = 0; k < 4; k++) {
                    float u, v; faceUV(p[k][0], p[k][1], p[k][2], f, u, v);
                    uint32_t lv = litv;
                    if (lava && f == F_PY) { int ck = (p[k][0] > 0.5f ? 1 : 0) + (p[k][2] > 0.5f ? (p[k][0] > 0.5f ? 1 : 3) : 0); lv = (litv & ~255u) | (uint32_t)std::lround((1 - rimC[ck]) * 255); }
                    lm.v.push_back({ x + p[k][0], y + p[k][1], z + p[k][2], u, v, (float)d.tex[f] + 16384.f * kind, lv, packNormal((float)n[0], (float)n[1], (float)n[2], f) });
                }
                uint32_t t[6] = { 0, 1, 2, 0, 2, 3 };
                for (int tri = 0; tri < 2; tri++) {
                    uint32_t i0 = t[tri * 3], i1 = t[tri * 3 + 1], i2 = t[tri * 3 + 2];
                    float e1[3], e2[3]; for (int c = 0; c < 3; c++) { e1[c] = p[i1][c] - p[i0][c]; e2[c] = p[i2][c] - p[i0][c]; }
                    float cr[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
                    if (cr[0] * n[0] + cr[1] * n[1] + cr[2] * n[2] < 0) std::swap(i1, i2);
                    lm.i.insert(lm.i.end(), { base + i0, base + i1, base + i2 });
                }
            };
            if (!coveredTop) { float t[4][3] = { { 0, h[0][0], 0 }, { 1, h[1][0], 0 }, { 1, h[1][1], 1 }, { 0, h[0][1], 1 } }; quad(t, F_PY); }
            if (!same(at(x, y - 1, z)) && !solidCube(at(x, y - 1, z))) { float b[4][3] = { { 0, 0, 0 }, { 0, 0, 1 }, { 1, 0, 1 }, { 1, 0, 0 } }; quad(b, F_NY); }
            for (int f : { F_PX, F_NX, F_PZ, F_NZ }) {
                int a = f / 2, sg = (f % 2 == 0) ? 1 : -1, n[3] = { 0, 0, 0 }; n[a] = sg;
                BlockId nb = at(x + n[0], y, z + n[2]);
                if (solidCube(nb)) continue;
                float c0, c1; float s[4][3];
                if (a == 0) { int ex = sg > 0 ? 1 : 0; c0 = h[ex][0]; c1 = h[ex][1];
                    float bottom0 = 0, bottom1 = 0;
                    if (same(nb)) { float nh = height(x + n[0], y, z); if (nh >= std::min(c0, c1) - 0.01f) continue; bottom0 = bottom1 = std::max(0.f, nh); }
                    float q[4][3] = { { (float)ex, bottom0, 0 }, { (float)ex, bottom1, 1 }, { (float)ex, c1, 1 }, { (float)ex, c0, 0 } }; std::copy(&q[0][0], &q[0][0] + 12, &s[0][0]); }
                else { int ez = sg > 0 ? 1 : 0; c0 = h[0][ez]; c1 = h[1][ez];
                    float bottom0 = 0, bottom1 = 0;
                    if (same(nb)) { float nh = height(x, y, z + n[2]); if (nh >= std::min(c0, c1) - 0.01f) continue; bottom0 = bottom1 = std::max(0.f, nh); }
                    float q[4][3] = { { 0, bottom0, (float)ez }, { 1, bottom1, (float)ez }, { 1, c1, (float)ez }, { 0, c0, (float)ez } }; std::copy(&q[0][0], &q[0][0] + 12, &s[0][0]); }
                quad(s, f);
            }
        };
        if (d.liquid) { meshLiquid(d); continue; }
        if (soakOf(id) == 1 && waterDef) meshLiquid(*waterDef);
        else if (soakOf(id) == 2 && lavaDef) meshLiquid(*lavaDef);   // (a slope, a slab, a plant ... standing in water: the water, then the block itself)
        int shape = resolveShape(id, d);
        const bool varies = d.varies(); const int wx = in.pos.x * CS + x, wy = in.pos.y * CS + y, wz = in.pos.z * CS + z;   // (varying faces: picked by the block's place in the world)
        if (shape != Shapes::FULL) {
            // any other shape: prepared triangles, sides lying on the block border hidden like cube faces
            const int rot = rotOf(id); const ShapeVariant& sv = shapes.variant(shape, rot); bool two = shapes.info(shape).twoSided;
            int own[3]; if (d.lightOf()) d.lightLevels(own); else for (int c = 0; c < 3; c++) own[c] = lightAt(c, x, y, z);
            uint32_t litv = packLit(1.f, own, d.light > 0, d.mirror ? 1.f : d.shine, d.mirror, d.roughness);
            float wave = d.waves ? (shape == Shapes::CROSS || shape == Shapes::PLANE ? 2.f : 1.f) : 0.f;
            float ground[4] = { 0, 0, 0, 0 }; bool onSmooth = false;   // a plant on smooth ground: stands on its surface (moved with it)
            if (shape == Shapes::CROSS) { BlockId below = at(x, y - 1, z); if (below != UNKNOWN && below != AIR && reg.get(below).smooth) { fillSmooth(); if (clsAt(x, y - 1, z) == SC_SMOOTH) { topHeights(x, y - 1, z, ground); onSmooth = true; } } }
            auto groundAt = [&](float lx, float lz) { lx = std::clamp(lx, 0.f, 1.f); lz = std::clamp(lz, 0.f, 1.f); return (ground[0] * (1 - lx) + ground[1] * lx) * (1 - lz) + (ground[3] * (1 - lx) + ground[2] * lx) * lz; };
            for (int g = 0; g < 7; g++) {
                if (sv.tris[g].empty()) continue;
                if (g < 6) { int n[3] = { 0, 0, 0 }; n[g / 2] = (g % 2 == 0) ? 1 : -1; if (hidden(id, d, at(x + n[0], y + n[1], z + n[2]), g, sv.mask[g])) continue; }
                for (const STri& t : sv.tris[g]) {
                    int f = faceOfNormal(t.fn);
                    uint32_t base = (uint32_t)md.v.size();
                    for (int k = 0; k < 3; k++) {
                        float u, v; int tf; turnedTexture(rot, d.texTurns, t.p[k][0], t.p[k][1], t.p[k][2], f, tf, u, v);   // a turned block turns its textures too
                        int vk = 0; bool vm = false;
                        int layer = varies ? varyFace(d, tf, wx, wy, wz, d.tex[tf], u, v, &vk, &vm) : d.tex[tf];
                        uint32_t over = d.overlayTex[tf] > 0 ? (uint32_t)d.overlayTex[tf] | (uint32_t)vk << 16 | (vm ? 1u << 18 : 0u) : 0u;
                        float gy = onSmooth ? groundAt(t.p[k][0], t.p[k][2]) : 0.f;
                        md.v.push_back({ x + t.p[k][0], y + t.p[k][1] + gy, z + t.p[k][2], u, v, (float)layer + 16384.f * wave, litv, packNormal(t.n[k][0], t.n[k][1], t.n[k][2], f), { 0, 0, 0 }, over });
                    }
                    md.i.insert(md.i.end(), { base, base + 1, base + 2 });
                    if (two) md.i.insert(md.i.end(), { base, base + 2, base + 1 });
                }
            }
            continue;
        }
        int c[3] = { x, y, z }; const int cubeRot = rotOf(id);
        bool smoothHere = false;
        if (d.smooth) {
            fillSmooth();
            smoothHere = clsAt(x, y, z) == SC_SMOOTH;
        }
        const bool cubeShare = !smoothHere && !in.smooth.empty() && clsAt(x, y, z) == SC_CUBE;
        // the layer a plain cube shows on side f (its turn and texture-turning taken into account; not its variations; a picture's tile)
        auto multiLayer = [&](const BlockDef& bd, int f, int px, int py, int pz) {
            auto it = in.multi.find(padIdx(px, py, pz)); int t = it == in.multi.end() ? 0 : it->second[f];
            return bd.multiTex[f] + ((t >> 8) & 255) * std::max(1, bd.multi[f].w) + (t & 255);
        };
        auto faceLayer = [&](BlockId b, const BlockDef& bd, int f, int px, int py, int pz) {
            if (bd.multi[f].on() && bd.multiTex[f] > 0) return multiLayer(bd, f, px, py, pz);
            int n2[3] = { 0, 0, 0 }; n2[f / 2] = (f % 2 == 0) ? 1 : -1; float u, v; int tf;
            turnedTexture(rotOf(b), bd.texTurns, 0.5f + n2[0] * 0.5f, 0.5f + n2[1] * 0.5f, 0.5f + n2[2] * 0.5f, f, tf, u, v); return bd.tex[tf];
        };
        for (int f = 0; f < 6; f++) {
            int a = f / 2, sgn = (f % 2 == 0) ? 1 : -1, n[3] = { 0, 0, 0 }; n[a] = sgn;
            if (hidden(id, d, at(x + n[0], y + n[1], z + n[2]), f, ALL)) continue;
            int ua = (a + 1) % 3, va = (a + 2) % 3, L[3] = { x + n[0], y + n[1], z + n[2] };
            // connected textures: which neighbours on the surface facing f creep over it (also for smooth ground: f is the way it really faces)
            auto connFor = [&](int f, uint32_t conn[3]) {
                conn[0] = conn[1] = conn[2] = 0;
                if (d.render != Render::Opaque) return;
                int a = f / 2, n[3] = { 0, 0, 0 }; n[a] = (f % 2 == 0) ? 1 : -1; int ua = (a + 1) % 3, va = (a + 2) % 3;
                int own = faceLayer(id, d, f, x, y, z);
                for (int e = 0; e < 4; e++) {
                    int N[3] = { x, y, z }; N[e < 2 ? ua : va] += (e & 1) ? 1 : -1;
                    BlockId nb = at(N[0], N[1], N[2]); if (!isPlainCube(reg, nb)) continue;
                    const BlockDef& nd = reg.get(nb); if (nd.render != Render::Opaque || !nd.connects) continue;   // (only a connecting neighbour creeps over: ours creeps over theirs, on their face)
                    if (hidden(nb, nd, at(N[0] + n[0], N[1] + n[1], N[2] + n[2]), f, ALL)) continue;   // (its side here is covered: nothing to creep from)
                    int nl = faceLayer(nb, nd, f, N[0], N[1], N[2]); if (nl == own || nl < 0 || nl > 0xFFFF) continue;
                    int mode = d.connects ? 2 : 1, w = mode == 2 ? std::max(d.connectWidth, nd.connectWidth) : nd.connectWidth; w = std::max(1, std::min(8, w));
                    conn[e < 2 ? 0 : 1] |= (uint32_t)nl << ((e & 1) * 16);
                    conn[2] |= (uint32_t)mode << (e * 2) | (uint32_t)(w - 1) << (8 + e * 3);
                }
            };
            uint32_t conn[3]; connFor(f, conn);
            const bool blades = f == F_PY && d.grass && d.grassDensity > 0 && !smoothHere; if (blades) {   // grass blades on its top (drawn by the app, near you)
                GrassTop gt{}; gt.x = (uint8_t)x; gt.y = (uint8_t)y; gt.z = (uint8_t)z; gt.layer = (uint16_t)faceLayer(id, d, F_PY, x, y, z);
                gt.height = (uint8_t)std::lround(std::min(1.5f, std::max(0.f, d.grassHeight)) / 1.5f * 255); gt.density = (uint8_t)std::lround(std::min(1.f, d.grassDensity) * 255);
                const int side[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
                for (int k = 0; k < 4; k++) { BlockId nb = at(x + side[k][0], y, z + side[k][1]); bool grassy = nb != AIR && nb != UNKNOWN && reg.get(nb).grass && isPlainCube(reg, nb) && !occludes(at(x + side[k][0], y + 1, z + side[k][1]));
                    if (!grassy) gt.edges |= (uint8_t)(1 << k); }
                int bl[3] = { 0, 0, 0 }; if (lit) for (int cc = 0; cc < 3; cc++) bl[cc] = lightAt(cc, x, y + 1, z);
                gt.lit = packLit(1.f, bl, false);
                out.grass.push_back(gt);
            }
            const int du[4] = { 0, 1, 1, 0 }, dv[4] = { 0, 0, 1, 1 };
            Vtx q[4]; int ao[4];
            const bool multiFace = d.multi[f].on() && d.multiTex[f] > 0;   // a tile of a bigger picture: never turned or varied
            const int multiL = multiFace ? multiLayer(d, f, x, y, z) : 0;
            int handTurns = 0; if (!in.extra.empty()) { auto it = in.extra.find(padIdx(x, y, z)); if (it != in.extra.end()) handTurns = (it->second >> (f * 2)) & 3; }
            for (int k = 0; k < 4; k++) {
                float p[3] = { (float)c[0], (float)c[1], (float)c[2] };
                p[a] += sgn > 0 ? 1.f : 0.f; p[ua] += (float)du[k]; p[va] += (float)dv[k];
                int s1[3] = { L[0], L[1], L[2] }, s2[3] = { L[0], L[1], L[2] }, cc[3] = { L[0], L[1], L[2] };
                int su = du[k] ? 1 : -1, sv = dv[k] ? 1 : -1;
                s1[ua] += su; s2[va] += sv; cc[ua] += su; cc[va] += sv;
                int o1 = occludes(at(s1[0], s1[1], s1[2])), o2 = occludes(at(s2[0], s2[1], s2[2])), oc = occludes(at(cc[0], cc[1], cc[2]));
                ao[k] = (o1 && o2) ? 0 : 3 - (o1 + o2 + oc);
                // texture coordinates inside the block: side faces keep "up" pointing up
                float lx = p[0] - c[0], ly = p[1] - c[1], lz = p[2] - c[2], u, v; int tf;
                if (multiFace) { tf = f; faceUV(lx, ly, lz, f, u, v); }
                else turnedTexture(cubeRot, d.texTurns, lx, ly, lz, f, tf, u, v);   // a turned cube turns its textures too (its top texture goes where its top went)
                int vk = 0; bool vm = false;
                int layer = multiFace ? multiL : varies ? varyFace(d, tf, wx, wy, wz, d.tex[tf], u, v, &vk, &vm) : d.tex[tf];
                uint32_t over = d.overlayTex[tf] > 0 ? (uint32_t)d.overlayTex[tf] | (uint32_t)vk << 16 | (vm ? 1u << 18 : 0u) | (uint32_t)handTurns << 19 : 0u;   // (turned back by the shader, then by hand)
                float shade = 0.4f + 0.6f * ao[k] / 3.f;   // corner darkening; the light itself comes from the sun in the shader
                // smooth lamp light: average of the open cells touching this corner in front of the face
                int bl[3] = { 0, 0, 0 };
                if (lit) {
                    int sum[3] = { 0, 0, 0 }, cnt = 0;
                    auto take = [&](const int c3[3]) { if (!blocksLight(c3[0], c3[1], c3[2])) { for (int c = 0; c < 3; c++) sum[c] += lightAt(c, c3[0], c3[1], c3[2]); cnt++; } };
                    take(L); take(s1); take(s2); if (!(occludes(at(s1[0], s1[1], s1[2])) && occludes(at(s2[0], s2[1], s2[2])))) take(cc);
                    if (cnt) for (int c = 0; c < 3; c++) bl[c] = (sum[c] + cnt / 2) / cnt;
                }
                if (d.lightOf()) d.lightLevels(bl);
                q[k] = { p[0], p[1], p[2], u, v, (float)layer + (d.waves ? 16384.f : 0.f), packLit(shade, bl, d.light > 0, d.mirror ? 1.f : d.shine, d.mirror, d.roughness), packNormal((float)n[0], (float)n[1], (float)n[2], f), { conn[0], conn[1], conn[2] }, over };
            }
            if (blades) { GrassTop& gt = out.grass.back(); gt.layer = (uint16_t)std::fmod(q[0].layer, 16384.f); for (int k = 0; k < 4; k++) { gt.uv[0] |= grassQuadByte(q[k].u, k); gt.uv[1] |= grassQuadByte(q[k].v, k); } }   // (coloured like this block's own top: varied and turned as it is)
            if (smoothHere) {   // smooth ground: corners moved (smooth.h); textures picked and laid on by which way it really faces
                float sn[4][3]; bool moved[4];
                for (int k = 0; k < 4; k++) {
                    int L2[3] = { x, y, z }; L2[a] += sgn > 0 ? 1 : 0; L2[ua] += du[k]; L2[va] += dv[k];
                    float off[3] = { 0, 0, 0 };
                    moved[k] = smoothCorner(clsAt, L2[0], L2[1], L2[2], off, sn[k]);
                    q[k].x += off[0]; q[k].y += off[1]; q[k].z += off[2];
                }
                float d1[3] = { q[2].x - q[0].x, q[2].y - q[0].y, q[2].z - q[0].z }, d2[3] = { q[3].x - q[1].x, q[3].y - q[1].y, q[3].z - q[1].z };
                float N[3] = { d1[1] * d2[2] - d1[2] * d2[1], d1[2] * d2[0] - d1[0] * d2[2], d1[0] * d2[1] - d1[1] * d2[0] };
                float nl = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
                if (nl < 1e-6f) continue;   // (squashed to nothing)
                for (float& v : N) v /= nl;
                if (N[0] * n[0] + N[1] * n[1] + N[2] * n[2] < 0) for (float& v : N) v = -v;
                // which of the block's textures: its top up to about 65 degrees steep (grass stays grass on a hillside), its side only on cliffs
                int fd = N[1] >= 0.42f ? F_PY : N[1] <= -0.42f ? F_NY : std::fabs(N[0]) >= std::fabs(N[2]) ? (N[0] > 0 ? F_PX : F_NX) : (N[2] > 0 ? F_PZ : F_NZ);
                uint32_t fconn[3]; connFor(fd, fconn);   // (connected textures: its neighbours on the surface it really faces creep over it)
                for (int k = 0; k < 4; k++) {
                    float u, v; faceUV(q[k].x - c[0], q[k].y - c[1], q[k].z - c[2], fd, u, v);   // (past 0..1 on purpose: the texture repeats on into the next block)
                    int vk = 0; bool vm = false;
                    const bool blendTop = d.tex[F_PY] != d.tex[F_NY];   // (grass over dirt: dirt everywhere, the top faded in on the flats - per pixel, no squares)
                    int layer, topLayer = d.tex[F_PY];
                    if (blendTop) {   // varying (Vary): both share one turn - the top's if it turns, else the bottom's; each picks its own other textures
                        layer = d.tex[F_NY];
                        if (varies) {
                            const FaceVary &vt = d.vary[F_PY], &vb = d.vary[F_NY];
                            bool topTurns = vt.turns > 0 || vt.mirror;
                            float tu = u, tv = v, bu = u, bv = v;
                            if (vt.on()) topLayer = varyFace(d, F_PY, wx, wy, wz, d.tex[F_PY], tu, tv);
                            if (vb.on()) layer = varyFace(d, F_NY, wx, wy, wz, d.tex[F_NY], bu, bv);
                            if (topTurns) { u = tu; v = tv; } else if (vb.on()) { u = bu; v = bv; }
                        }
                    } else layer = varies ? varyFace(d, fd, wx, wy, wz, d.tex[fd], u, v, &vk, &vm) : d.tex[fd];
                    q[k].u = u; q[k].v = v; q[k].layer = (float)layer + (d.waves ? 16384.f : 0.f);
                    q[k].over = blendTop ? (uint32_t)topLayer | (1u << 21) : d.overlayTex[fd] > 0 ? (uint32_t)d.overlayTex[fd] | (uint32_t)vk << 16 | (vm ? 1u << 18 : 0u) : 0u;
                    q[k].conn[0] = fconn[0]; q[k].conn[1] = fconn[1]; q[k].conn[2] = fconn[2];
                    const float* nn = moved[k] && !faceted ? sn[k] : N;
                    q[k].normal = packNormal(nn[0], nn[1], nn[2], fd);
                }
                if (d.grass && d.grassDensity > 0 && N[1] > 0.3f) {   // grass blades where the ground shows grass: on every side that lies flat enough, as thick as the grass is there; none on the dirt of a steep one
                    GrassTop gt{}; gt.x = (uint8_t)x; gt.y = (uint8_t)y; gt.z = (uint8_t)z; gt.face = (uint8_t)f; gt.layer = (uint16_t)(d.tex[F_PY] != d.tex[F_NY] ? q[0].over & 0xFFFF : (uint32_t)std::fmod(q[0].layer, 16384.f)); float most = 0;
                    for (int k = 0; k < 4; k++) {
                        float ny = sn[k][1];
                        if (faceted || !moved[k]) {   // (its flat triangles: the way they face at this corner)
                            const Vtx &P = q[k], &A = q[(k + 1) & 3], &Bv = q[(k + 3) & 3]; float a1[3] = { A.x - P.x, A.y - P.y, A.z - P.z }, b1[3] = { Bv.x - P.x, Bv.y - P.y, Bv.z - P.z };
                            float cr[3] = { a1[1] * b1[2] - a1[2] * b1[1], a1[2] * b1[0] - a1[0] * b1[2], a1[0] * b1[1] - a1[1] * b1[0] }, cl = std::sqrt(cr[0] * cr[0] + cr[1] * cr[1] + cr[2] * cr[2]);
                            ny = cl > 1e-5f ? (cr[0] * N[0] + cr[1] * N[1] + cr[2] * N[2] < 0 ? -cr[1] : cr[1]) / cl : N[1];
                        }
                        const float fl = grassFlat(ny); most = std::max(most, fl); gt.flat |= (uint32_t)std::lround(fl * 255) << (k * 8);
                        gt.uv[0] |= grassQuadByte(q[k].u, k); gt.uv[1] |= grassQuadByte(q[k].v, k); gt.quad[0] |= grassQuadByte(q[k].x - c[0], k); gt.quad[1] |= grassQuadByte(q[k].y - c[1], k); gt.quad[2] |= grassQuadByte(q[k].z - c[2], k);
                    }
                    gt.height = (uint8_t)std::lround(std::min(1.5f, std::max(0.f, d.grassHeight)) / 1.5f * 255); gt.density = (uint8_t)std::lround(std::min(1.f, d.grassDensity * std::min(1.f, nl * 0.5f)) * 255);   // (a smaller side: fewer)
                    int bl[3] = { 0, 0, 0 }; if (lit) for (int cc = 0; cc < 3; cc++) bl[cc] = lightAt(cc, L[0], L[1], L[2]);
                    gt.lit = packLit(1.f, bl, false); gt.corners = 1; if (f == F_PY) { float dy[4]; topHeights(x, y, z, dy); gt.corners = smoothTopPack(dy); }
                    if (most > 0.02f && gt.density > 0) out.grass.push_back(gt);
                }
                uint32_t t[6];
                if (ao[0] + ao[2] > ao[1] + ao[3]) { uint32_t s[6] = { 0, 1, 2, 0, 2, 3 }; std::copy(s, s + 6, t); }
                else { uint32_t s[6] = { 0, 1, 3, 1, 2, 3 }; std::copy(s, s + 6, t); }
                for (int tri = 0; tri < 2; tri++) {
                    uint32_t i0 = t[tri * 3], i1 = t[tri * 3 + 1], i2 = t[tri * 3 + 2];
                    const Vtx &A = q[i0], &Bv = q[i1], &C = q[i2];
                    float e1[3] = { Bv.x - A.x, Bv.y - A.y, Bv.z - A.z }, e2[3] = { C.x - A.x, C.y - A.y, C.z - A.z };
                    float cr[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
                    if (cr[0] * N[0] + cr[1] * N[1] + cr[2] * N[2] < 0) std::swap(i1, i2);
                    uint32_t base = (uint32_t)md.v.size();
                    if (faceted) {   // its own three corners with its own flat direction: sharp-edged triangles
                        float cl = std::sqrt(cr[0] * cr[0] + cr[1] * cr[1] + cr[2] * cr[2]);
                        uint32_t tn = q[i0].normal;
                        if (cl > 1e-6f) { float s = (cr[0] * N[0] + cr[1] * N[1] + cr[2] * N[2]) < 0 ? -1.f : 1.f; tn = packNormal(s * cr[0] / cl, s * cr[1] / cl, s * cr[2] / cl, fd); }
                        for (uint32_t ii : { i0, i1, i2 }) { Vtx vv = q[ii]; vv.normal = tn; md.v.push_back(vv); }
                        md.i.insert(md.i.end(), { base, base + 1, base + 2 });
                    } else {
                        if (tri == 0) for (auto& vv : q) md.v.push_back(vv);
                        uint32_t b0 = tri == 0 ? base : base - 4;
                        md.i.insert(md.i.end(), { b0 + i0, b0 + i1, b0 + i2 });
                    }
                }
                continue;
            }
            if (cubeShare && a != 1 && (clsAt(x, y - 1, z) == SC_SMOOTH || clsAt(L[0], L[1] - 1, L[2]) == SC_SMOOTH)) for (int k = 0; k < 4; k++) {
                // a plain cube by smooth ground stays square; where the ground sinks below its foot, its side reaches down to it (its texture going on, not stretched)
                int L2[3] = { x, y, z }; L2[a] += sgn > 0 ? 1 : 0; L2[ua] += du[k]; L2[va] += dv[k]; if (L2[1] != y) continue;
                float off[3] = { 0, 0, 0 }, nn[3];
                if (!smoothCorner(clsAt, L2[0], L2[1], L2[2], off, nn) || off[1] >= 0) continue;
                int up = 0; for (int j = 0; j < 4; j++) if (j != k && (ua == 1 ? dv[j] == dv[k] : du[j] == du[k])) up = j;   // (the corner right above)
                q[k].y += off[1]; q[k].u += (q[k].u - q[up].u) * -off[1]; q[k].v += (q[k].v - q[up].v) * -off[1];
            }
            // split along the brighter diagonal, and wind each triangle clockwise when seen from outside
            uint32_t base = (uint32_t)md.v.size();
            for (auto& vv : q) md.v.push_back(vv);
            uint32_t t[6];
            if (ao[0] + ao[2] > ao[1] + ao[3]) { uint32_t s[6] = { 0, 1, 2, 0, 2, 3 }; std::copy(s, s + 6, t); }
            else { uint32_t s[6] = { 0, 1, 3, 1, 2, 3 }; std::copy(s, s + 6, t); }
            for (int tri = 0; tri < 2; tri++) {
                uint32_t i0 = t[tri * 3], i1 = t[tri * 3 + 1], i2 = t[tri * 3 + 2];
                const Vtx &A = q[i0], &Bv = q[i1], &C = q[i2];
                float e1[3] = { Bv.x - A.x, Bv.y - A.y, Bv.z - A.z }, e2[3] = { C.x - A.x, C.y - A.y, C.z - A.z };
                float cr[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
                if (cr[0] * n[0] + cr[1] * n[1] + cr[2] * n[2] < 0) std::swap(i1, i2);
                md.i.insert(md.i.end(), { base + i0, base + i1, base + i2 });
            }
        }
    }
}

// ------------------------------------------------------------------ worker threads
void MeshWorkers::start(int n) {
    stop(); quit = false;
    for (int i = 0; i < std::max(1, n); i++) threads.emplace_back([this] { run(); });
}
void MeshWorkers::stop() {
    { std::lock_guard<std::mutex> l(m); quit = true; }
    cv.notify_all();
    for (auto& t : threads) t.join();
    threads.clear();
    std::lock_guard<std::mutex> l(m); jobs.clear(); busy = 0;
}
void MeshWorkers::submit(MeshInput&& in) {
    { std::lock_guard<std::mutex> l(m); jobs.push_back(std::move(in)); }
    cv.notify_one();
}
void MeshWorkers::collect(std::vector<ChunkMesh>& out) {
    std::lock_guard<std::mutex> l(m);
    for (auto& d : done) out.push_back(std::move(d));
    done.clear();
}
void MeshWorkers::run() {
    for (;;) {
        MeshInput job;
        {
            std::unique_lock<std::mutex> l(m);
            cv.wait(l, [&] { return quit || !jobs.empty(); });
            if (quit) return;
            job = std::move(jobs.front()); jobs.pop_front(); busy++;
        }
        ChunkMesh cm; buildMesh(reg, job, cm);
        if (faceSorting()) { sortByFacing(cm.opaque, cm.sortO); sortByFacing(cm.cutout, cm.sortC); }
        std::lock_guard<std::mutex> l(m); done.push_back(std::move(cm)); busy--;
    }
}

} // namespace mc
