#include "lod.h"
#include "shapes.h"
#include "smooth.h"
#include <unordered_map>

namespace mc {

namespace {
struct Kinds {   // what a block type is for far copies: 0 air, 1 solid, 2 liquid (3: unknown)
    const BlockRegistry& reg; std::vector<uint8_t> k;
    explicit Kinds(const BlockRegistry& r) : reg(r), k(65536, 255) {}
    uint8_t operator()(uint16_t t) {
        if (t == LOD_UNKNOWN) return 3;
        uint8_t& v = k[t]; if (v != 255) return v;
        if (t == 0) return v = 0;
        const BlockDef& d = reg.get((BlockId)t);
        int sh = resolveShape((BlockId)t, d);
        if (sh == Shapes::CROSS || sh == Shapes::PLANE) return v = 0;   // (flowers, tall grass, vines, ladders: nothing far away - not little cubes)
        v = d.liquid ? 2 : (d.render == Render::Opaque || d.render == Render::Cutout) ? 1 : 0;
        return v;
    }
};
// eight cells into one (index dy * 4 + dz * 2 + dx) - see lodMerge8
void merge8(const uint16_t c[8], const uint16_t* f, Kinds& kind, uint16_t& ot, uint16_t& of) {
    int whole = 0, liquid = 0, unk = 0; double amount = 0;
    uint8_t kd[8];
    for (int i = 0; i < 8; i++) {
        kd[i] = kind(c[i]); uint16_t fi = f ? f[i] : 0;
        if (kd[i] == 1) { if (!fi) whole++; amount += lodFillAmount(fi); }
        liquid += kd[i] == 2; unk += kd[i] == 3;
    }
    auto common = [&](int want, int from, int to) -> uint16_t {
        uint16_t best = 0; int bn = 0;
        for (int i = from; i < to; i++) {
            if (kd[i] != want) continue; int n = 0;
            for (int j = from; j < to; j++) n += c[j] == c[i];
            if (n > bn) { bn = n; best = c[i]; }
        }
        return best;
    };
    of = 0;
    if (whole >= 4) {   // its look: what you'd see from above - the topmost solid in each of its four columns, the most common of those
        uint16_t top[4]; int nTop = 0;   // (grass over dirt: grass; a trunk standing on grass: still grass - not the trunk's top; a slope: its grass)
        for (int col = 0; col < 4; col++) { if (kd[4 + col] == 1) top[nTop++] = c[4 + col]; else if (kd[col] == 1) top[nTop++] = c[col]; }
        uint16_t best = 0; int bn = 0;
        for (int i = 0; i < nTop; i++) { int n = 0; for (int j = 0; j < nTop; j++) n += top[j] == top[i]; if (n > bn) { bn = n; best = top[i]; } }
        ot = best ? best : common(1, 0, 8); return;
    }
    if (unk > 0) { ot = LOD_UNKNOWN; return; }
    if (liquid >= 4) { uint16_t t = common(2, 4, 8); ot = t ? t : common(2, 0, 4); return; }
    if (amount <= 0) { ot = 0; return; }
    // partly full: the solid type with the most in it (the top half counts a little more: leaves over a trunk), and how high it reaches
    double bestA = -1; uint16_t bestT = 0; float lo = 1, hi = 0;
    for (int i = 0; i < 8; i++) {
        if (kd[i] != 1) continue;
        uint16_t fi = f ? f[i] : 0; int dy = i >> 2;
        lo = std::min(lo, (dy + lodFillLo(fi)) * 0.5f); hi = std::max(hi, (dy + lodFillHi(fi)) * 0.5f);
        double a = 0; for (int j = 0; j < 8; j++) if (c[j] == c[i] && kd[j] == 1) a += lodFillAmount(f ? f[j] : 0) * ((j >> 2) ? 1.05 : 1.0);
        if (a > bestA) { bestA = a; bestT = c[i]; }
    }
    int amt = std::clamp((int)std::lround(amount / 8.0 * 255.0), 1, 254);
    int l16 = std::clamp((int)std::floor(lo * 16 + 1e-4), 0, 15), h16 = std::clamp((int)std::ceil(hi * 16 - 1e-4) - 1, 0, 15);
    if (h16 < l16) h16 = l16;
    ot = bestT; of = (uint16_t)(amt | (l16 << 8) | (h16 << 12));
}
} // namespace

void lodMerge8(const BlockRegistry& reg, const uint16_t c[8], const uint16_t f[8], uint16_t& outType, uint16_t& outFill) { Kinds k(reg); merge8(c, f, k, outType, outFill); }

LodSummary lodSummarize(const BlockRegistry& reg, const Chunk& ch) {
    Kinds kind(reg);
    LodSummary s; s.cells.resize(512); s.fill.resize(512);
    bool anyFill = false;
    for (int y = 0; y < 8; y++) for (int z = 0; z < 8; z++) for (int x = 0; x < 8; x++) {
        uint16_t c[8];
        for (int dy = 0; dy < 2; dy++) for (int dz = 0; dz < 2; dz++) for (int dx = 0; dx < 2; dx++)
            c[dy * 4 + dz * 2 + dx] = (uint16_t)typeOf(ch.get(x * 2 + dx, y * 2 + dy, z * 2 + dz));
        size_t i = ((size_t)y * 8 + z) * 8 + x;
        merge8(c, nullptr, kind, s.cells[i], s.fill[i]); anyFill = anyFill || s.fill[i];
    }
    bool same = !anyFill; if (same) for (uint16_t v : s.cells) if (v != s.cells[0]) { same = false; break; }
    if (same) { s.kind = s.cells[0] ? 1 : 0; s.uni = s.cells[0]; s.cells.clear(); s.cells.shrink_to_fit(); s.fill.clear(); s.fill.shrink_to_fit(); }
    else {
        s.kind = 2;
        auto halve = [&](const std::vector<uint16_t>& a, const std::vector<uint16_t>& af, int n, std::vector<uint16_t>& out, std::vector<uint16_t>& outF) {   // n a side -> n/2 a side (the same merge as the far groups)
            int h = n / 2; out.resize((size_t)h * h * h); outF.resize(out.size());
            for (int y = 0; y < h; y++) for (int z = 0; z < h; z++) for (int x = 0; x < h; x++) {
                uint16_t c[8], f[8];
                for (int dy = 0; dy < 2; dy++) for (int dz = 0; dz < 2; dz++) for (int dx = 0; dx < 2; dx++) {
                    size_t j = ((size_t)(y * 2 + dy) * n + (z * 2 + dz)) * n + (x * 2 + dx);
                    c[dy * 4 + dz * 2 + dx] = a[j]; f[dy * 4 + dz * 2 + dx] = af.empty() ? 0 : af[j];
                }
                size_t i = ((size_t)y * h + z) * h + x;
                merge8(c, f, kind, out[i], outF[i]);
            }
        };
        if (!anyFill) s.fill.clear();
        std::vector<uint16_t> f4, f2;
        halve(s.cells, s.fill, 8, s.mip4, f4); halve(s.mip4, f4, 4, s.mip2, f2);
        bool any = anyFill; for (uint16_t v : f4) any = any || v; for (uint16_t v : f2) any = any || v;
        if (any) { if (s.fill.empty()) s.fill.assign(512, 0); s.fill4 = std::move(f4); s.fill2 = std::move(f2); }
    }
    return s;
}

void lodGroupCells(const BlockRegistry& reg, int k, I3 group, const std::function<const LodSummary*(I3)>& get, std::vector<uint16_t>& out, std::vector<uint16_t>* fillOut) {
    (void)reg;
    // each chunk's summary already holds its cells at every level (lodSummarize): the group's 18^3 cells are read straight from them.
    // (It used to gather the finest cells of all the group's chunks - 72^3 for the biggest groups, each through a table - and halve them
    //  level by level: up to ~50 ms for one group, all in one frame. The result is the same: the halving lines up with the chunks.)
    const int cpc = 8 >> (k - 1);            // this level's cells per chunk, a side: 8, 4, 2
    const int gc = 1 << k;                   // chunks per group, a side
    const I3 c0{ group.x * gc - 1, group.y * gc - 1, group.z * gc - 1 };
    const int span = gc + 2;                 // the group's chunks and one round it (the border cells come from those)
    std::vector<const LodSummary*> sums((size_t)span * span * span);
    for (int y = 0; y < span; y++) for (int z = 0; z < span; z++) for (int x = 0; x < span; x++)
        sums[((size_t)y * span + z) * span + x] = get({ c0.x + x, c0.y + y, c0.z + z });
    out.assign(18 * 18 * 18, LOD_UNKNOWN);
    if (fillOut) fillOut->assign(18 * 18 * 18, 0);
    const I3 o{ group.x * 16 - 1, group.y * 16 - 1, group.z * 16 - 1 };   // (in this level's cells: a group is 16)
    for (int y = 0; y < 18; y++) for (int z = 0; z < 18; z++) for (int x = 0; x < 18; x++) {
        int gx = o.x + x, gy = o.y + y, gz = o.z + z;
        int cx = floorDiv(gx, cpc) - c0.x, cy = floorDiv(gy, cpc) - c0.y, cz = floorDiv(gz, cpc) - c0.z;
        const LodSummary* s = sums[((size_t)cy * span + cz) * span + cx];
        if (!s) continue;
        size_t i = ((size_t)y * 18 + z) * 18 + x; int lx = floorMod(gx, cpc), ly = floorMod(gy, cpc), lz = floorMod(gz, cpc);
        out[i] = s->atLevel(k, lx, ly, lz);
        if (fillOut) (*fillOut)[i] = s->fillAtLevel(k, lx, ly, lz);
    }
}

bool lodMesh(const BlockRegistry& reg, int k, const std::vector<uint16_t>& cells, MeshData& out, const std::vector<uint16_t>* fill) {
    Kinds kind(reg);
    const float f = (float)(1 << k);
    auto at = [&](int x, int y, int z) { return cells[lodCellIdx(x, y, z)]; };
    auto fillAt = [&](int x, int y, int z) -> uint16_t { return fill ? (*fill)[lodCellIdx(x, y, z)] : 0; };
    auto whole = [&](int x, int y, int z) { return kind(at(x, y, z)) == 1 && !fillAt(x, y, z); };   // (a solid cell that fills all of itself: hides its neighbours' sides)
    auto quad = [&](const float p[4][3], int face, int layer, uint32_t lit) {
        int n[3] = { 0, 0, 0 }; n[face / 2] = (face % 2 == 0) ? 1 : -1;
        uint32_t base = (uint32_t)out.v.size();
        for (int q = 0; q < 4; q++) { float u, v; faceUV(p[q][0], p[q][1], p[q][2], face, u, v);
            out.v.push_back({ p[q][0], p[q][1], p[q][2], u, v, (float)layer, lit, packNormal((float)n[0], (float)n[1], (float)n[2], face) }); }
        uint32_t t[6] = { 0, 1, 2, 0, 2, 3 };
        for (int tri = 0; tri < 2; tri++) {
            uint32_t i0 = t[tri * 3], i1 = t[tri * 3 + 1], i2 = t[tri * 3 + 2];
            float e1[3], e2[3]; for (int c = 0; c < 3; c++) { e1[c] = p[i1][c] - p[i0][c]; e2[c] = p[i2][c] - p[i0][c]; }
            float cr[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
            if (cr[0] * n[0] + cr[1] * n[1] + cr[2] * n[2] < 0) std::swap(i1, i2);
            out.i.insert(out.i.end(), { base + i0, base + i1, base + i2 });
        }
    };
    auto face = [&](int x, int y, int z, int fc, float top, int layer, uint32_t lit) {   // one side of a cell (top: how high its top is, 0..1)
        float x0 = x * f, y0 = y * f, z0 = z * f, x1 = x0 + f, y1 = y0 + f * top, z1 = z0 + f;
        float p[4][3];
        switch (fc) {
        case F_PX: { float q[4][3] = { { x1, y0, z0 }, { x1, y0, z1 }, { x1, y1, z1 }, { x1, y1, z0 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
        case F_NX: { float q[4][3] = { { x0, y0, z0 }, { x0, y0, z1 }, { x0, y1, z1 }, { x0, y1, z0 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
        case F_PY: { float q[4][3] = { { x0, y1, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z1 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
        case F_NY: { float q[4][3] = { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y0, z1 }, { x0, y0, z1 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
        case F_PZ: { float q[4][3] = { { x0, y0, z1 }, { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
        default:   { float q[4][3] = { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y1, z0 }, { x0, y1, z0 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
        }
        quad(p, fc, layer, lit);
    };
    const int D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    const int none[3] = { 0, 0, 0 };
    // smooth ground (smooth.h) far away too: the same rounding on the cells; corners on the group's edge stay put (no cracks to the next group)
    std::vector<uint8_t> scls; bool anySmooth = false;
    if (reg.smoothUsed) {
        scls.resize(18 * 18 * 18);
        for (int y = -1; y <= 16; y++) for (int z = -1; z <= 16; z++) for (int x = -1; x <= 16; x++) {
            uint16_t c = at(x, y, z); uint8_t kd = kind(c);
            uint8_t s = kd == 3 ? SC_FIXED : kd == 0 || kd == 2 || fillAt(x, y, z) ? SC_OPEN : (reg.get((BlockId)c).smooth && reg.get((BlockId)c).render == Render::Opaque) ? SC_SMOOTH : SC_FIXED;
            scls[lodCellIdx(x, y, z)] = s; anySmooth = anySmooth || s == SC_SMOOTH;
        }
    }
    auto sclsAt = [&](int x, int y, int z) -> uint8_t { return x < -1 || y < -1 || z < -1 || x > 16 || y > 16 || z > 16 ? (uint8_t)SC_FIXED : scls[lodCellIdx(x, y, z)]; };
    auto smoothFace = [&](int x, int y, int z, int fc, const BlockDef& d, uint32_t lit) {
        int a = fc / 2, ua = (a + 1) % 3, va = (a + 2) % 3, sg = (fc % 2 == 0) ? 1 : -1;
        const int du[4] = { 0, 1, 1, 0 }, dv[4] = { 0, 0, 1, 1 };
        float p[4][3];
        for (int k = 0; k < 4; k++) {
            int c[3] = { x, y, z }; c[a] += sg > 0 ? 1 : 0; c[ua] += du[k]; c[va] += dv[k];
            float off[3] = { 0, 0, 0 }, nn[3];
            bool edge = c[0] <= 0 || c[1] <= 0 || c[2] <= 0 || c[0] >= 16 || c[1] >= 16 || c[2] >= 16;
            if (!edge) smoothCorner(sclsAt, c[0], c[1], c[2], off, nn);
            for (int q = 0; q < 3; q++) p[k][q] = (c[q] + off[q]) * f;
        }
        float d1[3] = { p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2] }, d2[3] = { p[3][0] - p[1][0], p[3][1] - p[1][1], p[3][2] - p[1][2] };
        float N[3] = { d1[1] * d2[2] - d1[2] * d2[1], d1[2] * d2[0] - d1[0] * d2[2], d1[0] * d2[1] - d1[1] * d2[0] };
        float nl = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]); if (nl < 1e-6f) return;
        for (float& v : N) v /= nl;
        if (N[a] * sg < 0) for (float& v : N) v = -v;
        int fd = N[1] >= 0.42f ? F_PY : N[1] <= -0.42f ? F_NY : std::fabs(N[0]) >= std::fabs(N[2]) ? (N[0] > 0 ? F_PX : F_NX) : (N[2] > 0 ? F_PZ : F_NZ);
        uint32_t base = (uint32_t)out.v.size();
        for (int q = 0; q < 4; q++) { float u, v; faceUV(p[q][0], p[q][1], p[q][2], fd, u, v);
            const bool blendTop = d.tex[F_PY] != d.tex[F_NY];   // (as up close: the top texture faded in on the flats)
            out.v.push_back({ p[q][0], p[q][1], p[q][2], u, v, (float)(blendTop ? d.tex[F_NY] : d.tex[fd]), lit, packNormal(N[0], N[1], N[2], fd), { 0, 0, 0 }, blendTop ? (uint32_t)d.tex[F_PY] | (1u << 21) : 0u }); }
        uint32_t tt[6] = { 0, 1, 2, 0, 2, 3 };
        for (int tri = 0; tri < 2; tri++) {
            uint32_t i0 = tt[tri * 3], i1 = tt[tri * 3 + 1], i2 = tt[tri * 3 + 2];
            float e1[3], e2[3]; for (int c = 0; c < 3; c++) { e1[c] = p[i1][c] - p[i0][c]; e2[c] = p[i2][c] - p[i0][c]; }
            float cr[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
            if (cr[0] * N[0] + cr[1] * N[1] + cr[2] * N[2] < 0) std::swap(i1, i2);
            out.i.insert(out.i.end(), { base + i0, base + i1, base + i2 });
        }
    };
    for (int y = 0; y < 16; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
        uint16_t t = at(x, y, z); uint8_t kd = kind(t); if (kd == 0 || kd == 3) continue;
        const BlockDef& d = reg.get((BlockId)t);
        if (kd == 2) {   // a liquid: its flat top, where nothing is above it
            uint8_t up = kind(at(x, y + 1, z)); if (whole(x, y + 1, z) || up == 2) continue;
            bool lava = d.liquid == 2;
            face(x, y, z, F_PY, 0.9f, (int)(d.tex[F_PY] + (lava ? 16384 * 4 : 0)), packLit(1.f, none, lava, lava ? 0.f : 0.6f));
            continue;
        }
        uint32_t lit = packLit(1.f, none, d.light > 0, 0.f);
        if (uint16_t fl = fillAt(x, y, z)) {   // partly full (thin-aware far copies): a smaller box - as tall as what's in it, as wide as its amount allows
            if (d.smooth && d.render == Render::Opaque && anySmooth) continue;   // (smooth ground: its rounding already follows the slope)
            float lo = lodFillLo(fl), hi = lodFillHi(fl), h = std::max(hi - lo, 1.f / 16), w = std::sqrt(std::min(1.f, lodFillAmount(fl) / h));
            if (w >= 0.7f) w = 1;              // (nearly the whole width: a lower step of ground, a thin floor - edge to edge, no gaps)
            else if (d.render != Render::Cutout) {   // thin and solid: only something tall standing free (a trunk, a pole, a pillar) - not a bump
                bool freeStanding = h >= 0.6f;          //  on a hill or the edge of a cliff (those were little studs all over the far hills)
                for (int fc : { F_PX, F_NX, F_PZ, F_NZ }) if (whole(x + D[fc][0], y, z + D[fc][2])) freeStanding = false;
                if (!freeStanding) continue;
            }
            if (w * f < 0.75f) w = 0.75f / f;  // (never thinner than about a block)
            float x0 = x * f + (1 - w) * 0.5f * f, x1 = x0 + w * f, z0 = z * f + (1 - w) * 0.5f * f, z1 = z0 + w * f, y0 = (y + lo) * f, y1 = (y + hi) * f;
            for (int fc = 0; fc < 6; fc++) {
                bool atEdge = fc == F_PY ? hi >= 1 : fc == F_NY ? lo <= 0 : w >= 1;   // (does this side lie on the cell's own side?)
                if (atEdge && whole(x + D[fc][0], y + D[fc][1], z + D[fc][2])) continue;
                float p[4][3];
                switch (fc) {
                case F_PX: { float q[4][3] = { { x1, y0, z0 }, { x1, y0, z1 }, { x1, y1, z1 }, { x1, y1, z0 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
                case F_NX: { float q[4][3] = { { x0, y0, z0 }, { x0, y0, z1 }, { x0, y1, z1 }, { x0, y1, z0 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
                case F_PY: { float q[4][3] = { { x0, y1, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z1 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
                case F_NY: { float q[4][3] = { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y0, z1 }, { x0, y0, z1 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
                case F_PZ: { float q[4][3] = { { x0, y0, z1 }, { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
                default:   { float q[4][3] = { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y1, z0 }, { x0, y1, z0 } }; std::copy(&q[0][0], &q[0][0] + 12, &p[0][0]); break; }
                }
                quad(p, fc, d.tex[fc], lit);
            }
            continue;
        }
        bool aboveWhole = whole(x, y + 1, z);
        for (int fc = 0; fc < 6; fc++) {
            int nx = x + D[fc][0], ny = y + D[fc][1], nz = z + D[fc][2];
            bool nWhole = whole(nx, ny, nz);
            bool border = nx < 0 || ny < 0 || nz < 0 || nx > 15 || ny > 15 || nz > 15;
            bool show = !nWhole || (border && fc != F_PY && fc != F_NY && !aboveWhole);   // (at the group's edge, its outer sides hang down: no gaps next to a finer or coarser group)
            if (show && anySmooth && sclsAt(x, y, z) == SC_SMOOTH && !nWhole) smoothFace(x, y, z, fc, d, lit);
            else if (show) face(x, y, z, fc, 1.f, d.tex[fc], lit);
        }
    }
    return !out.i.empty();
}

LodResult lodRunJob(const BlockRegistry& reg, LodJob& j) {
    LodResult r; r.type = j.type; r.epoch = j.epoch; r.c = j.c; r.k = j.k;
    if (j.type == 0) {
        BlockId deep = AIR;
        if (j.copy) r.sum = lodSummarize(reg, *j.copy);
        else if (j.gen.kind == Generator::Terrain && j.gen.terrain && j.gen.terrain->buried(j.c, deep)) { r.sum.kind = 1; r.sum.uni = (uint16_t)typeOf(deep); }
        else { thread_local std::unique_ptr<Chunk> tmp; if (!tmp) tmp = std::make_unique<Chunk>(); tmp->pos = j.c; j.gen.fill(*tmp); r.sum = lodSummarize(reg, *tmp); }
    } else {
        auto get = [&](I3 c) -> const LodSummary* {
            int x = c.x - j.c0.x, y = c.y - j.c0.y, z = c.z - j.c0.z;
            if (x < 0 || y < 0 || z < 0 || x >= j.span || y >= j.span || z >= j.span) return nullptr;
            return j.sums[((size_t)y * j.span + z) * j.span + x].get();
        };
        std::vector<uint16_t> cells, fill;
        lodGroupCells(reg, j.k, j.c, get, cells, &fill);
        lodMesh(reg, j.k, cells, r.mesh, &fill);
    }
    return r;
}

void LodWorkers::start(int n) {
    stop(); quit = false;
    for (int i = 0; i < std::max(1, n); i++) threads.emplace_back([this] { run(); });
}
void LodWorkers::stop() {
    { std::lock_guard<std::mutex> l(m); quit = true; }
    cv.notify_all();
    for (auto& t : threads) t.join();
    threads.clear();
    std::lock_guard<std::mutex> l(m); builds.clear(); sums.clear(); busy = 0;
}
void LodWorkers::drop() { std::lock_guard<std::mutex> l(m); builds.clear(); sums.clear(); }
void LodWorkers::submit(LodJob&& j) {
    { std::lock_guard<std::mutex> l(m); (j.type == 1 ? builds : sums).push_back(std::move(j)); }
    cv.notify_one();
}
void LodWorkers::collect(std::vector<LodResult>& out) {
    std::lock_guard<std::mutex> l(m);
    for (auto& d : done) out.push_back(std::move(d));
    done.clear();
}
void LodWorkers::run() {
    for (;;) {
        LodJob job;
        {
            std::unique_lock<std::mutex> l(m);
            cv.wait(l, [&] { return quit || !builds.empty() || !sums.empty(); });
            if (quit) return;
            std::deque<LodJob>& q = !builds.empty() ? builds : sums;
            job = std::move(q.front()); q.pop_front(); busy++;
        }
        LodResult r = lodRunJob(reg, job);
        if (r.type == 1 && faceSorting()) sortByFacing(r.mesh, r.sort);
        std::lock_guard<std::mutex> l(m); done.push_back(std::move(r)); busy--;
    }
}

} // namespace mc
