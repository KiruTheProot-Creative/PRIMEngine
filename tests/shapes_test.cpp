// Shape tests: rotations, every shape closed and facing outward, hidden sides between shapes,
// walking up stairs and ramps, aiming past thin shapes, automatic placement rotation, loading old saves.
#include "../src/world/mesher.h"
#include "../src/world/shapes.h"
#include "../src/world/smooth.h"
#include "../src/world/lod.h"
#include <map>
#include <random>
#include <tuple>
#include "../src/game/game.h"
#include "../src/game/demo.h"
#include "../src/game/ledge.h"
#include "../src/core/noise.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <set>
using namespace mc;
int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } else { printf("ok:   " __VA_ARGS__); printf("\n"); } } while (0)

static size_t tris(const MeshData& m) { return m.i.size() / 3; }
static World* flatWorld(const BlockRegistry& r) {
    World* w = new World(r); w->gen.kind = Generator::Flat; w->gen.layers = { { r.find("stone"), 4 } };
    w->stream({ 0, 0, 0 }, 3, 2, 100000); return w;
}

static PlayerRules firstSpeeds() { PlayerRules r; r.walkSpeed = 4.32f; r.sprintSpeed = 5.61f; return r; }   // (the collision tests walk a set time at the first speeds)
static const PlayerRules kFirstSpeeds = firstSpeeds();
int main() {
    auto t0 = std::chrono::steady_clock::now();
    const Shapes& S = Shapes::get();
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CHECK(S.count() > 90, "%d shapes in %zu categories, prepared in all 24 rotations in %.0f ms", S.count() - 1, S.categories().size(), ms);

    // rotations
    { std::set<std::vector<int>> seen; bool idFirst = true;
      for (int r = 0; r < 24; r++) { std::vector<int> k; for (int f = 0; f < 6; f++) k.push_back(Shapes::sideAfter(r, f)); seen.insert(k); if (r == 0) for (int f = 0; f < 6; f++) idFirst &= k[f] == f; }
      CHECK(seen.size() == 24 && idFirst, "24 different rotations, number 0 changes nothing");
      bool closed = true; for (int r = 0; r < 24; r++) for (int a = 0; a < 3; a++) { int q = r; for (int i = 0; i < 4; i++) q = Shapes::turn(q, a); closed &= q == r; }
      CHECK(closed, "four quarter turns around any axis come back to the start");
      int r = Shapes::rotFor(F_PZ, F_PX, F_PY, F_NY); CHECK(r >= 0 && Shapes::sideAfter(r, F_PZ) == F_PX && Shapes::sideAfter(r, F_PY) == F_NY, "rotation found by two directions"); }

    // every shape in every rotation: inside the block, closed surface, all triangles facing outwards
    { int bad = 0, badW = 0, badBox = 0; std::string worst;
      for (int s = 1; s < S.count(); s++) for (int r = 0; r < 24; r++) {
        const ShapeVariant& v = S.variant(s, r); double sum[3] = {}; size_t n = 0;
        for (int g = 0; g < 7; g++) for (const STri& t : v.tris[g]) {
            n++;
            float e1[3], e2[3], c[3]; for (int k = 0; k < 3; k++) { e1[k] = t.p[1][k] - t.p[0][k]; e2[k] = t.p[2][k] - t.p[0][k]; }
            c[0] = e1[1] * e2[2] - e1[2] * e2[1]; c[1] = e1[2] * e2[0] - e1[0] * e2[2]; c[2] = e1[0] * e2[1] - e1[1] * e2[0];
            if (c[0] * t.fn[0] + c[1] * t.fn[1] + c[2] * t.fn[2] <= 0) badW++;
            for (int k = 0; k < 3; k++) { sum[k] += c[k] * 0.5; for (int q = 0; q < 3; q++) if (t.p[k][q] < -1e-4f || t.p[k][q] > 1 + 1e-4f) badBox++; }
        }
        if (!S.info(s).twoSided && std::sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]) > 1e-3) { bad++; if (r == 0) { worst += S.info(s).key + " "; } }
        if (n == 0 || v.boxes.empty()) { bad++; worst = S.info(s).key + " (empty)"; }
      }
      CHECK(bad == 0, "every solid shape is closed (%d bad%s%s)", bad, bad ? ", e.g. " : "", worst.c_str());
      CHECK(badW == 0 && badBox == 0, "all triangles face outward and stay inside the block (%d / %d bad)", badW, badBox); }

    int HALF = S.find("half"), RAMP = S.find("ramp"), STAIRS = S.find("stairs"), POLE = S.find("pole4");
    { const ShapeVariant& f = S.variant(Shapes::FULL, 0); bool all = true; for (bool b : f.full) all &= b; CHECK(all, "full block covers all 6 sides");
      const ShapeVariant& h = S.variant(HALF, 0); CHECK(h.full[F_NY] && !h.full[F_PY] && !h.full[F_PX] && h.mask[F_PX].count() == 128, "half block: bottom full, side half covered (%zu/256)", h.mask[F_PX].count());
      const ShapeVariant& r = S.variant(RAMP, 0); CHECK(r.full[F_NY] && r.full[F_PZ] && r.mask[F_NZ].none() && r.mask[F_PX].count() > 100 && r.mask[F_PX].count() < 156, "ramp: bottom and back full, front open, sides triangles"); }

    // hidden faces between shapes
    {
        BlockRegistry reg; registerBuiltinBlocks(reg); BlockId stone = reg.find("stone");
        World w(reg); w.gen.kind = Generator::Void; for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) for (int z = -1; z <= 1; z++) w.loadChunk({ x, y, z });
        auto meshTris = [&] { MeshInput in; gatherInput(w, { 0, 0, 0 }, in); ChunkMesh m; buildMesh(reg, in, m); return tris(m.opaque); };
        w.set(5, 5, 5, makeBlock(stone, HALF)); size_t one = meshTris();
        w.set(6, 5, 5, makeBlock(stone, HALF)); size_t two = meshTris();
        CHECK(one == 12 && two == 20, "two half blocks side by side hide the sides between them (%zu, %zu triangles)", one, two);
        w.set(5, 4, 5, stone); size_t three = meshTris();
        CHECK(three == 20 - 2 + 10, "stone under a half block: its top and the half block's bottom are hidden (%zu)", three);
        w.set(7, 5, 5, stone); size_t four = meshTris();
        CHECK(four == three - 2 + 12, "stone beside a half block keeps its side (only half covered) (%zu)", four);
        w.set(5, 5, 6, makeBlock(stone, POLE)); size_t five = meshTris(); w.set(5, 5, 6, AIR);
        CHECK(five > four && five < four + 80, "a pole renders (%zu triangles)", five - four);
    }

    // walking: up a half block, up stairs, up a ramp; blocked by a pole only where it is
    {
        BlockRegistry reg; registerBuiltinBlocks(reg); BlockId stone = reg.find("stone");
        World* w = flatWorld(reg);
        auto walk = [&](V3 start, double secs) { Player p; p.feet = start; p.flying = false; p.yaw = 0; p.onGround = true; Controls c; c.forward = true;
            V3 r = p.feet; for (int i = 0; i < (int)(secs * 60); i++) { p.update(*w, c, 1.0 / 60, kFirstSpeeds); r.z = p.feet.z; r.x = p.feet.x; r.y = std::max(r.y, p.feet.y); } return r; };   // y: highest point reached
        w->set(0, 0, 3, makeBlock(stone, HALF));
        V3 a = walk({ 0.5, 0, 0.5 }, 0.8); CHECK(a.y > 0.49 && a.z > 3.2, "walks up onto a half block (y = %.2f, z = %.2f)", a.y, a.z);
        int rs = Shapes::placeRot(S.info(STAIRS).place, F_PY, F_PZ, false);
        for (int z = 10; z < 13; z++) { w->set(2, z - 10, z, makeBlock(stone, STAIRS, rs)); for (int y = 0; y < z - 10; y++) w->set(2, y, z, stone); }
        V3 b = walk({ 2.5, 0, 8.5 }, 2.5); CHECK(b.y > 2.9, "walks up three stairs (y = %.2f)", b.y);
        int rr = Shapes::placeRot(S.info(RAMP).place, F_PY, F_PZ, false);
        for (int z = 20; z < 23; z++) { w->set(-3, z - 20, z, makeBlock(stone, RAMP, rr)); for (int y = 0; y < z - 20; y++) w->set(-3, y, z, stone); }
        V3 c = walk({ -2.5, 0, 18.5 }, 2.5); CHECK(c.y > 2.9, "walks up a ramp (y = %.2f)", c.y);
        w->set(5, 0, 3, makeBlock(stone, POLE)); w->set(5, 1, 3, makeBlock(stone, POLE));
        V3 d = walk({ 5.5, 0, 0.5 }, 1.0); V3 e = walk({ 5.0, 0, 0.5 }, 1.0);
        CHECK(d.z < 3.4 && e.z > 4, "a 4 px pole blocks the middle (z %.2f) but not its edge (z %.2f)", d.z, e.z);
        Hit h; bool hit = w->raycast({ 5.1, 1.5, 0.5 }, { 0, 0, 1 }, 8, h);
        w->set(5, 1, 6, stone); hit = w->raycast({ 5.1, 1.5, 0.5 }, { 0, 0, 1 }, 8, h);
        CHECK(hit && h.z == 6, "aiming past the pole hits the block behind (z = %d)", h.z);
        hit = w->raycast({ 5.5, 1.5, 0.5 }, { 0, 0, 1 }, 8, h);
        CHECK(hit && h.z == 3 && std::fabs(h.pz - (3.5 - 0.125 * std::cos(0.3927))) < 1e-4 && h.nz == -1, "aiming at the pole hits its surface (z = %.3f)", h.pz);
        delete w;
    }

    // slopes are slopes: walking up a ramp he rises evenly, the ray lands on its real surface; too steep a side isn't floor; ledges on any shape
    {
        BlockRegistry reg; registerBuiltinBlocks(reg); BlockId stone = reg.find("stone"); World* w = flatWorld(reg);
        int rr = Shapes::placeRot(S.info(RAMP).place, F_PY, F_PZ, false); for (int z = 4; z < 7; z++) for (int x = 0; x < 2; x++) { w->set(x, z - 4, z, makeBlock(stone, RAMP, rr)); for (int y = 0; y < z - 4; y++) w->set(x, y, z, stone); }
        for (double px : { 0.5, 1.0 }) {   // (in the middle of a block, and with one foot on each of two)
            Player p; p.feet = { px, 0, 2.5 }; p.flying = false; p.yaw = 0; p.onGround = true; Controls c; c.forward = true; double worst = 0, off = 0, last = 0, top = 0; bool air = false;
            for (int i = 0; i < 300 && p.feet.z < 6.9; i++) { p.update(*w, c, 1.0 / 60, kFirstSpeeds); top = std::max(top, p.feet.y); if (p.feet.z > 4 && p.feet.z < 6.6) { off = std::max(off, std::fabs(p.feet.y - (p.feet.z + p.halfW - 4))); worst = std::max(worst, p.feet.y - last); air |= !p.onGround; } last = p.feet.y; }
            CHECK(off < 0.01 && worst < 0.09 && !air && top > 2.99, "a ramp is walked up evenly (off its line by %.4f at most, %.3f up a frame, top %.2f)", off, worst, top);
            c.forward = false; c.back = true; double off2 = 0; bool hop = false; for (int i = 0; i < 90; i++) { p.update(*w, c, 1.0 / 60, kFirstSpeeds); if (p.feet.z > 4 && p.feet.z < 6.6) { off2 = std::max(off2, std::fabs(p.feet.y - (p.feet.z + p.halfW - 4))); hop |= !p.onGround; } }
            CHECK(off2 < 0.08 && !hop, "... and down it without hopping (a frame behind at most) (%.4f)", off2);
        }
        Hit h; bool ok = w->raycast({ 0.5, 5, 4.3 }, { 0, -1, 0 }, 10, h); V3 n = hitNormal(h);
        CHECK(ok && std::fabs(h.py - 0.3) < 1e-6 && std::fabs(n.y - 0.70711) < 1e-4 && std::fabs(n.z + 0.70711) < 1e-4, "a ray meets the ramp's real surface (y %.3f)", h.py);
        CHECK(!w->boxFree({ 0.5, 0.3, 4.6 }, 0.05, 0.1) && w->boxFree({ 0.5, 0.75, 4.6 }, 0.05, 0.1), "something small inside a ramp is inside it; above it is free");
        int SPIKE = S.find("spike"), BALL = S.find("ball"); w->set(8, 0, 8, makeBlock(stone, SPIKE));
        { Player p; p.feet = { 8.5, 0, 6.5 }; p.flying = false; p.yaw = 0; p.onGround = true; Controls c; c.forward = true; double top = 0; for (int i = 0; i < 60; i++) { p.update(*w, c, 1.0 / 60, kFirstSpeeds); top = std::max(top, p.feet.y); } CHECK(top < 0.61, "a spike isn't climbed by walking into it (%.2f)", top); }
        w->set(12, 0, 8, makeBlock(stone, BALL)); { Player p; p.feet = { 12.95, 1.5, 8.5 }; p.flying = false; p.onGround = false; Controls c; for (int i = 0; i < 240; i++) p.update(*w, c, 1.0 / 60, kFirstSpeeds); CHECK(p.onGround && p.feet.y < 1.01, "dropped beside a ball's top he ends on the ground or on it (%.2f)", p.feet.y); }
        // a ledge: half a block on top of a wall, a round pillar's top, a diagonal wall
        for (int x = 18; x < 21; x++) { w->set(x, 0, 6, stone); w->set(x, 1, 6, stone); w->set(x, 2, 6, makeBlock(stone, HALF)); }
        LedgeSpot a = findLedge(*w, { 19.5, 0.6, 5.5 }, { 0, 0, 1 }, 0.3, 1.8); CHECK(a.found && std::fabs(a.edge.y - 2.5) < 1e-6 && std::fabs(a.edge.z - 6) < 1e-6, "a ledge: the half block's own top (%.2f)", a.edge.y);
        for (int y = 0; y < 2; y++) { w->set(30, y, 6, makeBlock(stone, S.find("wedge_vertical"), 0)); w->set(31, y, 6, stone); w->set(30, y, 5, stone); w->set(31, y, 5, stone); }
        LedgeSpot q = findLedge(*w, { 30.05, 0.3, 6.95 }, { 1, 0, -1 }, 0.3, 1.8);
        CHECK(q.found && std::fabs(q.normal.x + 0.7071) < 0.001 && std::fabs(q.normal.z - 0.7071) < 0.001 && w->boxFree(q.hangFeet, 0.27, 1.7), "a ledge on a diagonal wall: he faces it squarely (%.2f, %.2f)", q.normal.x, q.normal.z);
        delete w;
    }

    // automatic rotation when placing
    {
        int r = Shapes::placeRot(Place::Facing, F_PY, F_PX, false);
        CHECK(Shapes::sideAfter(r, F_PZ) == F_PX && Shapes::sideAfter(r, F_PY) == F_PY, "stairs face the way you look");
        r = Shapes::placeRot(Place::Facing, F_NY, F_PX, false); CHECK(Shapes::sideAfter(r, F_PY) == F_NY, "against a ceiling they are upside down");
        r = Shapes::placeRot(Place::Facing, F_NZ, F_PZ, true); CHECK(Shapes::sideAfter(r, F_PY) == F_NY, "on the top half of a wall too");
        r = Shapes::placeRot(Place::Axis, F_PX, F_NX, false); CHECK(Shapes::sideAfter(r, F_PY) == F_PX, "a pillar sticks out of the wall you click");
        r = Shapes::placeRot(Place::Surface, F_NZ, F_PZ, false); CHECK(Shapes::sideAfter(r, F_PX) == F_NZ, "a plane lies flat on the wall you click");
    }

    // old saves (milestone 2): 16-bit ids with the plane's facing in the top 4 bits
    {
        std::vector<uint8_t> blob = { 7, (uint8_t)(F_PZ << 4), 0x00, 0x10 };   // value 7 | F_PZ << 12, 4096 times
        Chunk c; bool ok = RegionStore::decode(blob, c, 1);
        BlockId v = c.b[0]; int r = rotOf(v);
        CHECK(ok && typeOf(v) == 7 && shapeOf(v) == 0 && Shapes::sideAfter(r, F_PX) == F_PZ, "an old plane keeps facing the same way");
        std::vector<uint8_t> blob2 = { 3, 0, 0x00, 0x10 }; Chunk c2; RegionStore::decode(blob2, c2, 1);
        CHECK(c2.b[0] == 3, "old plain blocks stay exactly the same");
        Chunk c3; for (int i = 0; i < CS3; i++) c3.b[i] = makeBlock(5, i % 97, i % 24);
        Chunk c4; CHECK(RegionStore::decode(RegionStore::encode(c3), c4) && c3.b == c4.b, "new format keeps shape and rotation");
    }

    // cloud noise: uses the whole range and wraps around without a seam
    { auto t1 = std::chrono::steady_clock::now(); const int n = 64; auto v = makeCloudNoise(n);
      double ms2 = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
      int lo[2] = { 255, 255 }, hi[2] = { 0, 0 }; double seam = 0, inner = 0;
      for (int c = 0; c < 2; c++) for (size_t i = c; i < v.size(); i += 2) { lo[c] = std::min<int>(lo[c], v[i]); hi[c] = std::max<int>(hi[c], v[i]); }
      for (int z = 0; z < n; z++) for (int y = 0; y < n; y++) {
          auto at = [&](int x) { return (int)v[(((size_t)z * n + y) * n + x) * 2]; };
          seam += std::abs(at(n - 1) - at(0)); inner += std::abs(at(n / 2) - at(n / 2 - 1)); }
      CHECK(lo[0] < 40 && hi[0] > 215 && lo[1] < 60 && hi[1] > 200, "cloud noise uses the full range (%d-%d, %d-%d), made in %.0f ms", lo[0], hi[0], lo[1], hi[1], ms2);
      CHECK(seam < inner * 1.5, "cloud noise wraps without a seam (edge step %.1f vs inside %.1f)", seam / (n * n), inner / (n * n)); }

    // mirrors: the world finds the nearest mirror surface facing the camera
    {
        BlockRegistry reg; registerBuiltinBlocks(reg); BlockDef m = reg.get(reg.find("metal")); m.name = "mirror"; m.mirror = true; BlockId mir = reg.add(m);
        World w(reg); w.gen.kind = Generator::Void; w.stream({ 0, 0, 0 }, 3, 2, 100000);
        for (int x = 0; x < 3; x++) for (int y = 0; y < 3; y++) w.set(x, y, 10, mir);
        CHECK(w.chunk({ 0, 0, 0 })->mirrors == 9, "the chunk counts its mirror blocks");
        MirrorPlane p = w.nearestMirror({ 1.5, 1.5, 4 }, { 0, 0, 1 }, 48);
        CHECK(p.valid && p.axis == 2 && p.sign == -1 && std::fabs(p.coord - 10) < 1e-9, "a mirror wall in front: its front side at z = 10 (axis %d, sign %d, %.2f)", p.axis, p.sign, p.coord);
        MirrorPlane q = w.nearestMirror({ 1.5, 1.5, 4 }, { 0, 0, -1 }, 48);
        CHECK(!q.valid, "looking away: no mirror to draw");
        MirrorPlane r = w.nearestMirror({ 1.5, 1.5, 15 }, { 0, 0, -1 }, 48);
        CHECK(r.valid && r.sign == 1 && std::fabs(r.coord - 11) < 1e-9, "from behind: its back side at z = 11");
        w.set(1, 1, 9, reg.find("stone")); w.set(0, 1, 9, reg.find("stone")); w.set(2, 1, 9, reg.find("stone"));
        for (int x = 0; x < 3; x++) for (int y : { 0, 2 }) w.set(x, y, 9, reg.find("stone"));
        CHECK(!w.nearestMirror({ 1.5, 1.5, 4 }, { 0, 0, 1 }, 48).valid, "a mirror hidden behind a wall is skipped");
    }

    // liquids: water falls into a pit, levels out, keeps its amount; springs fill things; lava + water = stone
    {
        BlockRegistry reg; registerBuiltinBlocks(reg); BlockId stone = reg.find("stone"), water = reg.find("water"), lava = reg.find("lava"), spring = reg.find("water spring");
        CHECK(water && lava && spring && reg.liquidBlock(1) == water && reg.get(lava).light == 15, "water, lava and springs exist; lava glows");
        World w(reg); w.gen.kind = Generator::Void; w.stream({ 0, 0, 0 }, 2, 2, 100000);
        auto box = [&](int x0, int y0, int z0, int x1, int y1, int z1, BlockId v) { for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) w.set(x, y, z, v); };
        auto total = [&](int kind) { int t = 0; for (auto& kv : w.chunks) for (BlockId v : kv.second->b) if (v != AIR && reg.get(v).liquid == kind && !reg.get(v).spring) t += liquidLevel(v); return t; };
        box(0, -4, 0, 12, 0, 12, stone); box(0, 1, 0, 12, 3, 0, stone); box(0, 1, 12, 12, 3, 12, stone); box(0, 1, 0, 0, 3, 12, stone); box(12, 1, 0, 12, 3, 12, stone);
        box(3, -2, 3, 5, 0, 5, AIR);                                    // a 3 x 3 pit, 3 deep
        w.liquidActive.clear();
        for (int y = 4; y <= 6; y++) w.set(4, y, 4, water);             // 3 blocks of water above it
        int before = total(1), ticks = 0;
        while (!w.liquidActive.empty() && ticks < 2000) { w.tickLiquids(); ticks++; }
        int lo = 99, hi = 0, outside = 0;
        for (int z = 3; z <= 5; z++) for (int x = 3; x <= 5; x++) { BlockId v = w.get(x, -2, z); int l = v != AIR && reg.get(v).liquid ? liquidLevel(v) : 0; lo = std::min(lo, l); hi = std::max(hi, l); }
        for (int y = 1; y <= 6; y++) for (int z = 1; z <= 11; z++) for (int x = 1; x <= 11; x++) if (w.get(x, y, z) != AIR) outside++;
        CHECK(ticks < 2000 && total(1) == before, "water keeps its amount (%d = %d) and comes to rest (%d steps)", total(1), before, ticks);
        CHECK(outside == 0 && hi - lo <= 1 && lo >= 3, "it fell into the pit and lies level at the bottom (%d..%d of 16)", lo, hi);
        // a spring fills the rest of the pit and then the area around it
        w.set(4, 2, 4, spring);
        for (int t = 0; t < 400; t++) w.tickLiquids();
        int full = 0; for (int y = -2; y <= 0; y++) for (int z = 3; z <= 5; z++) for (int x = 3; x <= 5; x++) { BlockId v = w.get(x, y, z); if (v != AIR && reg.get(v).liquid == 1 && liquidLevel(v) == 16) full++; }
        CHECK(full == 27, "a spring fills the pit to the brim (%d of 27 blocks full)", full);
        CHECK(w.liquidAt({ 4.5, -1.2, 4.5 }) == 1 && w.liquidAt({ 4.5, 6.5, 4.5 }) == 0, "you are in water inside the pit, not above it");
        // lava next to water turns into stone
        box(8, 1, 8, 8, 1, 8, lava); w.set(8, 1, 7, water);
        for (int t = 0; t < 20; t++) w.tickLiquids();
        BlockId hard = w.get(8, 1, 8);
        CHECK(hard == stone || hard == reg.find("cobblestone"), "lava touching water turns into stone");
        // blocks that are not full cubes stand in water: placed into it, filled by it, swum in, and the water stays when they go
        {
            World g(reg); g.gen.kind = Generator::Void; g.stream({ 0, 0, 0 }, 2, 2, 100000);
            for (int z = -6; z <= 6; z++) for (int x = -6; x <= 6; x++) g.set(x, 0, z, stone);
            BlockId stairs = makeBlock(stone, Shapes::get().find("stairs"), 0), full = reg.liquidBlock(1);
            g.set(1, 1, 1, makeLiquid(full, 16)); g.set(1, 1, 1, stairs);
            CHECK(wetOf(g.get(1, 1, 1)) && typeOf(g.get(1, 1, 1)) == stone && g.liquidAt({ 1.5, 1.9, 1.5 }) == 1, "stairs put into water stand in it (you swim there)");
            g.set(1, 1, 1, AIR);
            BlockId left = g.get(1, 1, 1); CHECK(left != AIR && reg.get(left).liquid == 1, "taking them out: the water stays");
            g.set(3, 1, 3, stairs); CHECK(!wetOf(g.get(3, 1, 3)), "stairs on dry land stay dry");
            g.set(1, 1, 1, AIR); g.liquidActive.clear(); g.set(2, 1, 3, makeLiquid(full, 16));
            for (int t = 0; t < 4; t++) g.tickLiquids();
            CHECK(wetOf(g.get(3, 1, 3)), "water flowing beside the stairs fills them");
            for (int z = -6; z <= 6; z++) for (int x = -6; x <= 6; x++) if (reg.get(g.get(x, 1, z)).liquid) g.set(x, 1, z, AIR);
            for (int t = 0; t < 4; t++) g.tickLiquids();
            CHECK(!wetOf(g.get(3, 1, 3)), "with the water gone they dry");
            BlockId plain = g.get(0, 0, 0); CHECK(!g.canSoak(plain) && g.canSoak(stairs), "full cubes never stand in water");
            // ... and in lava the same way
            BlockId lavaB = reg.liquidBlock(2);
            g.set(-3, 1, -3, makeLiquid(lavaB, 16)); g.set(-3, 1, -3, stairs);
            CHECK(soakOf(g.get(-3, 1, -3)) == 2 && shapeOf(g.get(-3, 1, -3)) == Shapes::get().find("stairs") && g.liquidAt({ -2.5, 1.9, -2.5 }) == 2, "stairs put into lava stand in lava (it burns there)");
            g.set(-3, 1, -3, AIR); CHECK(reg.get(g.get(-3, 1, -3)).liquid == 2, "taking them out: the lava stays");
            g.set(-3, 1, -3, AIR); g.liquidActive.clear(); g.set(-5, 1, -5, stairs); g.set(-4, 1, -5, makeLiquid(lavaB, 16));
            for (int t = 0; t < 30; t++) g.tickLiquids();
            CHECK(soakOf(g.get(-5, 1, -5)) == 2, "lava flowing beside the stairs fills them");
            g.set(-5, 1, -4, makeLiquid(full, 16));
            for (int t = 0; t < 30; t++) g.tickLiquids();
            CHECK(soakOf(g.get(-5, 1, -5)) != 2 && typeOf(g.get(-5, 1, -5)) == stone, "water touching them puts the lava out");
            {   // standing in lava they glow like it; lava touching blocks has a hot rim (its top corners there)
                Chunk* ch = g.chunk(chunkOf(-3, 1, -3)); int before = ch ? ch->emitters : 0;
                g.set(-3, 1, -3, makeLiquid(lavaB, 16)); g.set(-3, 1, -3, stairs);
                int after = ch ? ch->emitters : 0;
                CHECK(soakOf(g.get(-3, 1, -3)) == 2 && after >= before, "stairs in lava count as glowing (%d -> %d)", before, after);
                g.set(-4, 1, -3, makeLiquid(lavaB, 16)); g.liquidActive.clear();
                MeshInput in; ChunkMesh cm; bool got = gatherInput(g, chunkOf(-4, 1, -3), in); if (got) buildMesh(reg, in, cm);
                int rimCorners = 0, topCorners = 0;
                for (const Vtx& vx : cm.opaque.v) if (std::fabs(vx.layer - (reg.get(lavaB).tex[F_PY] + 16384.f * 4)) < 0.5f && faceOf(vx) == F_PY) { topCorners++; if (aoOf(vx) < 0.5f) rimCorners++; }
                CHECK(got && topCorners > 0 && rimCorners > 0, "lava next to the stairs: a hot rim on its top (%d of %d corners)", rimCorners, topCorners);
            }
        }
        // flowing on a flat floor spreads out thin and stops (no endless flowing)
        World f(reg); f.gen.kind = Generator::Void; f.stream({ 0, 0, 0 }, 2, 2, 100000);
        for (int z = -20; z <= 20; z++) for (int x = -20; x <= 20; x++) f.set(x, 0, z, stone);
        f.liquidActive.clear(); f.set(0, 1, 0, water);
        int t2 = 0; while (!f.liquidActive.empty() && t2 < 3000) { f.tickLiquids(); t2++; }
        int cells = 0, sum = 0; for (int z = -20; z <= 20; z++) for (int x = -20; x <= 20; x++) { BlockId v = f.get(x, 1, z); if (v != AIR) { cells++; sum += liquidLevel(v); } }
        CHECK(t2 < 3000 && sum == 16 && cells > 4, "one block of water on flat ground spreads into a thin puddle and stops (%d blocks, %d steps)", cells, t2);
        // the full pit as a mesh: only the water's top shows (sides touch stone, inside faces are hidden), drawn see-through
        MeshInput in; gatherInput(w, { 0, -1, 0 }, in); ChunkMesh cm; buildMesh(reg, in, cm);
        CHECK(cm.water.v.empty(), "deep inside the full pit no water faces are drawn (all hidden)");
        MeshInput in0; gatherInput(w, { 0, 0, 0 }, in0); ChunkMesh cm0; buildMesh(reg, in0, cm0);
        int tops = 0; for (auto& v : cm0.water.v) if (faceOf(v) == F_PY) tops++;
        CHECK(tops > 0 && cm0.opaque.v.size() > 0, "the water's surface is drawn see-through, on its own (%d top corners)", tops);
        // swimming: you sink slowly in water and swim up with Space
        Player pl; pl.flying = false; pl.feet = { 4.5, 0.0, 4.5 }; Controls none;
        for (int k = 0; k < 15; k++) pl.update(w, none, 1.0 / 60, kFirstSpeeds);
        CHECK(pl.vel.y > -3 && pl.vel.y < 0, "in water you sink slowly (%.2f blocks/s)", pl.vel.y);
        Controls up; up.jump = true; double y0 = pl.feet.y;
        for (int k = 0; k < 30; k++) pl.update(w, up, 1.0 / 60, kFirstSpeeds);
        CHECK(pl.feet.y > y0 + 0.3, "and swim up with Space (+%.2f)", pl.feet.y - y0);
    }

    // the screenshot scene builds
    { BlockRegistry reg; registerBuiltinBlocks(reg); World* w = new World(reg); w->gen.layers = { { reg.find("stone"), 3 }, { reg.find("dirt"), 2 }, { reg.find("grass"), 1 } };
      buildDemo(*w, reg); int shaped = 0, n = 0;
      for (auto& kv : w->chunks) for (BlockId v : kv.second->b) { if (v != AIR && kv.second->modified) n++; if (shapeOf(v)) shaped++; }
      CHECK(shaped > 100 && demoShots().size() >= 5, "demo scene: %d shaped blocks, %zu camera shots", shaped, demoShots().size()); delete w; }

    // smooth terrain (smooth.h): rounded corners, square blocks stay square, closed surfaces, real slopes to walk and roll on
    {
        uint8_t flatC[8] = { 1, 1, 0, 0, 1, 1, 0, 0 }, oneC[8] = { 1, 0, 0, 0, 0, 0, 0, 0 }, fixC[8] = { 1, 2, 0, 0, 0, 0, 0, 0 }, allC[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
        float off[3], n[3];
        bool flatOk = smoothCornerFrom(flatC, off, n) && std::fabs(off[0]) + std::fabs(off[1]) + std::fabs(off[2]) < 1e-6 && n[1] > 0.999f;
        bool oneOk = smoothCornerFrom(oneC, off, n) && std::fabs(off[0] + 1 / 3.f) < 1e-5 && std::fabs(off[1] + 1 / 3.f) < 1e-5 && n[0] > 0.5f && n[1] > 0.5f;
        CHECK(flatOk && oneOk && !smoothCornerFrom(fixC, off, n) && !smoothCornerFrom(allC, off, n), "smooth corners: flat ground stays flat, a lone corner rounds off, next to a square block or buried it stays put");

        BlockRegistry reg; registerBuiltinBlocks(reg); BlockId dirt = reg.find("dirt"), stone = reg.find("stone");
        { BlockDef d = reg.get(dirt); d.smooth = true; reg.put(dirt, d); }
        World* w = new World(reg); w->gen.kind = Generator::Flat; w->gen.layers = { { dirt, 4 } }; w->stream({ 0, 0, 0 }, 3, 2, 100000);
        auto key = [](const Vtx& v) { return std::make_tuple(std::lround(v.x * 1024), std::lround(v.y * 1024), std::lround(v.z * 1024)); };
        auto meshChunk = [&](I3 c) { MeshInput in; gatherInput(*w, c, in); ChunkMesh m; buildMesh(reg, in, m); return m; };

        // a lone smooth block in the air: one closed, rounded lump (every edge shared by exactly two triangles), in both looks
        w->set(8, 9, 8, dirt);
        for (bool fac : { false, true }) {
            setSmoothFaceted(fac);
            ChunkMesh m = meshChunk({ 0, 0, 0 });
            std::map<std::pair<std::tuple<long, long, long>, std::tuple<long, long, long>>, int> edges; bool round = false;
            for (size_t i = 0; i < m.opaque.i.size(); i += 3)
                for (int e = 0; e < 3; e++) {
                    auto A = key(m.opaque.v[m.opaque.i[i + e]]), Bk = key(m.opaque.v[m.opaque.i[i + (e + 1) % 3]]);
                    edges[{ std::min(A, Bk), std::max(A, Bk) }]++;
                }
            bool closed = !edges.empty(); for (auto& kv : edges) if (kv.second != 2) closed = false;
            for (const Vtx& v : m.opaque.v) if (std::fabs(v.x - std::round(v.x)) > 0.1) round = true;
            CHECK(closed && round && m.opaque.i.size() == 36 && (fac ? m.opaque.v.size() == 36 : m.opaque.v.size() == 24),
                  "a lone smooth block is a closed, rounded lump (%s: %zu corners, %zu edges)", fac ? "faceted" : "smooth", m.opaque.v.size(), edges.size());
        }
        w->set(8, 9, 8, AIR);
        setSmoothFaceted(false);

        {   // a block one in from a chunk's border moves corners the two chunks share: both drawn again (only one was: a crack along the border - the dev's
            // "terrain tears up a bit"). Built and dug one and two blocks in from x = 0 on smooth ground, the chunks marked drawn again; the ground stays closed
            auto hill = [](int x, int z) { return 5 + (int)std::floor(3 * std::sin(x * 0.3) * std::cos(z * 0.25)); };
            for (int x = -12; x < 12; x++) for (int z = -12; z < 12; z++) for (int y = 4; y <= hill(x, z); y++) w->set(x, y, z, dirt);   // (a hill across the border)
            typedef std::tuple<int, int, int> CK; std::map<CK, ChunkMesh> ms; auto mesh = [&](I3 c) { ms[CK{ c.x, c.y, c.z }] = meshChunk(c); };
            for (int cx = -1; cx <= 0; cx++) for (int cz = -1; cz <= 0; cz++) for (int cy = 0; cy <= 0; cy++) mesh({ cx, cy, cz });
            w->dirty.clear();
            for (int z = -6; z < 6; z++) w->set(1, hill(1, z), z, AIR);              // dug one block in from x = 0
            for (int x = -6; x < 6; x++) w->set(x, hill(x, -2) + 1, -2, dirt);        // built two blocks in from z = 0
            for (I3 c : std::vector<I3>(w->dirty.begin(), w->dirty.end())) if (ms.count(CK{ c.x, c.y, c.z })) mesh(c);
            w->dirty.clear();
            std::map<std::pair<std::tuple<long, long, long>, std::tuple<long, long, long>>, int> edges;
            for (auto& kv : ms) { const MeshData& md = kv.second.opaque; int ox = std::get<0>(kv.first) * CS, oy = std::get<1>(kv.first) * CS, oz = std::get<2>(kv.first) * CS;
                for (size_t i = 0; i < md.i.size(); i += 3) for (int e = 0; e < 3; e++) {
                    Vtx a = md.v[md.i[i + e]], b = md.v[md.i[i + (e + 1) % 3]]; a.x += ox; b.x += ox; a.y += oy; b.y += oy; a.z += oz; b.z += oz;
                    auto A = key(a), Bk = key(b); edges[{ std::min(A, Bk), std::max(A, Bk) }]++;
                } }
            int open = 0;   // (an odd count: a crack - near the shared borders, away from the test chunks' outer sides)
            for (auto& kv : edges) if (kv.second % 2) { double x0 = std::get<0>(kv.first.first) / 1024.0, z0 = std::get<2>(kv.first.first) / 1024.0, y0 = std::get<1>(kv.first.first) / 1024.0;
                if (std::fabs(x0) < 10 && std::fabs(z0) < 10 && y0 > 0.5 && y0 < 14) open++; }
            CHECK(open == 0, "smooth ground: building or digging one or two blocks in from a chunk border draws both chunks again - no crack along the border (%d open edges)", open);
            for (int x = -12; x < 12; x++) for (int z = -12; z < 12; z++) for (int y = 4; y <= 9; y++) w->set(x, y, z, AIR);
            w->dirty.clear();
        }

        // a square block on smooth ground: its corners never move sideways and its top stays put (only its foot may go up or down with the
        // ground beside it - no gaps); smooth blocks next to it round off
        w->set(4, 0, 4, stone); w->set(5, 0, 4, dirt);
        {
            ChunkMesh m = meshChunk({ 0, 0, 0 }); bool square = true, smoothMoved = false; int stoneV = 0; const float sl = (float)reg.get(stone).tex[0];
            for (const Vtx& v : m.opaque.v) {
                bool grid = std::fabs(v.x - std::round(v.x)) < 1e-4 && std::fabs(v.y - std::round(v.y)) < 1e-4 && std::fabs(v.z - std::round(v.z)) < 1e-4;
                if (std::fabs(v.layer - sl) < 0.5f) {   // (the stone's own faces)
                    stoneV++;
                    bool xz = std::fabs(v.x - std::round(v.x)) < 1e-4 && std::fabs(v.z - std::round(v.z)) < 1e-4;
                    if (!xz || (v.y > 0.5f && std::fabs(v.y - 1) > 1e-4)) square = false;
                }
                if (v.x > 5.3) smoothMoved = smoothMoved || !grid;
            }
            CHECK(stoneV >= 16 && square && smoothMoved, "a square block on smooth ground: corners never pushed sideways, its top stays put (%d corners); the smooth block beside it rounds off", stoneV);
        }
        w->set(4, 0, 4, AIR); w->set(5, 0, 4, AIR);

        {   // a house on smooth ground: flat ground stays flat up to its walls, the walls' blocks stay square (their foot may only reach further down)
            for (int x = 4; x <= 10; x++) for (int z = 4; z <= 10; z++) for (int y = 0; y < 3; y++) if (x == 4 || x == 10 || z == 4 || z == 10) w->set(x, y, z, stone);
            ChunkMesh m = meshChunk({ 0, 0, 0 }); const float sl = (float)reg.get(stone).tex[0]; int bent = 0, n2 = 0; float swell = 0;
            for (const Vtx& v : m.opaque.v) { bool st = std::fabs(v.layer - sl) < 0.5f; if (st) { n2++; if (std::fabs(v.y - std::round(v.y)) > 1e-4) bent++; } }
            { ChunkMesh g = meshChunk({ 0, -1, 0 }); for (const Vtx& v : g.opaque.v) if (v.y > 14) swell = std::max(swell, std::fabs(v.y - 16)); }   // (the ground: the chunk below)
            CHECK(n2 > 100 && bent == 0 && swell < 0.01f, "a house on flat smooth ground: the ground doesn't swell up its walls (%.2f), its blocks aren't bent (%d of %d corners)", swell, bent, n2);
            for (int x = 4; x <= 10; x++) for (int z = 4; z <= 10; z++) for (int y = 0; y < 3; y++) w->set(x, y, z, AIR);
        }
        {   // plain blocks in and on hilly smooth ground, at random: from the air every look at the ground or a wall ends on its outside - no gaps to see through
            std::mt19937 rng(77); auto R = [&](int n) { return (int)(rng() % (unsigned)n); }; int holes = 0, looks = 0, bent = 0; const float sl = (float)reg.get(stone).tex[0];
            for (int scene = 0; scene < 40; scene++) {
                int h0[16][16]; double fx = 0.3 + R(5) * 0.12, fz = 0.3 + R(5) * 0.12, ph = R(60) / 10.0;
                for (int x = 0; x < 16; x++) for (int z = 0; z < 16; z++) { h0[x][z] = 3 + (int)std::lround(1.6 * std::sin(x * fx + ph) * std::cos(z * fz)) + (R(12) == 0); for (int y = 0; y < 14; y++) w->set(x, y, z, y <= h0[x][z] ? dirt : AIR); }
                for (int k = 0; k < 4; k++) {   // walls: standing on the ground, set into it, or one level all along (a foundation)
                    int x = 2 + R(9), z = 2 + R(9), len = 2 + R(5), along = R(2), mode = R(3), y1 = 2 + R(5), up = 1 + R(3);
                    for (int i = 0; i < len; i++) { int X = std::min(13, x + (along ? i : 0)), Z = std::min(13, z + (along ? 0 : i)); int lo = mode == 0 ? h0[X][Z] + 1 : mode == 1 ? h0[X][Z] - 1 : y1; for (int y = lo; y < lo + up; y++) w->set(X, y, Z, stone); }
                }
                ChunkMesh m = meshChunk({ 0, 0, 0 });
                for (const Vtx& v : m.opaque.v) if (std::fabs(v.layer - sl) < 0.5f && std::fabs(v.y - std::round(v.y)) > 1e-4 && v.y - std::floor(v.y) < 0.45f) bent++;
                auto open = [&](int x, int y, int z) { return w->get(x, y, z) == AIR; };
                std::vector<V3> from, to;
                for (int x = 2; x < 14; x++) for (int z = 2; z < 14; z++) for (int y = 1; y < 13; y++) {
                    int o = 0; for (int d = 0; d < 6; d++) o += open(x + (d == 0) - (d == 1), y + (d == 2) - (d == 3), z + (d == 4) - (d == 5));
                    if (open(x, y, z) && o == 6) from.push_back({ x + 0.5, y + 0.5, z + 0.5 }); if (!open(x, y, z) && o == 0) to.push_back({ x + 0.5, y + 0.5, z + 0.5 });
                }
                if (from.empty() || to.empty()) continue;
                for (int r = 0; r < 700; r++) {
                    V3 a = from[R((int)from.size())], b = to[R((int)to.size())], d = b - a; double best = 1; int side = 0;
                    for (size_t i = 0; i < m.opaque.i.size(); i += 3) {
                        const Vtx &A = m.opaque.v[m.opaque.i[i]], &B = m.opaque.v[m.opaque.i[i + 1]], &C = m.opaque.v[m.opaque.i[i + 2]]; V3 p{ A.x, A.y, A.z }, q{ B.x, B.y, B.z }, s{ C.x, C.y, C.z };
                        double t; if (!rayTri(a, d, p, q, s, t) || t > best + 1e-9) continue;
                        int sd = dot(cross(q - p, s - p), d) < 0 ? 1 : -1; if (t > best - 1e-6 && side == 1) continue;   // (two faces at one place: the outside one shows)
                        best = std::min(best, t); side = sd;
                    }
                    looks++; if (side != 1) { holes++; if (getenv("SMDBG") && holes < 12) printf("  hole: scene %d from %.1f %.1f %.1f to %.1f %.1f %.1f at %.2f %.2f %.2f side %d\n", scene, a.x, a.y, a.z, b.x, b.y, b.z, a.x + d.x * best, a.y + d.y * best, a.z + d.z * best, side); }
                }
            }
            CHECK(looks > 10000 && holes == 0, "plain blocks in smooth hills: no gaps between them and the ground (%d looks, %d through a gap)", looks, holes);
            for (int x = 0; x < 16; x++) for (int z = 0; z < 16; z++) for (int y = 0; y < 14; y++) w->set(x, y, z, AIR);
        }

        // a slope: one block higher every block along +z (a staircase of smooth blocks: a ramp to walk on)
        for (int z = 10; z < 16; z++) for (int x = -3; x <= 3; x++) for (int y = 0; y <= z - 10; y++) w->set(x, y, z, dirt);
        Hit h; bool hit = w->raycast({ 0.5, 5, 10.1 }, { 0, -1, 0 }, 10, h);
        CHECK(hit && h.py < 0.9 && h.py > 0.1, "aiming hits the smooth surface, not the block's box (y = %.2f at the foot of the slope)", hit ? h.py : -1);
        {
            Player p; p.feet = { 0.5, 0, 7.5 }; p.flying = false; p.yaw = 0; p.onGround = true; Controls c; c.forward = true;
            double maxJump = 0, top = 0; int air = 0;
            for (int i = 0; i < 100; i++) { double y0 = p.feet.y; p.update(*w, c, 1.0 / 60, kFirstSpeeds); maxJump = std::max(maxJump, p.feet.y - y0); top = std::max(top, p.feet.y); if (!p.onGround) { air++; if (getenv("SMDBG")) printf("  off ground: frame %d at z %.2f y %.2f vy %.2f\n", i, p.feet.z, p.feet.y, p.vel.y); } }
            CHECK(top > 4.4 && maxJump < 0.25 && air < 4, "walks up a smooth slope (to y = %.2f, at most %.2f up in one frame, %d frames off the ground)", top, maxJump, air);
            Player q; q.feet = p.feet; q.flying = false; q.yaw = 3.14159265; q.onGround = true; int airDown = 0; double low = q.feet.y;
            for (int i = 0; i < 180; i++) { q.update(*w, c, 1.0 / 60, kFirstSpeeds); if (!q.onGround) airDown++; low = std::min(low, q.feet.y); }
            CHECK(low < 0.5 && airDown < 4, "walks back down it on the ground, no hopping (%d frames off the ground)", airDown);
            Player r; r.feet = { 0.5, 2.5, 12.5 }; r.flying = false; r.onGround = false; Controls run; run.forward = true; run.sprint = true;
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < 600; i++) { r.yaw = i * 0.05; r.update(*w, run, 1.0 / 60, kFirstSpeeds); }
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 600;
            CHECK(ms < 0.5, "moving on smooth ground stays cheap (%.3f ms a frame)", ms);
        }
        {   // a smooth cliff (two blocks up every block): too steep to stand on - you slide down it, and can't walk up it
            for (int z = 30; z < 36; z++) for (int x = 20; x <= 26; x++) for (int y = 0; y <= 2 * (z - 30); y++) w->set(x, y, z, dirt);
            for (int z = 36; z < 40; z++) for (int x = 20; x <= 26; x++) for (int y = 0; y <= 10; y++) w->set(x, y, z, dirt);
            Player s; s.feet = { 23.5, 7.5, 33.3 }; s.flying = false; s.onGround = false; int stood = 0;
            for (int i = 0; i < 20; i++) s.update(*w, Controls{}, 1.0 / 60, kFirstSpeeds);
            double y0 = s.feet.y, z0 = s.feet.z;
            for (int i = 0; i < 120; i++) { s.update(*w, Controls{}, 1.0 / 60, kFirstSpeeds); if (s.onGround && s.feet.y > 1.5) stood++; }
            CHECK(s.feet.y < y0 - 2.5 && s.feet.z < z0 - 1.0 && stood < 5, "on a smooth cliff you slide down (%.2f down, %.2f back, %d frames standing on it)", y0 - s.feet.y, z0 - s.feet.z, stood);
            Player u; u.feet = { 23.5, 0, 28.5 }; u.flying = false; u.yaw = 0; u.onGround = true; Controls c; c.forward = true; double top = 0;
            for (int i = 0; i < 180; i++) { u.update(*w, c, 1.0 / 60, kFirstSpeeds); top = std::max(top, u.feet.y); }
            CHECK(top < 2.0, "and you can't walk up it (got to y = %.2f)", top);
            for (int z = 30; z < 40; z++) for (int x = 20; x <= 26; x++) for (int y = 0; y <= 10; y++) w->set(x, y, z, AIR);
        }
        {   // connected textures on smooth ground: a connecting smooth grass creeps over a smooth stone patch, as on cubes
            BlockId stn = reg.find("stone"), grs = reg.find("grass");
            BlockDef g = reg.get(grs), s = reg.get(stn); BlockDef g0 = g, s0 = s; g.connects = true; g.connectWidth = 3; g.smooth = true; s.smooth = true; reg.put(grs, g); reg.put(stn, s);
            for (int x = 50; x < 60; x++) for (int z = 0; z < 10; z++) w->set(x, -1, z, (x >= 53 && x < 57 && z >= 3 && z < 7) ? stn : grs);   // (4 x 4 stone: 12 edge blocks, 4 inside)
            MeshInput in; gatherInput(*w, { 3, -1, 0 }, in); ChunkMesh m; buildMesh(reg, in, m);
            int top = 0, creep = 0; const float sl = (float)reg.get(stn).tex[2];
            for (const Vtx& v : m.opaque.v) if (std::fabs(v.layer - sl) < 0.5f && v.y > -0.6f) { top++; if (v.conn[2] & 255) creep++; }
            reg.put(grs, g0); reg.put(stn, s0);
            for (int x = 50; x < 60; x++) for (int z = 0; z < 10; z++) w->set(x, -1, z, dirt);
            CHECK(top >= 64 && creep > top / 2 && creep < top, "connected textures on smooth ground: the grass creeps over the smooth stone's edges (%d of %d corners)", creep, top);
        }
        {   // texture varying (Vary) on smooth ground: turned and swapped from block to block as on cubes - also grass over dirt (top faded in)
            BlockId stn = reg.find("stone"), grs = reg.find("grass");
            for (BlockId b : { grs, stn }) {
                BlockDef d = reg.get(b), d0 = d; d.smooth = true; d.vary[F_PY].turns = 2; d.vary[F_PY].others = { "sand" }; d.vary[F_PY].weights = { 1 }; reg.resolveVary(d); reg.put(b, d);
                for (int x = 50; x < 60; x++) for (int z = 0; z < 10; z++) w->set(x, -1, z, b);
                MeshInput in; gatherInput(*w, { 3, -1, 0 }, in); ChunkMesh m; buildMesh(reg, in, m);
                std::set<std::pair<int, int>> turns; std::set<int> looks; int faces = 0; const auto& V = m.opaque.v; const bool blend = d.tex[F_PY] != d.tex[F_NY];
                for (size_t i = 0; i + 3 < V.size(); i += 4) {   // each top: the texture corner at its block's (x0, z0) corner, and which texture shows on top
                    if (faceOf(V[i]) != F_PY || V[i].y < -0.6f) continue;
                    float cx = 1e9, cz = 1e9; for (int k = 0; k < 4; k++) { cx = std::min(cx, V[i + k].x); cz = std::min(cz, V[i + k].z); }
                    if (cx < 1.5f || cx > 7.5f || cz < 1.5f || cz > 7.5f) continue;   // (the inside of the patch: flat)
                    for (int k = 0; k < 4; k++) if (std::fabs(V[i + k].x - cx) < 0.3f && std::fabs(V[i + k].z - cz) < 0.3f) { turns.insert({ (int)std::lround(V[i + k].u), (int)std::lround(V[i + k].v) }); break; }
                    looks.insert(blend ? (int)(V[i].over & 0xFFFF) : (int)V[i].layer); faces++;
                }
                reg.put(b, d0); for (int x = 50; x < 60; x++) for (int z = 0; z < 10; z++) w->set(x, -1, z, dirt);
                CHECK(faces >= 16 && turns.size() >= 3 && looks.size() == 2, "texture varying on smooth %s: turned (%zu ways) and swapped for sand now and then (%zu textures) across %d blocks", reg.get(b).name.c_str(), turns.size(), looks.size(), faces);
            }
        }
        {   // a gentle slope (one block up every three): a real slope, not flat steps with rounded edges
            for (int x = 40; x < 58; x++) for (int z = 40; z < 46; z++) for (int y = 0; y < (x - 40) / 3 + 1; y++) w->set(x, y, z, dirt);
            double lastY = -9, run = 0, longest = 0; bool rising = true; int n = 0;
            for (double x = 43.0; x < 55.0; x += 0.05, n++) {
                Hit g; if (!w->raycast({ x, 12, 43.5 }, { 0, -1, 0 }, 20, g)) { rising = false; break; }
                if (g.py < lastY - 0.02) rising = false;
                if (std::fabs(g.py - lastY) < 0.004) { run += 0.05; longest = std::max(longest, run); } else run = 0;
                lastY = g.py;
            }
            CHECK(rising && longest < 0.9, "a gentle slope (1 up every 3) comes out as a slope: always rising, longest flat bit %.2f blocks (the plain method: 1 block flat on every step)", longest);
        }
        {   // grass blades and plants stand on smooth ground; far copies are smooth too
            BlockId grass = reg.find("grass"); { BlockDef g = reg.get(grass); g.smooth = true; g.grass = true; g.grassDensity = 0.6f; reg.put(grass, g); }
            BlockDef tuft; tuft.name = "tuft"; tuft.shape = Shape::Cross; tuft.render = Render::Cutout; tuft.solid = false; for (auto& f : tuft.faces) f = "leaves"; BlockId tu = reg.add(tuft); reg.resolve();
            for (int x = 20; x <= 24; x++) for (int z = 20; z <= 24; z++) w->set(x, 0, z, grass);   // (5 x 5: the middle is flat, the edges rounded)
            w->set(20, 1, 20, tu);
            ChunkMesh m = meshChunk({ 1, 0, 1 });
            int sloped = 0; bool flatMid = false;
            for (const GrassTop& g : m.grass) {
                if (g.corners) sloped++;
                if (g.x == 22 - 16 && g.z == 22 - 16 && g.y == 0) { float h = (float)((g.corners & 255) - 1) / 253.f - 0.5f; flatMid = g.corners == 0 || std::fabs(h) < 0.01f; }
            }
            {   // on hills: blades only where the ground shows grass, and on the slanted sides too (no rows of tufts on a cliff, no bare stripes on a slope)
                auto hill = [&](int rise, int run, int& tops, int& sides, double& covered) {   // a hillside up `rise` for every `run`
                    for (int x = 16; x < 32; x++) for (int z = 16; z < 32; z++) for (int y = 0; y < 15; y++) w->set(x, y, z, y <= std::min(13, (x - 16) * rise / run) ? grass : AIR);
                    ChunkMesh h = meshChunk({ 1, 0, 1 }); tops = sides = 0; covered = 0;
                    for (const GrassTop& g : h.grass) if (g.x >= 2 && g.x < 13 / std::max(1, rise) && g.z >= 3 && g.z < 13) { float f = 0; for (int k = 0; k < 4; k++) f += ((g.flat >> (k * 8)) & 255) / 255.f / 4; if (f < 0.25f) continue; (g.face == F_PY ? tops : sides)++; covered += f; }
                };
                int ct, cs, st, ss; double cc, sc; hill(3, 1, ct, cs, cc); hill(1, 1, st, ss, sc);
                CHECK(ct + cs == 0 && st + ss > 60 && ss > 20, "grass blades: none on a cliff (%d), on a 45 degree slope on its slanted sides as well (%d tops, %d sides)", ct + cs, st, ss);
                for (int x = 16; x < 32; x++) for (int z = 16; z < 32; z++) for (int y = 0; y < 15; y++) w->set(x, y, z, AIR);
            }
            float plantLow = 9; for (const Vtx& v : m.cutout.v) if (v.x < 4.9f && v.z < 4.9f) plantLow = std::min(plantLow, v.y);
            CHECK(sloped >= 8 && flatMid && plantLow < 0.95f, "grass blades get their slope (%d tops), the flat middle stays flat, a plant sinks with the rounded edge (to y = %.2f)", sloped, plantLow);
            std::vector<uint16_t> cells(18 * 18 * 18, 0);
            for (int y = -1; y <= 16; y++) for (int z = -1; z <= 16; z++) for (int x = -1; x <= 16; x++) if (y < 4 || (y < 6 && x > 8)) cells[lodCellIdx(x, y, z)] = (uint16_t)dirt;
            MeshData lm; lodMesh(reg, 1, cells, lm); int offGrid = 0;
            for (const Vtx& v : lm.v) if (std::fabs(v.y / 2 - std::round(v.y / 2)) > 0.05 || std::fabs(v.x / 2 - std::round(v.x / 2)) > 0.05) offGrid++;
            CHECK(offGrid > 8, "far copies round smooth ground off too (%d moved corners)", offGrid);
        }
        delete w;
    }

    {   // light that steps through the blocks: their real form
        const Shapes& Q = Shapes::get(); auto cellsOf = [&](const char* k) { return shapeCells(Q.variant(Q.find(k), 0)); }; auto count = [](const ShapeCells& c) { int n = 0; for (int y = 0; y < 8; y++) for (int z = 0; z < 8; z++) for (int x = 0; x < 8; x++) n += c.at(x, y, z); return n; };
        const ShapeCells st = cellsOf("stairs"), half = cellsOf("half"); auto ray = [](const ShapeCells& c, float ax, float ay, float az, float bx, float by, float bz, bool start) { const float d[3] = { bx - ax, by - ay, bz - az }, L = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), o[3] = { ax, ay, az }, r[3] = { d[0] / L, d[1] / L, d[2] / L }; return shapeCellsStop(c, o, r, 0, L, start); };
        CHECK(count(half) == 256 && count(st) == 384, "a half block is half solid to the light, a stair three quarters (%d, %d of 512)", count(half), count(st));
        CHECK(!ray(st, 0.f, 0.95f, 0.2f, 1.f, 0.9f, 0.2f, false) && ray(st, 0.f, 0.95f, 0.8f, 1.f, 0.9f, 0.8f, false), "light passes over a stair's low half, its high half stops it");
        CHECK(!ray(st, 0.5f, 0.54f, 0.25f, 0.5f, 1.f, 0.f, true) && ray(st, 0.5f, 0.54f, 0.25f, 0.5f, 0.7f, 1.f, true), "a stair's low step sees a light in front of it, not one behind its high half");
        int bad = 0; for (int k = 1; k < 20; k++) { const float x = k / 20.f; bad += ray(cellsOf("ramp"), 0.5f, x + 0.04f, x, 0.6f, 0.99f, 0.02f, true); } CHECK(Q.find("ramp") > 0 && bad == 0, "a slope never shades its own surface (%d of 19)", bad);
        int thin = 0; for (int i = 1; i < Q.count(); i++) thin += count(shapeCells(Q.variant(i, 0))) == 0 && !Q.variant(i, 0).boxes.empty(); CHECK(thin == 0, "no shape is gone for the light (%d)", thin);
    }

    printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
