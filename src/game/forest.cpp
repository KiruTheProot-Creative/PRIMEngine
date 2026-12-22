#include "forest.h"
#include "../core/vfs.h"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

namespace mc {

const TreeKindInfo& treeKindInfo(TreeKind k) {
    static const TreeKindInfo info[] = {
        { "Round", "A classic leafy tree: a straight trunk and a round crown." },
        { "Pine", "Tall and pointy: rings of leaves getting smaller toward the top." },
        { "Slim", "A thin trunk with a small, tall crown (like a birch)." },
        { "Old giant", "A thick trunk (two blocks wide when tall), branches with their own leaves, a huge crown." },
        { "Bush", "No trunk: a leafy lump on the ground." },
        { "Dead", "Bare trunk and branches, no leaves." },
        { "Twisted", "A bent, leaning trunk with a flat, wide crown, leaves hanging down from its edge (jungle / Tallon Overworld)." },
    };
    return info[std::clamp((int)k, 0, (int)TreeKind::COUNT - 1)];
}

namespace {
uint32_t mix(uint32_t h) { h ^= h >> 16; h *= 0x7feb352dU; h ^= h >> 15; h *= 0x846ca68bU; h ^= h >> 16; return h; }
uint32_t hash3(int a, int b, uint32_t seed) { return mix((uint32_t)a * 73856093u ^ mix((uint32_t)b * 19349663u ^ seed)); }
struct Rng {
    uint32_t s; explicit Rng(uint32_t seed) : s(mix(seed) | 1u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double f() { return (next() & 0xFFFFFF) / double(0x1000000); }         // 0..1
    int i(int lo, int hi) { return hi <= lo ? lo : lo + (int)(next() % (uint32_t)(hi - lo + 1)); }
};

struct Grower {
    std::map<std::array<int, 3>, bool> b;   // position -> leaf (logs win)
    void log(int x, int y, int z) { b[{ x, y, z }] = false; }
    void leaf(int x, int y, int z) { auto it = b.find({ x, y, z }); if (it == b.end()) b[{ x, y, z }] = true; }
    // logs along a line, every step sharing a face with the one before (no diagonal gaps)
    void line(double ax, double ay, double az, double bx, double by, double bz) {
        int n = (int)std::ceil(std::max({ std::fabs(bx - ax), std::fabs(by - ay), std::fabs(bz - az) }) * 2) + 1;
        int px = (int)std::lround(ax), py = (int)std::lround(ay), pz = (int)std::lround(az); log(px, py, pz);
        for (int k = 1; k <= n; k++) {
            double t = (double)k / n;
            int x = (int)std::lround(ax + (bx - ax) * t), y = (int)std::lround(ay + (by - ay) * t), z = (int)std::lround(az + (bz - az) * t);
            while (px != x || py != y || pz != z) {   // one axis at a time: up first (branches rise), then sideways
                if (py != y) py += y > py ? 1 : -1; else if (px != x) px += x > px ? 1 : -1; else pz += z > pz ? 1 : -1;
                log(px, py, pz);
            }
        }
    }
    // a lump of leaves: an ellipsoid, its edge thinned by fullness
    void blob(double cx, double cy, double cz, double rx, double ry, float fullness, Rng& r, int minY = 1) {
        int ix = (int)std::ceil(rx), iy = (int)std::ceil(ry);
        for (int dy = -iy; dy <= iy; dy++) for (int dz = -ix; dz <= ix; dz++) for (int dx = -ix; dx <= ix; dx++) {
            int x = (int)std::lround(cx) + dx, y = (int)std::lround(cy) + dy, z = (int)std::lround(cz) + dz;
            if (y < minY) continue;
            double ex = (x - cx) / rx, ey = (y - cy) / ry, ez = (z - cz) / rx, d = ex * ex + ey * ey + ez * ez;
            if (d > 1.0 + 0.25 * r.f()) continue;
            if (d > 0.55 && r.f() > fullness + (1 - d) * 0.6) continue;   // (gaps toward the edge, fewer the fuller)
            leaf(x, y, z);
        }
    }
};
} // namespace

int treeCrown(TreeKind k, int h) {
    switch (k) {
    case TreeKind::Round: return (int)std::lround(std::clamp(h * 0.38, 2.0, 4.5));
    case TreeKind::Pine: return (int)std::lround(std::clamp(h * 0.3, 1.5, 3.5));
    case TreeKind::Slim: return h >= 8 ? 2 : 1;
    case TreeKind::Giant: return (int)std::lround(std::clamp(h * 0.45, 3.0, 8.0));
    case TreeKind::Bush: return (int)std::lround(std::clamp(0.8 + h * 0.35, 1.2, 3.0));
    case TreeKind::Dead: return (int)std::lround(std::clamp(h * 0.3, 1.0, 4.0));
    case TreeKind::Twisted: return (int)std::lround(std::clamp(h * 0.45, 2.5, 5.0)) + 1;
    default: return 2;
    }
}

void growTree(TreeKind k, int h, float fullness, uint32_t seed, std::vector<TreeBlock>& out) {
    out.clear(); Rng r(seed); Grower g; h = std::max(1, h); fullness = std::clamp(fullness, 0.f, 1.f);
    const double PI = 3.14159265358979;
    switch (k) {
    case TreeKind::Round: {
        for (int y = 0; y < h; y++) g.log(0, y, 0);
        double rr = std::clamp(h * 0.38, 2.0, 4.5);
        g.blob(0, h - 1 + rr * 0.25, 0, rr, rr * 0.85, fullness, r, std::max(1, h / 3));
        break;
    }
    case TreeKind::Pine: {
        for (int y = 0; y < h; y++) g.log(0, y, 0);
        double r0 = std::clamp(h * 0.3, 1.5, 3.5); int y0 = std::max(1, (int)std::lround(h * 0.25));
        for (int y = y0; y <= h; y++) {
            double t = (double)(h - y) / std::max(1, h - y0), rad = r0 * t + 0.35;
            if ((h - y) % 2 == 1) rad *= 0.65;   // (rings: every other layer tucked in)
            int ir = (int)std::ceil(rad);
            for (int dz = -ir; dz <= ir; dz++) for (int dx = -ir; dx <= ir; dx++) {
                double d = dx * dx + dz * dz; if (d > rad * rad + 0.5) continue;
                if (d > rad * rad * 0.6 && r.f() > fullness + 0.1) continue;
                g.leaf(dx, y, dz);
            }
        }
        g.leaf(0, h, 0); g.leaf(0, h + 1, 0);
        break;
    }
    case TreeKind::Slim: {
        for (int y = 0; y < h; y++) g.log(0, y, 0);
        double rx = h >= 8 ? 2.0 : 1.5, ry = std::clamp(h * 0.3, 1.8, 3.2);
        g.blob(0, h - ry * 0.45, 0, rx, ry, fullness, r, std::max(1, h / 2));
        break;
    }
    case TreeKind::Giant: {
        bool thick = h >= 9; int w = thick ? 2 : 1;
        for (int y = 0; y < h; y++) for (int dx = 0; dx < w; dx++) for (int dz = 0; dz < w; dz++) g.log(dx, y, dz);
        double cx = (w - 1) * 0.5, cz = (w - 1) * 0.5;
        if (thick) for (int k2 = 0; k2 < 4; k2++) if (r.f() < 0.6) { int sx = k2 == 0 ? -1 : k2 == 1 ? 2 : r.i(0, 1), sz = k2 == 2 ? -1 : k2 == 3 ? 2 : r.i(0, 1); g.log(sx, 0, sz); }   // roots
        int nb = r.i(3, 5); double a0 = r.f() * 2 * PI;
        for (int b = 0; b < nb; b++) {
            double a = a0 + b * 2 * PI / nb + (r.f() - 0.5) * 0.8, by = h * (0.5 + 0.35 * r.f()), len = h * (0.28 + 0.15 * r.f());
            double ex = cx + std::cos(a) * len, ez = cz + std::sin(a) * len, ey = by + len * 0.55;
            g.line(cx, by, cz, ex, ey, ez);
            double br = std::clamp(len * 0.55, 1.8, 3.2); g.blob(ex, ey + 0.8, ez, br, br * 0.75, fullness, r, 2);
        }
        double cr = std::clamp(h * 0.3, 3.0, 5.5); g.blob(cx, h - 1 + cr * 0.3, cz, cr, cr * 0.75, fullness, r, h / 2);
        break;
    }
    case TreeKind::Bush: {
        double rr = std::clamp(0.8 + h * 0.35, 1.2, 3.0);
        if (h >= 4) g.log(0, 0, 0);
        g.blob(0, rr * 0.55 - 0.3, 0, rr, rr * 0.7, std::max(fullness, 0.6f), r, 0);
        break;
    }
    case TreeKind::Dead: {
        for (int y = 0; y < h; y++) g.log(0, y, 0);
        int nb = r.i(2, 4); double a0 = r.f() * 2 * PI;
        for (int b = 0; b < nb; b++) {
            double a = a0 + b * 2 * PI / nb + (r.f() - 0.5) * 0.9, by = h * (0.45 + 0.45 * r.f()), len = std::clamp(h * (0.2 + 0.2 * r.f()), 1.5, 4.5);
            g.line(0, by, 0, std::cos(a) * len, by + len * (0.6 + 0.6 * r.f()), std::sin(a) * len);
        }
        if (h >= 5 && r.f() < 0.6) { double a = r.f() * 2 * PI; g.line(0, h - 1, 0, std::cos(a) * 1.4, h + 1.2, std::sin(a) * 1.4); }   // the top split in two
        break;
    }
    case TreeKind::Twisted: {
        double a = r.f() * 2 * PI, lx = std::cos(a), lz = std::sin(a); int x = 0, z = 0;
        int every = r.i(2, 3);
        for (int y = 0; y < h; y++) {
            g.log(x, y, z);
            if (y >= 2 && y < h - 1 && (y % every) == 0) {   // lean: step sideways (the step joined to the trunk by a face)
                int sx = 0, sz = 0;
                if (r.f() < std::fabs(lx) / (std::fabs(lx) + std::fabs(lz) + 1e-9)) sx = lx > 0 ? 1 : -1; else sz = lz > 0 ? 1 : -1;
                x += sx; z += sz; g.log(x, y, z);
                if (r.f() < 0.35) { a += (r.f() - 0.5) * 1.2; lx = std::cos(a); lz = std::sin(a); }   // (and it wanders a little)
            }
        }
        double R = std::clamp(h * 0.45, 2.5, 5.0); int ir = (int)std::ceil(R) + 1, top = h - 1;
        for (int dz = -ir; dz <= ir; dz++) for (int dx = -ir; dx <= ir; dx++) {
            double d = std::sqrt((double)dx * dx + dz * dz); if (d > R + 0.3 * r.f()) continue;
            if (d > R * 0.7 && r.f() > fullness + 0.1) continue;
            g.leaf(x + dx, top + 1, z + dz);
            if (d < R * 0.65) g.leaf(x + dx, top + 2, z + dz);
            if (d < R * 0.3) g.leaf(x + dx, top + 3, z + dz);
            if (d > R - 1.3 && r.f() < 0.45) { int hang = r.i(1, 3); for (int k2 = 1; k2 <= hang; k2++) if (top + 1 - k2 >= 1) g.leaf(x + dx, top + 1 - k2, z + dz); }   // hanging down from the edge
        }
        break;
    }
    default: g.log(0, 0, 0); break;
    }
    out.reserve(g.b.size());
    for (auto& kv : g.b) out.push_back({ kv.first[0], kv.first[1], kv.first[2], kv.second });
}

namespace {
struct Ctx {
    const World& w; const ForestSettings& s; BlockId logId, leafId; std::vector<BlockId> groundIds;
    Ctx(const World& w_, const ForestSettings& s_) : w(w_), s(s_) {
        logId = w.reg.find(s.logBlock); leafId = w.reg.find(s.leavesBlock);
        for (const std::string& n : s.ground) { BlockId b = w.reg.find(n); if (b) groundIds.push_back(b); }
    }
    bool treePart(BlockId v) const { BlockId t = typeOf(v); return v != AIR && ((logId && t == logId) || (leafId && t == leafId)); }
    bool open(BlockId v) const {   // air, or something a tree may grow through (plants: not solid, not liquid)
        if (v == AIR) return true; const BlockDef& d = w.reg.get(v); return !d.solid && !d.liquid;
    }
    // the ground in this column near y: the top of a solid block with room above (trees' own blocks don't count); INT_MIN: none
    int groundAt(int x, int z, int yTop, int yBot) const {
        for (int y = yTop; y >= yBot; y--) {
            BlockId v = w.get(x, y, z); if (v == AIR || treePart(v)) continue;
            const BlockDef& d = w.reg.get(v); if (d.liquid) return INT32_MIN;   // (water: no trees in it)
            if (!d.solid) continue;
            return open(w.get(x, y + 1, z)) ? y : INT32_MIN;
        }
        return INT32_MIN;
    }
    bool groundOk(BlockId v) const {
        if (groundIds.empty()) return true;
        BlockId t = typeOf(v); for (BlockId g : groundIds) if (t == g) return true; return false;
    }
    bool trunkNear(int x, int y, int z, int sp) const {   // another tree's trunk (this setup's log block) closer than the spacing
        if (!logId || sp <= 1) return false;
        for (int dz = -(sp - 1); dz <= sp - 1; dz++) for (int dx = -(sp - 1); dx <= sp - 1; dx++) {
            if (dx * dx + dz * dz >= sp * sp) continue;
            for (int dy = -1; dy <= 3; dy++) if (typeOf(w.get(x + dx, y + dy, z + dz)) == logId) return true;
        }
        return false;
    }
};
} // namespace

std::vector<TreeSpot> planForest(const World& w, const ForestSettings& s, I3 c, uint32_t seed) {
    std::vector<TreeSpot> out; Ctx cx(w, s);
    std::vector<TreeKind> kinds; for (int k = 0; k < (int)TreeKind::COUNT; k++) if (s.has((TreeKind)k)) kinds.push_back((TreeKind)k);
    if (kinds.empty()) kinds.push_back(TreeKind::Round);
    int R = std::clamp(s.radius, 0, 48), sp = std::clamp(s.spacing, 1, 24), lo = std::clamp(std::min(s.minHeight, s.maxHeight), 1, 64), hi = std::clamp(std::max(s.minHeight, s.maxHeight), 1, 64);
    double maxSlope = std::tan(std::clamp((double)s.maxSlope, 0.0, 89.0) * 3.14159265358979 / 180);
    int yTop = c.y + R + 6, yBot = c.y - R - 10;
    auto tryAt = [&](int x, int z, uint32_t h, bool bush, bool forced) {
        int gy = cx.groundAt(x, z, yTop, yBot); if (gy == INT32_MIN) return;
        if (!cx.groundOk(w.get(x, gy, z))) return;
        double steep = 0;   // the ground's slope: heights two blocks away each way (a missing one - a ledge's edge - doesn't count)
        for (int k = 0; k < 4; k++) {
            int nx = x + (k == 0 ? 2 : k == 1 ? -2 : 0), nz = z + (k == 2 ? 2 : k == 3 ? -2 : 0);
            int ny = cx.groundAt(nx, nz, gy + 6, gy - 6); if (ny == INT32_MIN) continue;
            steep = std::max(steep, std::abs(ny - gy) / 2.0);
        }
        if (steep > maxSlope + 1e-9 && !forced) return;
        int need = bush ? 2 : sp;
        for (const TreeSpot& t : out) { int dx = t.base.x - x, dz = t.base.z - z; int m = (bush || t.kind == TreeKind::Bush) ? 2 : sp; if (dx * dx + dz * dz < m * m) return; }
        if (cx.trunkNear(x, gy + 1, z, need)) return;
        Rng r(h ^ 0x51ed27u);
        TreeSpot t; t.base = { x, gy + 1, z }; t.seed = mix(h + 0x9e3779b9u);
        if (bush) { t.kind = TreeKind::Bush; t.height = r.i(2, 3); }
        else { t.kind = kinds[r.next() % kinds.size()]; t.height = r.i(lo, hi); }
        out.push_back(t);
    };
    if (R == 0) { tryAt(c.x, c.z, hash3(c.x, c.z, seed), false, true); return out; }   // size 0: one tree, right where you click
    int cell = std::max(2, sp);
    auto fdiv = [](int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
    for (int gz = fdiv(c.z - R, cell); gz <= fdiv(c.z + R, cell); gz++) for (int gx = fdiv(c.x - R, cell); gx <= fdiv(c.x + R, cell); gx++) {
        uint32_t h = hash3(gx, gz, seed);
        int x = gx * cell + (int)(mix(h ^ 0xabcdu) % (uint32_t)cell), z = gz * cell + (int)(mix(h ^ 0x1234u) % (uint32_t)cell);
        if ((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z) > R * R) continue;
        double roll = (h & 0xFFFF) / 65536.0;
        if (roll < s.density) tryAt(x, z, h, false, false);
        else if (s.undergrowth > 0 && (mix(h ^ 0x777u) & 0xFFFF) / 65536.0 < s.undergrowth * 0.6) {
            int bx = x + (int)(mix(h ^ 0x31u) % 3) - 1, bz = z + (int)(mix(h ^ 0x32u) % 3) - 1;   // (a little off the grid)
            tryAt(bx, bz, mix(h ^ 0x99u), true, false);
        }
    }
    return out;
}

std::vector<Edit> forestEdits(const World& w, const ForestSettings& s, const std::vector<TreeSpot>& spots) {
    Ctx cx(w, s); std::vector<Edit> out; if (!cx.logId && !cx.leafId) return out;
    std::map<std::array<int, 3>, size_t> at; std::vector<TreeBlock> tb;
    for (const TreeSpot& t : spots) {
        growTree(t.kind, t.height, s.fullness, t.seed, tb);
        bool blocked = false;   // the trunk runs into something built: no tree there at all (not half of one)
        for (const TreeBlock& b : tb) if (!b.leaf && b.dy < 3) { BlockId v = w.get(t.base.x + b.dx, t.base.y + b.dy, t.base.z + b.dz); if (!cx.open(v) && !cx.treePart(v)) { blocked = true; break; } }
        if (blocked) continue;
        for (const TreeBlock& b : tb) {
            int x = t.base.x + b.dx, y = t.base.y + b.dy, z = t.base.z + b.dz;
            BlockId want = b.leaf ? cx.leafId : cx.logId; if (!want) continue;
            BlockId v = w.get(x, y, z);
            auto it = at.find({ x, y, z });
            if (it != at.end()) { if (!b.leaf && out[it->second].after == cx.leafId) out[it->second].after = want; continue; }   // (two trees overlap: logs win)
            bool ok = b.leaf ? v == AIR : (cx.open(v) || (cx.leafId && typeOf(v) == cx.leafId));
            if (!ok) continue;
            at[{ x, y, z }] = out.size(); out.push_back({ x, y, z, v, want });
        }
    }
    return out;
}

std::vector<Edit> clearTreesEdits(const World& w, const ForestSettings& s, I3 c) {
    Ctx cx(w, s); std::vector<Edit> out; int R = std::clamp(s.radius, 0, 48);
    for (int y = c.y - 4; y <= c.y + 48; y++) for (int z = c.z - R; z <= c.z + R; z++) for (int x = c.x - R; x <= c.x + R; x++) {
        if ((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z) > R * R + R) continue;
        BlockId v = w.get(x, y, z); if (cx.treePart(v)) out.push_back({ x, y, z, v, AIR });
    }
    return out;
}

std::vector<ForestSettings> builtinForests() {
    auto bit = [](std::initializer_list<TreeKind> l) { uint32_t m = 0; for (TreeKind k : l) m |= 1u << (int)k; return m; };
    std::vector<ForestSettings> v;
    { ForestSettings f; f.name = "Mixed woods"; f.kinds = bit({ TreeKind::Round, TreeKind::Pine }); f.undergrowth = 0.15f; v.push_back(f); }
    { ForestSettings f; f.name = "Pine hills"; f.kinds = bit({ TreeKind::Pine }); f.minHeight = 7; f.maxHeight = 14; f.density = 0.6f; f.maxSlope = 45; v.push_back(f); }
    { ForestSettings f; f.name = "Birch grove"; f.kinds = bit({ TreeKind::Slim }); f.minHeight = 6; f.maxHeight = 10; f.density = 0.55f; f.spacing = 2; v.push_back(f); }
    { ForestSettings f; f.name = "Tallon jungle"; f.kinds = bit({ TreeKind::Giant, TreeKind::Twisted, TreeKind::Round }); f.minHeight = 8; f.maxHeight = 16; f.density = 0.7f; f.spacing = 4;
      f.undergrowth = 0.5f; f.fullness = 0.95f; f.ground = { "grass", "dirt" }; f.radius = 12; v.push_back(f); }
    { ForestSettings f; f.name = "Dead swamp"; f.kinds = bit({ TreeKind::Dead, TreeKind::Twisted }); f.minHeight = 4; f.maxHeight = 9; f.density = 0.25f; f.spacing = 4;
      f.fullness = 0.6f; f.ground = { "grass", "dirt", "sand" }; v.push_back(f); }
    { ForestSettings f; f.name = "Shrubland"; f.kinds = bit({ TreeKind::Bush }); f.minHeight = 2; f.maxHeight = 4; f.density = 0.5f; f.spacing = 2; v.push_back(f); }
    return v;
}

bool saveForests(const std::string& path, const std::vector<ForestSettings>& v) {
    SafeOut o(path); if (!o) return false;
    o << "# forest tool presets\n";
    for (const ForestSettings& f : v) {
        o << "forest " << f.name << "\n  log " << f.logBlock << "\n  leaves " << f.leavesBlock << "\n  kinds ";
        bool first = true; for (int k = 0; k < (int)TreeKind::COUNT; k++) if (f.has((TreeKind)k)) { o << (first ? "" : ";") << treeKindInfo((TreeKind)k).name; first = false; }
        o << "\n  height " << f.minHeight << " " << f.maxHeight << "\n  density " << f.density << "\n  spacing " << f.spacing << "\n  radius " << f.radius << "\n  ground ";
        for (size_t i = 0; i < f.ground.size(); i++) o << (i ? ";" : "") << f.ground[i];
        o << "\n  slope " << f.maxSlope << "\n  undergrowth " << f.undergrowth << "\n  fullness " << f.fullness << "\nend\n";
    }
    return o.done();
}

bool loadForests(const std::string& path, std::vector<ForestSettings>& v) {
    std::ifstream in(path); if (!in) return false;
    v.clear(); std::string line; ForestSettings cur; bool open = false;
    auto split = [](const std::string& s) { std::vector<std::string> r; std::string t; std::istringstream ss(s); while (std::getline(ss, t, ';')) { while (!t.empty() && t[0] == ' ') t.erase(0, 1); while (!t.empty() && (t.back() == ' ' || t.back() == '\r')) t.pop_back(); if (!t.empty()) r.push_back(t); } return r; };
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        size_t a = line.find_first_not_of(' '); if (a == std::string::npos || line[a] == '#') continue;
        line = line.substr(a); size_t sp = line.find(' ');
        std::string key = line.substr(0, sp), val = sp == std::string::npos ? "" : line.substr(sp + 1);
        if (key == "forest") { cur = ForestSettings{}; cur.name = val; cur.ground.clear(); open = true; continue; }
        if (!open) continue;
        std::istringstream vs(val);
        if (key == "end") { v.push_back(cur); open = false; }
        else if (key == "log") cur.logBlock = val;
        else if (key == "leaves") cur.leavesBlock = val;
        else if (key == "kinds") { cur.kinds = 0; for (const std::string& n : split(val)) for (int k = 0; k < (int)TreeKind::COUNT; k++) if (n == treeKindInfo((TreeKind)k).name) cur.kinds |= 1u << k; }
        else if (key == "height") vs >> cur.minHeight >> cur.maxHeight;
        else if (key == "density") vs >> cur.density;
        else if (key == "spacing") vs >> cur.spacing;
        else if (key == "radius") vs >> cur.radius;
        else if (key == "ground") cur.ground = split(val);
        else if (key == "slope") vs >> cur.maxSlope;
        else if (key == "undergrowth") vs >> cur.undergrowth;
        else if (key == "fullness") vs >> cur.fullness;
    }
    return true;
}

} // namespace mc
