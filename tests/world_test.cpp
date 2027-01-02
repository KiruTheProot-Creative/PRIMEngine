#include <algorithm>
// World core tests: chunks at negative coordinates, far away blocks, streaming, saving, ray casts, collision.
#include "../src/world/world.h"
#include "../src/world/mirrorrect.h"
#include <cmath>
#include <random>
#include <chrono>
#include <cstdio>
#include <filesystem>
using namespace mc;
int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } else { printf("ok:   " __VA_ARGS__); printf("\n"); } } while (0)

static void flat(World& w, const BlockRegistry& r) { w.gen.kind = Generator::Flat; w.gen.layers = { { r.find("stone"), 3 }, { r.find("dirt"), 2 }, { r.find("grass"), 1 } }; }

int main() {
    BlockRegistry reg; registerBuiltinBlocks(reg);
    CHECK(reg.count() == 17 && reg.find("glass") != AIR && reg.textureCount() >= 12, "%zu blocks, %zu textures registered", reg.count(), reg.textureCount());
    CHECK(floorDiv(-1, 16) == -1 && floorMod(-1, 16) == 15 && floorDiv(-16, 16) == -1 && floorDiv(-17, 16) == -2 && floorDiv(15, 16) == 0, "floor division for negative coordinates");

    // ---- flat world, blocks across chunk borders and far away
    {
        World w(reg); flat(w, reg);
        CHECK(w.get(0, -1, 0) == AIR, "nothing is loaded yet");
        w.loadChunk({ 0, -1, 0 });
        CHECK(w.get(3, -1, 7) == reg.find("grass") && w.get(3, -2, 7) == reg.find("dirt") && w.get(3, -6, 7) == reg.find("stone") && w.get(3, -7, 7) == AIR && w.get(3, 0, 7) == AIR,
              "flat layers: grass at y=-1, dirt, stone, void below");
        w.dirty.clear();
        w.set(-1, 5, -1, reg.find("planks"));
        CHECK(w.get(-1, 5, -1) == reg.find("planks") && w.chunk({ -1, 0, -1 }) && w.chunk({ -1, 0, -1 })->modified, "placing at (-1, 5, -1) lands in chunk (-1, 0, -1)");
        CHECK(w.dirty.count({ -1, 0, -1 }) == 1, "the chunk is marked for a new mesh");
        w.loadChunk({ 0, 0, 0 }); w.dirty.clear(); w.set(15, 3, 3, reg.find("stone"));
        CHECK(w.dirty.count({ 0, 0, 0 }) && !w.dirty.count({ 1, 0, 0 }), "a block on a border marks only loaded neighbours");
        int far = 2000000000; w.set(far, 100, -far, reg.find("bricks"));
        CHECK(w.get(far, 100, -far) == reg.find("bricks"), "a block two billion blocks away works");
    }
    // ---- past the loaded chunks: a shot meets what stands far off, empty chunks are passed without reading them, what is held stays
    {
        World w(reg); flat(w, reg); w.stream({ 0, 0, 0 }, 3, 2, 1000); for (int y = 0; y < 20; y++) for (int z = -3; z <= 3; z++) w.set(300, y, z, reg.find("bricks")); Hit a, b, c; const V3 o{ 0.5, 5.5, 0.5 };
        for (int x = 18; x <= 19; x++) { w.loadChunk({ x, 0, 0 }); } const size_t n0 = w.loadedCount(); int asked = 0; w.farAir = [&](I3 q) { asked++; return q.y >= 0 && q.x != 18; };
        const bool near1 = w.raycast(o, { 1, 0, 0 }, 400, a), far1 = w.rayFar(o, { 1, 0, 0 }, 400, b); const size_t n1 = w.loadedCount(); w.set(300, 5, 0, AIR); const bool past = w.rayFar(o, { 1, 0, 0 }, 400, c);
        CHECK(!near1 && far1 && b.x == 300 && b.nx == -1 && std::fabs(b.t - 299.5) < 1e-4 && std::fabs(b.px - 300) < 1e-4 && n1 == n0 && !past && asked > 5, "a shot past the loaded chunks meets the wall 300 blocks off (%d at %.2f), %zu chunks read for it, and goes through the hole in it", b.x, b.t, n1 - n0);
        Hit d; const V3 dn = normalize(V3{ 1, -0.05, 0.31 }); w.farAir = nullptr; const bool g1 = w.rayFar(o, dn, 400, d); CHECK(g1 && d.y == -1 && d.ny == 1 && std::fabs(d.py) < 1e-4, "a slanted shot meets the ground far off (%d, %d, %d)", d.x, d.y, d.z);
        World v(reg); flat(v, reg); v.loadChunk({ 40, 0, 0 }); v.loadChunk({ 44, 0, 0 }); v.holds.push_back({ { 39, -1, -1 }, { 41, 1, 1 } }); v.stream({ 0, 0, 0 }, 2, 1, 1000); CHECK(v.chunk({ 40, 0, 0 }) && !v.chunk({ 44, 0, 0 }) && v.needBox({ 640, 2, 2 }, { 660, 3, 3 }, 1) && v.chunk({ 41, 0, 0 }) && !v.needBox({ 900, 0, 0 }, { 960, 1, 1 }, 2), "chunks round an enemy far off stay, others go");
    }
    // ---- streaming: loads nearest first, unloads far chunks
    {
        World w(reg); flat(w, reg);
        w.stream({ 0, 0, 0 }, 4, 2, 1000);
        size_t n = w.loadedCount();
        CHECK(n > 200 && n < 400 && w.chunk({ 0, 0, 0 }) && w.chunk({ 4, 0, 0 }) && !w.chunk({ 6, 0, 0 }), "radius 4: %zu chunks loaded around the player", n);
        World w2(reg); flat(w2, reg); w2.stream({ 0, 0, 0 }, 4, 2, 5);
        CHECK(w2.loadedCount() == 5 && w2.chunk({ 0, 0, 0 }), "load budget per frame is respected, nearest first");
        w.stream({ 100, 0, 0 }, 4, 2, 1000);
        CHECK(!w.chunk({ 0, 0, 0 }) && w.chunk({ 100, 0, 0 }) && w.loadedCount() == n, "moving far away unloads the old chunks (%zu loaded)", w.loadedCount());
        {   // chunks let go are used again, and clean: a place looks the same the second time, whatever was in them meanwhile
            World r(reg); flat(r, reg); r.stream({ 0, 0, 0 }, 4, 2, 1000); const Chunk was = *r.chunk({ 1, 0, 1 }); for (int i = 0; i < 40; i++) r.set(16 + i % 16, 9 + i / 16, 20, reg.find("bricks"));
            const Chunk* old = r.chunk({ 1, 0, 1 }); const_cast<Chunk*>(old)->extra[7] = 3; r.stream({ 300, 0, 0 }, 4, 2, 1000); r.stream({ 0, 0, 0 }, 4, 2, 1000); bool clean = true;
            for (const auto& kv : r.chunks) { const Chunk& c = *kv.second; Chunk want; want.pos = kv.first; r.gen.fill(want); clean = clean && c.b == want.b && c.nonAir == want.nonAir && !c.modified && c.extra.empty() && c.pos == kv.first && c.emitters == 0 && c.mirrors == 0; }
            CHECK(clean && r.chunk({ 1, 0, 1 })->b == was.b && r.loadedCount() == n && r.spare.size() == n, "chunks let go are used again, clean (%zu spare)", r.spare.size());
        }
    }
    // ---- the map editor's scan: a store lists the chunks saved in its folder
    {
        std::string dir = "/tmp/mc_store_list"; std::filesystem::remove_all(dir); std::filesystem::create_directories(dir);
        const I3 at[3] = { { 0, 0, 0 }, { 9, 1, -3 }, { -17, 0, 5 } };
        { RegionStore st(dir); for (I3 p : at) { Chunk c; c.pos = p; c.b[5] = 3; c.nonAir = 1; st.save(c); } st.flush(); }
        RegionStore st2(dir); std::vector<I3> got = st2.savedChunks();
        bool all = got.size() == 3; for (I3 p : at) all = all && std::find(got.begin(), got.end(), p) != got.end();
        CHECK(all, "storage: lists its saved chunks (%zu)", got.size());
        CHECK(st2.cachedRegions() == 0, "storage: listing reads only the files' headers (%zu regions loaded)", st2.cachedRegions());
    }
    {   // the map editor's picture follows edits: the world notes which chunk columns were changed
        World w(reg); flat(w, reg); w.stream({ 0, 0, 0 }, 3, 2, 1000);
        BlockId stone = reg.find("stone"); w.set(5, 2, 7, stone);
        bool off = w.columnsChanged.empty();
        w.trackColumns = true; w.set(37, 1, -20, stone); w.set(38, 1, -20, stone);
        CHECK(off && w.columnsChanged.size() == 1 && w.columnsChanged.count({ 2, -2 }) == 1, "edits note their chunk column for the map editor (only when asked)");
    }
    // ---- saving: changed chunks survive unloading and restarting; untouched ones are not written
    {
        std::string dir = "/tmp/mc_world_test"; std::filesystem::remove_all(dir);
        {
            World w(reg); flat(w, reg); w.store = std::make_unique<RegionStore>(dir);
            w.stream({ 0, 0, 0 }, 3, 1, 1000);
            w.set(2, 0, 2, reg.find("lamp")); w.set(-40, -1, 33, AIR); w.set(-5000, 70, 9000, reg.find("glass"));
            w.stream({ 50, 0, 50 }, 3, 1, 1000);   // walk away: the changed chunks unload and get saved
            CHECK(!w.chunk({ 0, 0, 0 }), "changed chunk unloaded");
            w.saveAll();
        }
        size_t files = 0; for (auto& e : std::filesystem::directory_iterator(dir)) { (void)e; files++; }
        CHECK(files == 3, "only regions with changes were written (%zu files)", files);
        World w(reg); flat(w, reg); w.store = std::make_unique<RegionStore>(dir);
        w.loadChunk({ 0, 0, 0 }); w.loadChunk({ -3, -1, 2 }); w.loadChunk(chunkOf(-5000, 70, 9000));
        CHECK(w.get(2, 0, 2) == reg.find("lamp") && w.get(-40, -1, 33) == AIR && w.get(-41, -1, 33) == reg.find("grass") && w.get(-5000, 70, 9000) == reg.find("glass"),
              "after a restart: placed and broken blocks are still there");
    }
    // ---- ray casts and collision
    {
        World w(reg); flat(w, reg); w.stream({ 0, 0, 0 }, 3, 1, 1000);
        Hit h; bool ok = w.raycast({ 0.5, 5.2, 0.5 }, { 0, -1, 0 }, 20, h);
        CHECK(ok && h.y == -1 && h.ny == 1 && std::fabs(h.t - 5.2) < 1e-9, "looking down hits the grass top (t=%.3f)", h.t);
        w.set(3, 0, 0, reg.find("stone"));
        ok = w.raycast({ -0.5, 0.5, 0.5 }, { 1, 0, 0 }, 20, h);
        CHECK(ok && h.x == 3 && h.nx == -1, "looking sideways hits the block's -X face");
        ok = w.raycast({ 0.5, 0.5, -5.5 }, { 0, 0.02, 1 }, 40, h);
        CHECK(!ok, "nothing in the way: no hit");
        V3 feet{ 0.5, 3, 0.5 }, vel{ 0, 0, 0 }; bool g = false;
        for (int i = 0; i < 120; i++) { vel.y -= 32.0 / 60; feet = w.moveBox(feet, vel, 0.3, 1.8, 1 / 60.0, g); }
        CHECK(g && std::fabs(feet.y) < 1e-3, "falls and lands on the ground (y=%.4f)", feet.y);
        for (int i = 0; i < 60; i++) { vel.x = 4.3; vel.y -= 32.0 / 60; feet = w.moveBox(feet, vel, 0.3, 1.8, 1 / 60.0, g); }
        CHECK(std::fabs(feet.x - 2.7) < 1e-3, "walking into a block stops at its face (x=%.4f)", feet.x);
        vel = { 0, 9, 0 }; double peak = 0;
        for (int i = 0; i < 60; i++) { vel.x = 4.3; vel.y -= 32.0 / 60; feet = w.moveBox(feet, vel, 0.3, 1.8, 1 / 60.0, g); peak = std::max(peak, feet.y); }
        CHECK(peak > 1.0 && feet.x > 3.5, "jumping clears a one-block step (peak %.2f, x=%.2f)", peak, feet.x);
        World e(reg); e.gen.kind = Generator::Void; e.loadChunk({ 0, 0, 0 });
        V3 f2{ 0.5, 1, 0.5 }, v2{ 0, -20, 0 }; bool g2;
        f2 = e.moveBox(f2, v2, 0.3, 1.8, 0.1, g2);
        CHECK(f2.y >= 0 && g2, "unloaded chunks are solid: you never fall into the unknown (y=%.3f)", f2.y);
    }
    // ---- speed
    {
        World w(reg); flat(w, reg);
        auto t0 = std::chrono::steady_clock::now(); w.stream({ 0, 0, 0 }, 16, 4, 100000);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        printf("      streaming radius 16: %zu chunks in %.0f ms\n", w.loadedCount(), ms);
    }
    printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    {   // land never changed asks nothing of the disk; saved regions are read once each, however many the view touches
        std::string dir = "/tmp/prim_r\xC3\xA9gions"; std::filesystem::remove_all(dir); std::filesystem::create_directories(dir); const BlockId st = reg.find("stone"); int made = 0;
        { World w(reg); flat(w, reg); w.store = std::make_unique<RegionStore>(dir); for (int x = 0; x < 100; x++) { w.set(x * 128, 40, 0, st); made++; } w.saveAll(); }
        RegionStore s(dir); for (int x = -200; x < 200; x++) for (int z = 1; z < 60; z++) s.has({ x, 9, z }); uint64_t none = s.filesRead();
        Chunk c; bool all = true; for (int round = 0; round < 3; round++) for (int x = 0; x < 100; x++) { c = Chunk{}; all = all && s.has({ x * 8, 2, 0 }) && s.load({ x * 8, 2, 0 }, c); }
        CHECK(none == 0 && all && s.filesRead() == (uint64_t)made, "region files: untouched land reads none, 100 saved ones are read once each (%d)", (int)s.filesRead());
        Chunk n; n.pos = { 3, 50, 3 }; n.b[0] = st; bool before = s.has(n.pos); s.save(n); Chunk back; CHECK(!before && s.has(n.pos) && s.load(n.pos, back) && back.b[0] == st, "a chunk just saved is known and read back");
    }
    {   // standing still: nothing looked at again; something let go or a wider view: filled in again
        World w(reg); flat(w, reg); for (int i = 0; i < 200; i++) w.stream({ 0, 0, 0 }, 4, 2, 5); size_t full = w.loadedCount(); World o(reg); flat(o, reg); o.stream({ 0, 0, 0 }, 4, 2, 100000);
        w.unloadChunk({ 1, 0, 1 }); w.stream({ 0, 0, 0 }, 4, 2, 5); bool again = w.loadedCount() == full; w.stream({ 0, 0, 0 }, 5, 2, 100000);
        CHECK(full == o.loadedCount() && again && w.loadedCount() > full, "chunks a few at a time end up all there (%d)", (int)full);
    }
    {   // where a lake shows on the screen: every spot of it in view lies in the rectangle, the narrowed view agrees, nothing when it is out of view
        std::mt19937 r(5); std::uniform_real_distribution<float> u(0, 1); int inView = 0, missed = 0, wrong = 0, empty = 0, falseEmpty = 0;
        for (int t = 0; t < 4000; t++) {
            const float yaw = u(r) * 6.283f, pitch = (u(r) - 0.5f) * 2.8f, cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch), h = 1.4f, w = h * 9 / 16, zn = 0.05f, zf = 900;
            const float F[3] = { sy * cp, sp, cy * cp }, R[3] = { cy, 0, -sy }, U[3] = { -sy * sp, cp, -cy * sp }, A = zf / (zf - zn), B = -zn * A; float m[16];
            for (int k = 0; k < 3; k++) { m[k * 4] = R[k] * w; m[k * 4 + 1] = U[k] * h; m[k * 4 + 2] = F[k] * A; m[k * 4 + 3] = F[k]; } m[12] = m[13] = m[15] = 0; m[14] = B;
            ScreenRect q; const float x = (u(r) - 0.5f) * 200, z = (u(r) - 0.5f) * 200, y = -0.3f - u(r) * 20; q.addSquare(m, x, z, 16, y); float c[16]; q.narrow(m, c); bool any = false;
            for (int k = 0; k < 60; k++) {
                const float px = x + u(r) * 16, pz = z + u(r) * 16; auto at = [&](const float* a, int j) { return px * a[j] + y * a[4 + j] + pz * a[8 + j] + a[12 + j]; };
                const float W = at(m, 3); if (W < 0.05f) continue; const float X = at(m, 0) / W, Y = at(m, 1) / W; if (std::fabs(X) > 1 || std::fabs(Y) > 1) continue; any = true; inView++;
                if (!q.any || X < q.x0 - 1e-3f || X > q.x1 + 1e-3f || Y < q.y0 - 1e-3f || Y > q.y1 + 1e-3f) missed++; else if (std::fabs(at(c, 0) / at(c, 3)) > 1.01f || std::fabs(at(c, 1) / at(c, 3)) > 1.01f) wrong++;
            }
            empty += !q.any; falseEmpty += any && !q.any;
        }
        CHECK(inView > 5000 && missed == 0 && wrong == 0 && empty > 1000 && falseEmpty == 0, "a lake's place on the screen (%d spots, %d missed, %d wrong, %d views without it)", inView, missed, wrong, empty);
    }
    return fails ? 1 : 0;
}
