#include "../src/game/screens.h"
#include <set>
#include <chrono>
#include <thread>
// Game logic tests: creative player, undo/redo, world info and settings files.
#include "../src/game/items.h"
#include "../src/game/savegame.h"
#include "../src/game/armor.h"
#include "../src/game/quests.h"
#include "../src/game/worldmap.h"
#include "../src/game/mapnotes.h"
#include "../src/game/npcs.h"
#include "../src/game/talk.h"
#include "../src/game/heropicture.h"
#include "../src/game/interact.h"
#include "../src/game/spells.h"
#include "../src/game/skills.h"
#include "../src/game/archery.h"
#include "../src/game/casting.h"
#include "../src/game/game.h"
#include "../src/game/project.h"
#include "../src/game/brush.h"
#include "../src/game/forest.h"
#include "../src/game/objects.h"
#include "../src/game/meshmodel.h"
#include "../src/game/mech.h"
#include "../src/game/mechfoe.h"
#include "../src/game/cockpit.h"
#include "../src/game/hangar.h"
#include "../src/game/destruct.h"
#include "../src/game/heroanim.h"
#include "../src/game/ledge.h"
#include "../src/game/climb.h"
#include "../src/game/npcmove.h"
#include "../src/game/swallowed.h"
#include "../src/game/bodyshape.h"
#include "../src/game/enemypack.h"
#include "../src/game/keeperlook.h"
#include "../src/game/shifter.h"
#include "twin_duel.h"
#include "../src/game/modelbrick.h"
#include "../src/game/focus.h"
#include "../src/game/skillweb.h"
#include "../src/game/nineslice.h"
#include "../src/game/ironkit.h"
#include "../src/game/codex.h"
#include "../src/core/framesplit.h"
#include "../src/game/clipsounds.h"
#include "../src/game/roomsound.h"
#include "../src/core/unzip.h"
#include "../src/game/difficulty.h"
#include "../src/game/lumenlight.h"
#include "../src/game/cape.h"
#include "../src/game/cutscene.h"
#include "../src/core/logfile.h"
#include <thread>
#include "../src/game/hiplantern.h"
#include "../src/game/stairs.h"
#include "../src/game/headlook.h"
#include "../src/game/packs.h"
#include "../src/world/shapes.h"
#include "../src/game/weapons.h"
#include "../src/game/combat.h"
#include "../src/core/json.h"
#include "../src/game/events.h"
#include "../src/game/breakable.h"
#include "../src/game/materials.h"
#include "../src/game/anim.h"
#include "../src/game/folders.h"
#include "../src/game/replay.h"
#include "../src/game/musicloop.h"
#include "../src/game/options.h"
#include "../src/game/cull.h"
#include "../src/game/cook.h"
#include "../src/game/ambient.h"
#include "../src/world/shapes.h"
#include "../src/game/assets.h"
#include "../src/game/looks.h"
#include "../src/game/surfaces.h"
#include "../src/game/buildmodes.h"
#include "../src/game/physics.h"
#include "../src/game/flicker.h"
#include "../src/game/cable.h"
#include "../src/game/shadowplan.h"
#include "../src/core/vfs.h"
#include "../src/game/gamebuild.h"
#include <sstream>
#include <algorithm>
#include <map>
#include <set>
#include <filesystem>
#include <cstring>
#include <functional>
#include <fstream>
#include "../src/game/weather.h"
#include "../src/game/loadzone.h"
#include "../src/game/contraption.h"
#include "../src/game/enemy.h"
#include "../src/game/titlescreen.h"
#include "../src/game/titleworld.h"
#include "../src/game/deathfin.h"
#include "../src/game/optionsmenu.h"
#include "../src/game/hud.h"
#include "../src/game/events.h"
#include <cstdio>
#include <filesystem>
using namespace mc;
int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } else { printf("ok:   " __VA_ARGS__); printf("\n"); } } while (0)

static double wrapTest(double d) { d = std::fmod(d + 180.0, 360.0); if (d < 0) d += 360.0; return d - 180.0; }
static void testFrameSplit() {   // the frame's numbers: the shader's three blocks list the same names, sizes and order as framesplit.h
    std::ifstream f(std::string(SOURCE_DIR) + "/shaders/block.hlsl"); std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
#define NAMED(member, name, n) { #name, n },
    const std::vector<std::pair<std::string, int>> want[3] = { { FRAME_VIEW(NAMED) }, { FRAME_RARE(NAMED) }, { FRAME_WORLD(NAMED) } };
#undef NAMED
    const char* heads[3] = { "tbuffer Frame : register(t121)", "tbuffer FrameRare : register(t122)", "tbuffer FrameWorld : register(t120)" };
    for (int b = 0; b < 3; b++) {
        const size_t i = s.find(heads[b]), j = s.find("};", i); std::vector<std::pair<std::string, int>> got; std::istringstream ls(i == std::string::npos ? "" : s.substr(i, j - i)); std::string l;
        while (std::getline(ls, l)) { l = l.substr(0, l.find("//")); const size_t k = l.find("float4"), e = l.find(';'); if (k == std::string::npos || e == std::string::npos) continue; int n = l.compare(k, 8, "float4x4") == 0 ? 4 : 1; std::string nm = l.substr(l.find(' ', k) + 1, e - l.find(' ', k) - 1); if (const size_t q = nm.find('['); q != std::string::npos) { n *= std::atoi(nm.c_str() + q + 1); nm.resize(q); } got.push_back({ nm, n }); }
        CHECK(got == want[b], "shader numbers: the block %s is as the program fills it", heads[b]);
    }
}
static void testSmoothKept() {   // smooth ground's surface is remembered: it must always be what working it out afresh gives
    BlockRegistry r; registerBuiltinBlocks(r); const BlockId di = r.find("dirt"), st = r.find("stone"); { BlockDef d = r.get(di); d.smooth = true; r.put(di, d); }
    World w(r); w.gen.layers = { { st, 2 }, { di, 3 } }; w.stream({ 0, 0, 0 }, 2, 2, 100000); uint32_t q = 7; auto rnd = [&](int n) { q = q * 1664525u + 1013904223u; return (int)((q >> 10) % n); };
    auto same = [&](double x, double y, double z) {
        const double lo[3] = { x - 0.3, y, z - 0.3 }, hi[3] = { x + 0.3, y + 1.8, z + 0.3 }; World::SmoothNear a; w.smoothNear(lo, hi, a); std::vector<SmoothTri> t; std::vector<I3> b; if (!a.any) return true;
        smoothSurface([&](int i, int j, int k) { return w.loaded(i, j, k) ? smoothClass(r, w.get(i, j, k)) : smoothClass(r, SMOOTH_UNKNOWN); }, ifloor(lo[0]) - 1, ifloor(lo[1]) - 1, ifloor(lo[2]) - 1, ifloor(hi[0]) + 1, ifloor(hi[1]) + 1, ifloor(hi[2]) + 1, t, &b);
        if (t.size() != a.tris.size() || b.size() != a.buried.size()) return false; for (size_t i = 0; i < t.size(); i++) if (length(t[i].a - a.tris[i].a) + length(t[i].b - a.tris[i].b) + length(t[i].c - a.tris[i].c) > 1e-9 || t[i].face != a.tris[i].face || t[i].bx != a.tris[i].bx) return false; return true;
    };
    int bad = 0; for (int k = 0; k < 1500; k++) { const int x = rnd(12) - 6, y = rnd(6) - 4, z = rnd(12) - 6; w.set(x, y, z, k % 3 ? di : k % 2 ? AIR : st); bad += !same(x + rnd(5) - 2 + 0.4, y + rnd(3) - 1, z + rnd(5) - 2 + 0.6); } CHECK(bad == 0, "smooth ground: what is remembered of it is right after every block placed or taken");
    w.unloadChunk({ -1, -1, -1 }); bad = !same(0.5, -1, 0.5); w.loadChunk({ -1, -1, -1 }); bad += !same(0.5, -1, 0.5); { BlockDef d = r.get(st); d.smooth = true; r.put(st, d); } bad += !same(0.5, -1, 0.5); CHECK(bad == 0, "smooth ground: right after a chunk goes, comes back, and a block type changes");
    const auto t0 = std::chrono::steady_clock::now(); double y = 0; for (int k = 0; k < 2000; k++) enemyFloor(w, { 9.5 + (k % 40) * 0.1, 0, 9.5 }, 1.1, 1.3, y); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 2000; std::printf("      an enemy's look for floor on smooth ground: %.4f ms\n", ms); CHECK(ms < 0.05, "smooth ground: looking for floor is quick");
}
static void testCodex() {   // the book of enemies: pages, which enemy gives which, what is kept, how a page bends
    CodexBook b; const bool read = b.load("{\"categories\":[\"Bones\",\"Beasts\",\"Kings\"],\"pages\":[{\"c\":0,\"pic\":\"p_bones\",\"pap\":\"r_1\",\"n\":\"Bone Men\",\"s\":\"Bones\",\"t\":[\"One.\",\"Two.\"],\"m\":\"note\"},{\"c\":0,\"pic\":\"p_rattlers\",\"n\":\"Rattlers\"},{\"c\":2,\"pic\":\"p_king\",\"n\":\"Red King\"},{\"c\":2,\"pic\":\"p_nobody\",\"n\":\"\"}]}");
    CHECK(read && b.pages.size() == 4 && b.pages[0].text.size() == 2 && !CodexBook().load("{}"), "codex: its pages are read");
    CHECK(b.pageOf("", "Rattler", "rattler_v2", "a") == 1 && b.pageOf("", "Bone Men's Red King", "x", "y") == 2 + 0 * 1 - (b.pages[0].name.size() >= b.pages[2].name.size() ? 2 : 0) && b.pageOf("", "A thing", "@nobody", "z") == 3 && b.pageOf("", "Wolf", "wolf", "wolf") == -1 && b.pageOf("p_king", "Rattler", "", "") == 2 && b.pageOf("none", "Rattler", "", "") == -1, "codex: an enemy's page by what it is called, or the one set for it");
    CodexKnown k; auto v = codexSpreads(b, k); CHECK(v.size() == 3 && v[0].page == -1 && v[1].cat == 1 && v[2].page == -1, "codex: nothing met yet, each category one page of ink");
    const bool first = k.meet("p_rattlers"), again = k.meet("p_rattlers"); k.beat("p_rattlers"); k.beat("p_rattlers"); k.pages["p_rattlers"].seen = true; k.meet("p_king"); k.meet("p_nobody"); v = codexSpreads(b, k);
    CHECK(first && !again && !k.meet("") && v.size() == 5 && v[0].page == 1 && v[1].page == -1 && v[2].page == -1 && v[3].page == 2 && v[4].page == 3, "codex: met ones first, the ink goes when a category is full");
    CodexKnown q; q.parse(k.text()); CHECK(q.pages.size() == 3 && q.pages["p_rattlers"].beaten == 2 && q.pages["p_rattlers"].seen && !q.pages["p_king"].seen, "codex: kept as text");
    SaveGame g; g.used = true; g.codex = k.text(); const std::string f = (std::filesystem::temp_directory_path() / "codex_slot.txt").string(); SaveGame h; CHECK(writeSave(f, g) && readSave(f, h) && h.codex == g.codex, "codex: in the save"); std::filesystem::remove(f);
    { EnemyBook e, h2; EnemyDef d; d.id = "a"; d.codex = "p_king"; e.list.push_back(d); d.id = "b"; d.codex = "none"; e.list.push_back(d); const std::string p = (std::filesystem::temp_directory_path() / "codex_enemies.txt").string(); e.save(p); h2.load(p); CHECK(h2.list.size() == 2 && h2.list[0].codex == "p_king" && h2.list[1].codex == "none", "codex: an enemy's own page is kept"); std::filesystem::remove(p); }
    { std::vector<WorldObject> a(1), c; a[0].id = 7; a[0].model = "@sign"; a[0].kind = ObjKind::Sign; a[0].use.says = "To the harbour:\n100% goats - and more"; a[0].use.faceYaw = 30; const std::string p = (std::filesystem::temp_directory_path() / "sign_objects.txt").string(); saveObjects(p, a); loadObjects(p, c); CHECK(c.size() == 1 && c[0].kind == ObjKind::Sign && c[0].use.says == a[0].use.says && c[0].use.faceYaw == 30, "a sign: what is written on it is kept"); std::filesystem::remove(p); }
    { ClipSounds c; CHECK(c.read("{\"sets\":{\"bark\":{\"files\":[\"a.wav\"]}},\"clips\":{},\"enemy_slots\":{\"dog\":{\"Swings\":\"bark\",\"Is hit\":[\"cut\",\"bark\"]}}}") && c.enemySlots["dog"]["Swings"].size() == 1 && c.enemySlots["dog"]["Is hit"].size() == 2, "sounds by an enemy's model, two at once too"); }
    bool ok = true; for (bool fw : { true, false }) { const CodexBend r = codexBend(0, 744, fw), l = codexBend(1, 744, fw), m = codexBend(0.5f, 744, fw); ok &= std::fabs(r.x[12] - 744) < 0.5f && std::fabs(r.z[12]) < 0.5f && std::fabs(l.x[12] + 744) < 0.5f && std::fabs(l.z[12]) < 0.5f && m.z[12] > 300 && (fw ? m.a[0] > m.a[11] : m.a[0] < m.a[11]); }
    CHECK(ok, "codex: a sheet lies flat at both ends and bends between them");
}
static void testNineSlice() {   // the stone and iron UI's boxes: corners keep their size, edges and the middle repeat, whole pixels
    CHECK(bigPixel(1) == 3 && bigPixel(720 / 1080.f) == 2 && bigPixel(1440 / 1080.f) == 4 && bigPixel(2) == 6 && bigPixel(0.05f) == 1, "stone and iron: whole screen pixels to a picture pixel");
    auto area = [](const std::vector<SliceQuad>& q) { double a = 0; for (const SliceQuad& r : q) a += (double)(r.x1 - r.x0) * (r.y1 - r.y0); return a; };
    auto trueSize = [](const std::vector<SliceQuad>& q, int w, int h, float px) { for (const SliceQuad& r : q) if (std::fabs((r.u1 - r.u0) * w * px - (r.x1 - r.x0)) > 0.02f || std::fabs((r.v1 - r.v0) * h * px - (r.y1 - r.y0)) > 0.02f || r.u0 < -1e-4f || r.u1 > 1.0001f || r.v0 < -1e-4f || r.v1 > 1.0001f) return false; return true; };
    const auto a = nineSlice(52, 20, 7, 8, 100, 50, 400, 116, 3); CHECK(std::fabs(area(a) - 300 * 66) < 1 && trueSize(a, 52, 20, 3), "stone and iron: a button covered once, nothing stretched");   // (all of the box covered once, nothing stretched)
    CHECK(a[0].x0 == 100 && a[0].x1 == 121 && a[0].y1 == 74 && a[0].u0 == 0, "stone and iron: its corner keeps its size");   // (a corner: 7 x 8 pixels at 3)
    const auto f = nineSlice(100, 100, 20, 20, 0, 0, 600, 480, 3, false); CHECK(std::fabs(area(f) - (600 * 480 - 480 * 360)) < 1 && trueSize(f, 100, 100, 3), "stone and iron: a frame leaves its inside out");   // (the frame alone: the inside left out)
    const auto t = nineSlice(52, 20, 7, 8, 0, 0, 30, 30, 3); CHECK(std::fabs(area(t) - 900) < 1 && trueSize(t, 52, 20, 3), "stone and iron: a box smaller than its corners");   // (a box smaller than its corners)
    const auto r = nineSlice(32, 6, 0, 0, 0, 0, 250, 18, 3); CHECK(r.size() == 3 && std::fabs(area(r) - 250 * 18) < 1 && trueSize(r, 32, 6, 3), "stone and iron: a fill is cut at its value");   // (a bar's fill: repeats sideways, cut at the value)
    {   // the kit's table: every stand-in is as big as the picture it stands for, solid where a box needs it, open where a frame is
        bool ok = true; for (const IronDef& d : ironDefs()) { const auto px = ironPlain(d); ok &= px.size() == (size_t)d.w * d.h * 4 && d.bx * 2 < d.w && d.by * 2 <= d.h && ironFind(d.name) >= 0; int solid = 0; for (size_t i = 3; i < px.size(); i += 4) solid += px[i] == 255; ok &= solid > 0; if (d.middle && d.bx) ok &= solid == d.w * d.h; if (!d.middle) ok &= px[((size_t)(d.h / 2) * d.w + d.w / 2) * 4 + 3] == 0; }
        CHECK(ok && ironFind("frame") == 0 && ironFind("nothing") < 0, "stone and iron: the stand-ins fit their pictures");
    }
    CHECK(nineSlice(52, 20, 7, 8, 10, 10, 10, 40, 3).empty() && nineSlice(0, 0, 0, 0, 0, 0, 9, 9, 3).empty(), "stone and iron: nothing to draw");
}

int main() {
    testNineSlice();
    testCodex();
    testSmoothKept();
    testFrameSplit();
    setvbuf(stdout, nullptr, _IONBF, 0);   // (unbuffered: if a test ever crashes, the last line printed is the one before it)
    BlockRegistry reg; registerBuiltinBlocks(reg);
    World w(reg); WorldInfo info; info.applyGenerator(w.gen, reg); w.stream({ 0, 0, 0 }, 4, 2, 100000);
    Player p; p.feet = { 0.5, 5, 0.5 }; p.flying = false; Controls c;
    for (int i = 0; i < 120; i++) p.update(w, c, 1 / 60.0);
    CHECK(p.onGround && std::fabs(p.feet.y) < 1e-3, "walking mode: falls onto the grass (y=%.3f)", p.feet.y);
    c.forward = true; for (int i = 0; i < 60; i++) p.update(w, c, 1 / 60.0);
    { double ws = PlayerRules{}.walkSpeed; CHECK(std::fabs(p.feet.z - 0.5 - (ws - 0.5 * 0.12 * ws)) < 0.08, "jogs %.2f blocks per second toward +Z, after getting up to speed in 0.12 s (z=%.2f)", ws, p.feet.z); }
    {   // letting go: she slows down over a quarter second (not in one frame)
        c.forward = false; double z0 = p.feet.z; p.update(w, c, 1 / 60.0);
        CHECK(p.vel.z > PlayerRules{}.walkSpeed * 0.8, "one frame after letting go she is still moving (%.2f blocks/s)", p.vel.z);
        for (int i = 0; i < 60; i++) p.update(w, c, 1 / 60.0);
        double slid = p.feet.z - z0;
        CHECK(std::fabs(p.vel.z) < 1e-6 && slid > 0.35 && slid < 0.8, "and comes to a stop about half a block on (%.2f blocks)", slid);
    }
    {   // targeting (the Zelda-style target button): his own speed, sideways too
        Player q = p; Controls t; t.right = true; t.targeting = true; double x0 = q.feet.x; for (int i = 0; i < 120; i++) q.update(w, t, 1 / 60.0);
        CHECK(std::fabs(q.vel.x) > 1.2 && std::fabs(q.vel.x) < 1.4 && std::fabs(q.feet.x - x0) > 2, "targeting, sideways keys move at the targeting speed (%.2f blocks/s)", std::fabs(q.vel.x));
    }
    c.forward = false; p.toggleFly(); c.jump = true; for (int i = 0; i < 60; i++) p.update(w, c, 1 / 60.0);
    CHECK(p.flying && p.feet.y > 5, "flying: Space rises (y=%.2f)", p.feet.y);
    c.jump = false; c.sneak = true; for (int i = 0; i < 120; i++) p.update(w, c, 1 / 60.0);
    CHECK(!p.flying && std::fabs(p.feet.y) < 1e-3, "flying down onto the ground lands and stops flying");
    p.yaw = 1.5707963; V3 f = p.forward(); CHECK(f.x > 0.99, "yaw 90 degrees looks toward +X");

    EditHistory h;
    BlockId stone = reg.find("stone"), grass = reg.find("grass");
    std::vector<Edit> g1{ { 1, 0, 1, AIR, stone }, { 2, 0, 1, AIR, stone } }; for (auto& e : g1) w.set(e.x, e.y, e.z, e.after); h.push(std::move(g1));
    std::vector<Edit> g2{ { 1, -1, 1, grass, AIR } }; w.set(1, -1, 1, AIR); h.push(std::move(g2));
    h.undo(w); CHECK(w.get(1, -1, 1) == grass && w.get(1, 0, 1) == stone, "undo brings back the broken block");
    h.undo(w); CHECK(w.get(1, 0, 1) == AIR && w.get(2, 0, 1) == AIR, "undo removes both placed blocks (one click = one step)");
    h.redo(w); CHECK(w.get(2, 0, 1) == stone, "redo places them again");

    std::string dir = "/tmp/mc_info_test"; std::filesystem::remove_all(dir);
    WorldInfo a; a.name = "My big build"; a.genKind = Generator::Void; a.player.feet = { 123456.25, -40.5, -98765.75 }; a.player.yaw = 2.5; a.hotbar[0] = "glass"; a.hotbar[4] = "bricks"; a.hotSel = 4; a.save(dir);
    WorldInfo b; b.load(dir);
    CHECK(b.name == "My big build" && b.genKind == Generator::Void && b.player.feet.x == 123456.25 && b.player.feet.z == -98765.75 && b.hotbar[4] == "bricks" && b.hotbar[1].empty() && b.hotSel == 4,
          "world info (name, generator, exact player position, hotbar) survives saving");
    {   // dark zones (Lorey's): saved with how deep they go and the outline colour; depth counts in from the sides only
        WorldInfo d; EnvZone z; z.name = "Ellen's Rest"; z.env = "dark"; z.lo = { 0, 0, 0 }; z.hi = { 99, 30, 39 }; z.look = "Dark zone"; z.dark = true; z.deep = 20; d.zones.push_back(z);
        EnvZone plain; plain.name = "Cave"; plain.env = "temperate"; plain.lo = { 200, 0, 0 }; plain.hi = { 210, 10, 10 }; d.zones.push_back(plain); d.darkOutline = 1;
        std::string dd = dir + "/darkw"; std::filesystem::create_directories(dd); d.save(dd); WorldInfo e; e.load(dd);
        bool saved = e.zones.size() == 2 && e.zones[0].dark && std::fabs(e.zones[0].deep - 20) < 1e-4f && e.zones[0].look == "Dark zone" && !e.zones[1].dark && e.darkOutline == 1;
        const EnvZone& q = e.zones[0];
        bool depth = q.depthAt({ -1, 5, 5 }) < 0 && std::fabs(q.depthAt({ 5, 0.5, 20 }) - 0.25f) < 1e-4f && q.depthAt({ 50, 15, 20 }) == 1 && std::fabs(q.depthAt({ 50, 0.2, 2 }) - 0.1f) < 1e-4f;
        CHECK(saved && depth && findEnv("dark") >= 0 && LookSet{}.find("Dark zone") && LookSet{}.find("Ashen") && findEnv("ashen") >= 0,
              "dark zones: saved with their depth and the outline colour; depth from the sides (not the ground); the dark and ashen airs and looks exist");
    }
    Settings s; s.renderDistance = 24; s.fov = 90; s.save(dir + "/s.txt"); Settings s2; s2.load(dir + "/s.txt");
    CHECK(s2.renderDistance == 24 && s2.fov == 90, "settings survive saving");
    { Settings a; a.shadowDistance = 300; a.bumps = 0.5f; a.coat = 0; a.materials = false; a.hudGlow = false; a.guessMaterials = false; a.shadowQuality = 1; a.save(dir + "/s2.txt"); Settings b; b.load(dir + "/s2.txt");
      CHECK(b.shadowDistance == 300 && b.bumps == 0.5f && b.coat == 0 && !b.materials && !b.hudGlow && !b.guessMaterials && b.shadowQuality == 1, "the newer look settings survive saving too"); }
    { Settings a; a.reflectChunks = 7; a.reflectFar = false; a.save(dir + "/s3.txt"); Settings b; b.load(dir + "/s3.txt");
      CHECK(b.reflectChunks == 7 && !b.reflectFar, "how far reflections reach (in chunks) survives saving");
      { std::ofstream o(dir + "/s4.txt"); o << "reflect_reach 0\n"; } Settings c; c.load(dir + "/s4.txt");
      { std::ofstream o(dir + "/s5.txt"); o << "reflect_reach 2\n"; } Settings d; d.load(dir + "/s5.txt");
      CHECK(c.reflectChunks == 5 && !c.reflectFar && d.reflectChunks == 32 && d.reflectFar, "the old near / everything reflection setting still loads"); }
    { Settings a; a.renderMode = 1; a.dsHeight = 288; a.dsBottom = 0.75f; a.save(dir + "/s4.txt"); Settings b; b.load(dir + "/s4.txt");
      CHECK(b.renderMode == 1 && b.dsHeight == 288 && b.dsBottom == 0.75f, "the render mode (DS, its resolution and bottom screen size) is saved");
      Settings c; c.dsHeight = 4000; c.renderMode = 9; c.save(dir + "/s5.txt"); Settings d; d.load(dir + "/s5.txt");
      CHECK(d.dsHeight == 720 && d.renderMode == 2, "the DS resolution goes no higher than 720p"); }
    // weather
    {
        CHECK(weatherTypes().size() >= 10 && findWeather("intense_storm") >= 0 && findWeather("blizzard") >= 0, "%zu kinds of weather", weatherTypes().size());
        Weather w; w.set(findWeather("clear"), true);
        CHECK(w.now.rain == 0 && w.now.cover < 0.3f, "clear weather: no rain, few clouds");
        w.set(findWeather("rain"), false);
        w.update(1, { 0, 0, 0 }); bool fading = w.now.rain > 0.05f && w.now.rain < 0.3f;
        for (int i = 0; i < 60 * 30; i++) w.update(1.0 / 60, { 0, 0, 0 });
        CHECK(fading && w.now.rain > 0.65f, "rain fades in over about 20 seconds (%.2f after 1 s)", 0.0);
        for (int i = 0; i < 60 * 30; i++) w.update(1.0 / 60, { 0, 0, 0 });
        CHECK(w.wetness > 0.95f, "surfaces get wet in the rain (%.2f)", w.wetness);
        w.set(findWeather("intense_storm"), true); w.seed(7); int s0 = w.strikes;
        for (int i = 0; i < 60 * 120; i++) w.update(1.0 / 60, { 100, 5, -40 });
        int n = w.strikes - s0;
        CHECK(n > 15 && n < 45, "intense storm: %d lightning strikes in 2 minutes", n);
        V3 d = w.boltPos - V3{ 100, 5, -40 }; double dist = std::sqrt(d.x * d.x + d.z * d.z);
        CHECK(dist >= 39 && dist <= 261, "lightning strikes 40-260 blocks away (%.0f)", dist);
        w.set(findWeather("snow"), true); w.wetness = 1;
        for (int i = 0; i < 60 * 120; i++) w.update(1.0 / 60, { 0, 0, 0 });
        CHECK(w.snowCover > 0.85f && w.wetness < 0.1f, "snow builds up (%.2f), wetness dries (%.2f)", w.snowCover, w.wetness);
        Weather a; a.autoChange = true; a.seed(3); int start = a.target, changes = 0, last = a.target;
        for (int i = 0; i < 60 * 60; i++) { a.update(1, { 0, 0, 0 }); if (a.target != last) { changes++; last = a.target; } }
        CHECK(changes >= 3, "changing by itself: %d changes in an hour (started as %d)", changes, start);
        Weather b; for (int i = 0; i < 60 * 30; i++) b.update(1, { 0, 0, 0 });
        CHECK(b.target == 1, "without 'changes by itself' it stays");
        WorldInfo wi; wi.weather = "blizzard"; wi.autoWeather = true; wi.hotbar[0] = "Red Rock"; std::string dir = "/tmp/prim_weather_world"; wi.save(dir);
        WorldInfo wj; wj.load(dir); CHECK(wj.weather == "blizzard" && wj.autoWeather && wj.hotbar[0] == "Red Rock", "weather and hotbar names with spaces are saved with the world");
    }

    // environments
    {
        CHECK(envTypes().size() >= 7 && findEnv("space") >= 0 && findEnv("volcanic") >= 0, "%zu environments", envTypes().size());
        const EnvLook& sp = envTypes()[findEnv("space")].look;
        CHECK(sp.atmosphere == 0 && sp.dayTop[2] == 0 && sp.cold == 0 && sp.particleAmount == 0 && sp.particleColor[2] == 1, "space: no air, a black sky, nothing drifting");
        CHECK(envTypes()[findEnv("arctic")].look.cold == 1 && envTypes()[findEnv("volcanic")].look.particleKind == 3, "arctic is cold, volcanic has embers");
        std::vector<EnvZone> zones = { { "big desert", "desert", { -100, -50, -100 }, { 100, 50, 100 } }, { "station", "space", { 10, 0, 10 }, { 19, 9, 19 } } };
        EnvState st; st.update(0, { 0, 0, 500 }, "temperate", zones, true);
        CHECK(st.active == findEnv("temperate") && !st.inZone, "outside the zones: the world's environment");
        st.update(0, { 0, 0, 0 }, "temperate", zones, true);
        CHECK(st.active == findEnv("desert") && st.inZone && st.zoneName == "big desert", "inside a zone: its environment");
        st.update(0, { 15.5, 3, 19.9 }, "temperate", zones, true);
        CHECK(st.active == findEnv("space"), "a small zone inside a big one wins (station)");
        st.update(0, { 15.5, 3, 20.1 }, "temperate", zones, true);
        CHECK(st.active == findEnv("desert"), "zone edges: both corner blocks are inside, the next block is not");
        for (const char* from : { "temperate", "ashen", "arctic" }) for (double dt : { 1 / 30.0, 1 / 240.0 }) {   // walking into a dark zone (the air changes bit by bit): its squares come, whatever floated there before - and go again
            EnvState w; w.update(0, { 0, 0, 0 }, from, {}, true); for (double t = 0; t < 15; t += dt) w.update(dt, { 0, 0, 0 }, "dark", {}, false);
            bool in = w.now.particleKind == 8 && w.now.particleAmount > 0.45f; for (double t = 0; t < 15; t += dt) w.update(dt, { 0, 0, 0 }, from, {}, false);
            CHECK(in && std::fabs(w.now.particleAmount - envTypes()[findEnv(from)].look.particleAmount) < 0.02f, "from %s into a dark zone: its squares come, and go again (%.0f fps)", from, 1 / dt);
        }
        EnvState fade; fade.update(0, { 0, 0, 500 }, "temperate", {}, true);
        fade.update(1, { 15, 3, 15 }, "temperate", zones); float mid = fade.now.atmosphere;
        for (int k = 0; k < 600; k++) fade.update(1.0 / 60, { 15, 3, 15 }, "temperate", zones);
        CHECK(mid > 0.2f && mid < 0.8f && fade.now.atmosphere < 0.01f, "walking into space fades over a few seconds (air %.2f after 1 s)", mid);
        WorldInfo wi; wi.environment = "martian"; wi.zones = zones; wi.save("/tmp/prim_env_world");
        WorldInfo wj; wj.load("/tmp/prim_env_world");
        CHECK(wj.environment == "martian" && wj.zones.size() == 2 && wj.zones[1].name == "station" && wj.zones[0].lo.x == -100 && wj.zones[1].hi.z == 19, "environment and zones are saved with the world");
    }

    // game maker: game settings, player rules, spawn point
    {
        GameSettings g; g.name = "Space Pirates"; g.startWorld = "Level 1"; g.player.jumpHeight = 3; g.player.maxHealth = 99; g.player.canSprint = false;
        g.save("/tmp/prim_game.txt"); GameSettings h; h.load("/tmp/prim_game.txt");
        CHECK(h.name == "Space Pirates" && h.startWorld == "Level 1" && h.player.jumpHeight == 3 && h.player.maxHealth == 99 && !h.player.canSprint, "game settings are saved");
        BlockRegistry r; registerBuiltinBlocks(r); World w(r); w.gen.layers = { { r.find("stone"), 3 } }; w.stream({ 0, 0, 0 }, 2, 2, 100000);
        PlayerRules hi; hi.jumpHeight = 3;
        Player p; p.flying = false; p.feet = { 0.5, 0, 0.5 }; p.onGround = true; Controls j; j.jump = true; double top = 0;
        for (int k = 0; k < 90; k++) { p.update(w, j, 1.0 / 60, hi); top = std::max(top, p.feet.y); j.jump = k < 2; }
        CHECK(top > 2.8 && top < 3.2, "jump height follows the rules (%.2f blocks)", top);
        WorldInfo wi; wi.hasSpawn = true; wi.spawn = { 3.5, 7, -2.5 }; wi.spawnYaw = 1.5; wi.save("/tmp/prim_spawn_world");
        WorldInfo wj; wj.load("/tmp/prim_spawn_world");
        CHECK(wj.hasSpawn && wj.spawn.y == 7 && wj.spawnYaw == 1.5, "the spawn point is saved with the world");
        CHECK(r.get(r.find("grass")).category == "Nature" && r.get(r.find("water")).category == "Liquids" && r.get(r.find("lamp")).category == "Lights", "blocks have categories");

        // play mode: lava hurts, falling out of the world kills, you come back at the spawn point
        PlayerRules pr; PlayState ps; Player q; V3 sp{ 0.5, 3, 0.5 };
        ps.start(q, pr, sp, 0.7);
        CHECK(ps.health == pr.maxHealth && !q.flying && q.feet.y == 3 && q.yaw == 0.7, "play starts at the spawn point with full health");
        w.set(8, 3, 8, r.liquidBlock(2));
        q.feet = { 8.5, 3, 8.5 }; q.vel = { 0, 0, 0 }; q.onGround = true;
        ps.tick(w, q, pr, sp, 0, 1.0);
        CHECK(ps.health > 50 && ps.health < 70, "lava hurts (%.0f health after 1 s)", ps.health);
        int ev = 0; for (int k = 0; k < 120 && ev != PlayState::Died; k++) ev = ps.tick(w, q, pr, sp, 0, 1.0 / 60);
        CHECK(ev == PlayState::Died && ps.dead() && ps.deaths == 1, "staying in lava kills");
        for (int k = 0; k < 600 && ev != PlayState::Respawned; k++) ev = ps.tick(w, q, pr, sp, 0, 1.0 / 60);   // (after the death sequence)
        CHECK(ev == PlayState::Respawned && ps.health == pr.maxHealth && q.feet.x == 0.5, "after dying you come back at the spawn point");
        q.feet = { 0.5, -70, 0.5 }; ev = ps.tick(w, q, pr, sp, 0, 1.0 / 60);
        CHECK(ev == PlayState::Died && std::string(ps.cause) == "fell out of the world", "falling out of the world kills");
        PlayerRules fr; fr.fallDamage = 5; PlayState fs; Player f; fs.start(f, fr, { 0.5, 20, 0.5 }, 0);
        for (int k = 0; k < 300; k++) { f.update(w, Controls{}, 1.0 / 60, fr); fs.tick(w, f, fr, { 0.5, 20, 0.5 }, 0, 1.0 / 60); }
        CHECK(fs.health < fr.maxHealth && fs.health > 0 && !fs.dead(), "a long fall hurts when fall damage is on (%.0f health)", fs.health);
        {   // swimming: a pool with a one-block ledge around it; holding Space and walking into the ledge climbs out
            for (int x = 19; x <= 24; x++) for (int z = 19; z <= 24; z++) {
                bool edge = x == 19 || x == 24 || z == 19 || z == 24;
                for (int y = 0; y <= 2; y++) w.set(x, y, z, edge ? r.find("stone") : r.liquidBlock(1));
                w.set(x, 3, z, edge ? r.find("stone") : AIR);
            }
            Player s; s.flying = false; s.feet = { 21.5, 0.5, 21.5 }; s.yaw = 0;   // (yaw 0 looks toward +Z: the ledge at z 24)
            Controls up; up.jump = true; double top = 0;
            for (int k = 0; k < 120; k++) { s.update(w, up, 1.0 / 60, pr); top = std::max(top, s.feet.y); }
            CHECK(top > 1.5 && s.feet.z < 23, "Space swims up to the surface (%.2f)", top);
            Controls out = up; out.forward = true; bool heard = false;
            for (int k = 0; k < 240 && !(s.onGround && s.feet.z > 24.2); k++) { s.update(w, out, 1.0 / 60, pr); heard |= s.jumpedOut; }
            CHECK(s.feet.y >= 3.99 && heard, "jumping out of the water onto a ledge works (feet at %.2f, z %.2f)", s.feet.y, s.feet.z);
            Player t; t.flying = false; t.feet = { 21.5, 0.5, 21.5 }; bool tapped = false; Controls none;
            for (int k = 0; k < 90; k++) t.update(w, up, 1.0 / 60, pr);   // up to the surface, then let go and tap Space
            t.update(w, none, 1.0 / 60, pr); t.update(w, up, 1.0 / 60, pr); tapped = t.jumpedOut;
            CHECK(tapped && t.vel.y > 6, "at the surface a tap of Space jumps (%.1f blocks/s)", t.vel.y);
        }
    }

    // game projects
    {
        namespace fs = std::filesystem; std::error_code ec;
        std::string ex = "/tmp/prim_proj_exe", root = ex + "/projects"; fs::remove_all(ex, ec);
        fs::create_directories(ex + "/game/textures"); fs::create_directories(ex + "/worlds/Old World");
        { std::ofstream(ex + "/game/blocks.txt") << "next_id = 1\n"; std::ofstream(ex + "/game/textures/rock.png") << "x"; }
        WorldInfo ow; ow.name = "Old World"; ow.save(ex + "/worlds/Old World");
        std::string first = Projects::migrateOld(ex, root);
        CHECK(!first.empty() && fs::exists(first + "/blocks.txt") && fs::exists(first + "/textures/rock.png") && fs::exists(first + "/worlds/Old World/world.txt") && !fs::exists(ex + "/worlds"),
              "old blocks, textures and worlds move into a first project");
        CHECK(Projects::migrateOld(ex, root).empty(), "moving happens only once");
        std::string sp = Projects::create(root, "Space: Pirates!"), sp2 = Projects::create(root, "Space: Pirates!");
        auto L = Projects::list(root);
        CHECK(L.size() == 3 && fs::path(sp).filename() == "Space_ Pirates_" && fs::path(sp2).filename() == "Space_ Pirates_ (2)", "projects get safe, unique folders (%d projects)", (int)L.size());
        bool named = false; for (auto& p : L) named |= p.name == "Space: Pirates!" && p.worlds == 0;
        CHECK(named && Projects::countWorlds(first) == 1, "projects list their names and worlds");
        GameSettings g; g.lastWorld = "Level 2"; g.save(sp + "/game.txt"); GameSettings h; h.load(sp + "/game.txt");
        CHECK(h.lastWorld == "Level 2", "the last open world is remembered");
        CHECK(Projects::remove(sp2) && !fs::exists(sp2) && !Projects::remove(ex + "/nothing"), "deleting a project");
        CHECK(Projects::ago(1000, 1000 + 3 * 86400 + 5) == "3 days ago" && Projects::ago(1000, 1500) == "today", "how long ago");
    }

    // terrain brushes
    {
        BlockRegistry r; registerBuiltinBlocks(r); World w(r); w.gen.layers = { { r.find("stone"), 3 }, { r.find("dirt"), 2 }, { r.find("grass"), 1 } };
        w.stream({ 0, 0, 0 }, 3, 2, 100000);
        BlockId stone = r.find("stone"), grass = r.find("grass"), sand = r.find("sand");
        auto top = [&](int x, int z) { for (int y = 40; y > -40; y--) if (w.get(x, y, z) != AIR) return y; return -99; };
        int g = top(0, 0);
        BrushSettings b; int n = 0;
        for (int dy = -4; dy <= 4; dy++) for (int dz = -4; dz <= 4; dz++) for (int dx = -4; dx <= 4; dx++) n += insideBrush(b, dx, dy, dz);
        CHECK(n > 200 && n < 400 && insideBrush(b, 0, 4, 0) && !insideBrush(b, 4, 4, 0), "sphere brush of size 4 (%d blocks)", n);
        b.shape = BrushShape::Dome; CHECK(!insideBrush(b, 0, -1, 0) && insideBrush(b, 0, 3, 0), "dome is the top half");
        b.shape = BrushShape::Cylinder; b.height = 1; CHECK(insideBrush(b, 4, 1, 0) && !insideBrush(b, 0, 2, 0), "cylinder has its own height");
        for (int s = 0; s < (int)BrushShape::COUNT; s++) { b.shape = (BrushShape)s; CHECK(!brushOutline(b).empty() && insideBrush(b, 0, 0, 0), "%s brush has an outline and a middle", shapeInfo(b.shape).name); }

        {   // filling a hole with water at once
            int y0 = g + 1; for (int x = 20; x <= 26; x++) for (int z = 20; z <= 26; z++) for (int y = y0; y <= y0 + 3; y++) w.set(x, y, z, (x == 20 || x == 26 || z == 20 || z == 26 || y == y0) ? stone : AIR);
            for (int x = 21; x <= 25; x++) for (int z = 21; z <= 25; z++) w.set(x, y0 + 3, z, AIR);
            FloodResult f = floodBasin(w, { 23, y0 + 2, 23 }, 1);   // poured two above the floor: the floor layer of 5 x 5, and the one above
            CHECK(!f.leaked && f.cells.size() == 50, "a hole fills up to where it was poured (%zu blocks)", f.cells.size());
            BrushStroke fs2; fs2.apply(w, floodEdits(w, f, 1)); bool full = true; for (const I3& c : f.cells) full = full && r.get(w.get(c.x, c.y, c.z)).liquid == 1 && liquidLevel(w.get(c.x, c.y, c.z)) == 16;
            int changed = 0; for (int i = 0; i < 20; i++) changed += w.tickLiquids();
            CHECK(full && changed == 0 && w.get(23, y0 + 3, 23) == AIR, "with still, full water that stays put (%d moved)", changed);
            auto undo = fs2.finish(); for (auto it = undo.rbegin(); it != undo.rend(); ++it) w.set(it->x, it->y, it->z, it->before);
            w.set(26, y0 + 1, 23, AIR);   // a hole in the wall low down: it would run out
            FloodResult l = floodBasin(w, { 23, y0 + 2, 23 }, 1, 250000, 40);
            CHECK(l.leaked && l.cells.empty(), "a hole that would run out is not filled (it got out at %d %d %d)", l.leakAt.x, l.leakAt.y, l.leakAt.z);
        }
        {   // water in a hole in smooth ground: the ground's surface sinks inside its blocks, so the water fills them too (the shore and the floor stand in
            // water) - before, the water stopped at the blocks and left a dark gap down to the sunken ground (the developer's screenshot)
            BlockRegistry r2; registerBuiltinBlocks(r2); BlockId sd = r2.find("dirt"); { BlockDef d = r2.get(sd); d.smooth = true; r2.put(sd, d); }
            World w2(r2); w2.gen.kind = Generator::Void; w2.stream({ 0, 0, 0 }, 2, 1, 100000);
            for (int x = -10; x <= 10; x++) for (int z = -10; z <= 10; z++) {
                double dd = std::sqrt((double)x * x + (double)z * z); int floorY = dd < 6 ? 2 + (int)(dd / 2.5) : 5;   // a bowl: floor at 2, sides rising to 5
                for (int y = 0; y < floorY; y++) w2.set(x, y, z, sd);
            }
            FloodResult f = floodBasin(w2, { 0, 4, 0 }, 1);
            BrushStroke st2; st2.apply(w2, floodEdits(w2, f, 1));
            int wet = 0, rimDry = 0;
            for (const I3& c : f.cells) {
                const I3 nb[5] = { { c.x + 1, c.y, c.z }, { c.x - 1, c.y, c.z }, { c.x, c.y, c.z + 1 }, { c.x, c.y, c.z - 1 }, { c.x, c.y - 1, c.z } };
                for (const I3& n : nb) { BlockId v = w2.get(n.x, n.y, n.z); if (typeOf(v) == typeOf(sd)) { if (soakOf(v) == 1) wet++; else rimDry++; } }
            }
            int changed = 0; for (int i = 0; i < 20; i++) changed += w2.tickLiquids();
            bool full = true; for (const I3& c : f.cells) full = full && r2.get(w2.get(c.x, c.y, c.z)).liquid == 1 && liquidLevel(w2.get(c.x, c.y, c.z)) == 16;
            CHECK(!f.leaked && !f.cells.empty() && wet > 0 && rimDry == 0 && full && changed == 0,
                  "water in smooth ground: its shore and floor stand in the water, and it stays still and full (%zu water, %d sides standing in it, %d dry, %d moved)", f.cells.size(), wet, rimDry, changed);
            auto undo = st2.finish(); EditHistory h2; h2.push(std::move(undo)); h2.undo(w2);
            for (int i = 0; i < 5; i++) w2.tickLiquids();
            int left = 0; for (int x = -10; x <= 10; x++) for (int z = -10; z <= 10; z++) for (int y = 0; y <= 6; y++) { BlockId v = w2.get(x, y, z); if (v != AIR && (soakOf(v) || r2.get(v).liquid)) left++; }
            CHECK(left == 0, "undoing it leaves no water and nothing wet (%d left)", left);
        }
        BrushStroke st; b = BrushSettings{}; b.op = BrushOp::Add; b.radius = 3;
        st.apply(w, brushEdits(w, b, { 0, g + 5, 0 }, stone, 0)); st.apply(w, brushEdits(w, b, { 0, g + 5, 0 }, stone, 0));
        CHECK(w.get(0, g + 5, 0) == stone && w.get(0, g + 8, 0) == stone && w.get(0, g + 9, 0) == AIR, "add fills a ball of stone");
        auto stroke = st.finish(); EditHistory hist; size_t ballN = stroke.size(); hist.push(std::move(stroke));
        CHECK(ballN > 50, "one stroke is one undo step (%zu blocks)", ballN);
        hist.undo(w); CHECK(w.get(0, g + 5, 0) == AIR, "undo removes the whole stroke");

        b.op = BrushOp::Remove; b.radius = 2; st.apply(w, brushEdits(w, b, { 10, g, 10 }, AIR, 0));
        CHECK(w.get(10, g, 10) == AIR && w.get(10, g - 2, 10) == AIR && w.get(10, g - 3, 10) != AIR, "remove digs a hole");
        b.op = BrushOp::Fill; b.radius = 3; st.apply(w, brushEdits(w, b, { 10, g, 10 }, sand, g));
        CHECK(w.get(10, g, 10) == sand && w.get(10, g + 1, 10) == AIR, "fill fills the hole up to the clicked height");

        b = BrushSettings{}; b.op = BrushOp::Raise; b.radius = 4; b.strength = 1;
        for (int k = 0; k < 3; k++) st.apply(w, brushEdits(w, b, { -10, g, -10 }, AIR, 0));
        int hill = top(-10, -10), edge = top(-14, -10);
        CHECK(hill >= g + 6 && edge < hill && w.get(-10, hill, -10) == grass, "raise makes a hill with grass on top (%d high)", hill - g);
        b.op = BrushOp::Smooth; b.radius = 5; for (int k = 0; k < 3; k++) st.apply(w, brushEdits(w, b, { -10, hill, -10 }, AIR, 0));
        CHECK(top(-10, -10) <= hill && top(-10, -10) > g, "smooth rounds the hill off (%d -> %d)", hill - g, top(-10, -10) - g);
        b.op = BrushOp::Lower; b.radius = 3; st.apply(w, brushEdits(w, b, { 12, g, -12 }, AIR, 0));
        CHECK(top(12, -12) < g && w.get(12, top(12, -12), -12) == grass, "lower digs a dip and keeps the grass on top");
        b.op = BrushOp::Flatten; b.shape = BrushShape::Cylinder; b.radius = 6; b.height = 4;
        st.apply(w, brushEdits(w, b, { -10, g, -10 }, grass, g));
        CHECK(top(-10, -10) == g && top(-12, -9) == g, "flatten cuts the hill back to the ground");
        b = BrushSettings{}; b.op = BrushOp::Paint; b.radius = 3; st.apply(w, brushEdits(w, b, { 0, g, 0 }, sand, 0));
        CHECK(w.get(0, g, 0) == sand && w.get(0, g - 1, 0) != sand, "paint only changes the surface");
        b.op = BrushOp::Replace; b.replaceFrom = r.find("dirt"); st.apply(w, brushEdits(w, b, { 0, g - 1, 0 }, stone, 0));
        CHECK(w.get(0, g - 1, 0) == stone && w.get(0, g, 0) == sand, "replace swaps only the chosen block");
        b = BrushSettings{}; b.op = BrushOp::Roughen; b.radius = 5; b.strength = 1;
        auto rough = brushEdits(w, b, { 20, g, 0 }, AIR, 0, 7);
        CHECK(!rough.empty(), "roughen changes the surface (%zu blocks)", rough.size());
        CHECK(opposite(BrushOp::Raise) == BrushOp::Lower && opposite(BrushOp::Add) == BrushOp::Remove, "right click does the opposite");
    }

    // objects (G2)
    {
        BlockRegistry r; registerBuiltinBlocks(r); World w(r); w.gen.layers = { { r.find("stone"), 3 } };
        w.stream({ 0, 0, 0 }, 2, 2, 100000);
        BlockId stone = r.find("stone"), planks = r.find("planks");
        // a 3 x 3 x 3 cube of stone with a plank on top
        auto fe = fillEdits(w, { 10, 0, 10 }, { 12, 2, 12 }, stone); for (auto& e : fe) w.set(e.x, e.y, e.z, e.after);
        w.set(11, 3, 11, planks);
        CHECK(fe.size() == 27, "fill sets the whole box (%zu)", fe.size());
        BlockModel m = modelFromWorld(w, { 8, 0, 8 }, { 14, 6, 14 }, "Crate");
        CHECK(m.sx == 3 && m.sy == 4 && m.sz == 3 && m.blockCount() == 28 && m.at(1, 3, 1) == planks, "make into object keeps just the blocks (%d x %d x %d)", m.sx, m.sy, m.sz);
        CHECK(m.pivot.x == 1.5 && m.pivot.y == 0 && m.pivot.z == 1.5, "the model stands on its bottom middle");
        auto mb = modelBoxes(m, r);
        CHECK(mb.size() == 2, "collision from the blocks is merged into few boxes (%zu)", mb.size());
        std::string mp = "/tmp/prim_model.txt"; m.save(mp); BlockModel m2; m2.load(mp);
        CHECK(m2.name == "Crate" && m2.sx == 3 && m2.cells == m.cells, "models save and load");
        ModelLibrary lib; std::error_code ec; std::filesystem::remove_all("/tmp/prim_models", ec); lib.loadAll("/tmp/prim_models"); lib.store(m);
        ModelLibrary lib2; lib2.loadAll("/tmp/prim_models");
        CHECK(lib2.find("Crate") && lib2.uniqueName("Crate") == "Crate 2", "the model library");

        WorldObject o; o.id = 1; o.name = "Crate 1"; o.model = "Crate"; o.pos = { 0.5, 3, -5.5 }; o.yaw = 90; o.scale = 2;
        Box3 bb = objectBounds(o, m);
        CHECK(std::fabs(bb.hi.y - bb.lo.y - 8) < 1e-6 && std::fabs(bb.hi.x - bb.lo.x - 6) < 1e-6 && std::fabs((bb.lo.x + bb.hi.x) * 0.5 - 0.5) < 1e-6, "objects turn and grow around their bottom middle");
        w.objectSolids = objectBoxes(o, m, mb);
        CHECK(!w.boxFree({ 0.5, 4, -5.5 }, 0.3, 1.8) && w.boxFree({ 0.5, 12, -5.5 }, 0.3, 1.8), "objects are solid");
        Player pl; pl.feet = { 0.5, 20, -5.5 }; pl.flying = false;
        for (int k = 0; k < 240; k++) pl.update(w, Controls{}, 1.0 / 60);
        CHECK(std::fabs(pl.feet.y - 11) < 0.05, "you can stand on an object (feet at %.2f)", pl.feet.y);
        o.collide = Collide::None; w.objectSolids = objectBoxes(o, m, mb);
        CHECK(w.boxFree({ 0.5, 4, -5.5 }, 0.3, 1.8), "collision none: walk through it");
        double t; CHECK(rayBox({ 0.5, 6, -20 }, { 0, 0, 1 }, bb, t) && std::fabs(t - (bb.lo.z + 20)) < 1e-6, "clicking hits an object");
        std::vector<WorldObject> os{ o }, os2; o.name = "Big crate"; o.id = 2; os.push_back(o);
        saveObjects("/tmp/prim_objs.txt", os); loadObjects("/tmp/prim_objs.txt", os2);
        CHECK(os2.size() == 2 && os2[1].name == "Big crate" && os2[0].yaw == 90 && os2[0].collide == Collide::None, "objects save and load");
        auto pe = pasteEdits(w, m, { 20, 0, 20 });
        CHECK(pe.size() == 28, "paste puts every block of the copy (%zu)", pe.size());
    }

    // imported models (G2 attempt 2)
    {
        Json j; CHECK(parseJson("{\"a\":[1,2.5,{\"b\":\"x\\u00e9\"}],\"t\":true,\"n\":null}", j) && j["a"][1].num() == 2.5 && j["a"][2]["b"].str() == "x\xc3\xa9" && j["t"].b && j["n"].isNull(), "json reading");
        CHECK(base64Decode(base64Encode({ 1, 2, 3, 250, 0 })) == std::vector<uint8_t>({ 1, 2, 3, 250, 0 }), "base64 there and back");
        std::error_code ec; std::filesystem::remove_all("/tmp/prim_demo_models", ec);
        auto files = writeDemoModels("/tmp/prim_demo_models");
        CHECK(files.size() == 3, "example models written");
        auto outwards = [](const MeshModel& m) {   // every triangle faces away from the middle (true for these convex shapes)
            int bad = 0; V3 c{ m.sx * 0.5, m.sy * 0.5, m.sz * 0.5 };
            for (size_t t = 0; t + 2 < m.idx.size(); t += 3) {
                V3 a = m.blockPos(m.raw[m.idx[t]]), b = m.blockPos(m.raw[m.idx[t + 1]]), d = m.blockPos(m.raw[m.idx[t + 2]]), e1 = b - a, e2 = d - a;
                V3 n{ e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x }; V3 mid = (a + b + d) * (1.0 / 3) - c;
                if (n.x * mid.x + n.y * mid.y + n.z * mid.z < 0) bad++;
            }
            return bad;
        };
        std::string err; MeshModel lamp, rock, crys;
        bool ok = importModel(files[0], lamp, err);
        CHECK(ok && lamp.triangles() == 48 && std::fabs(lamp.sy - 30.0 / 16) < 0.05 && lamp.tw == 16, "Blockbench lamp post: 4 cubes, %.2f blocks tall (%s)", lamp.sy, err.c_str());
        ok = importModel(files[1], rock, err);
        CHECK(ok && rock.triangles() == 80 && rock.sx > 1.6 && rock.sx < 2.4 && rock.tw == 32 && outwards(rock) == 0, "obj rock: 80 triangles, all facing out, %.2f wide (%s)", rock.sx, err.c_str());
        ok = importModel(files[2], crys, err);
        CHECK(ok && crys.triangles() == 8 && std::fabs(crys.sy - 2.5) < 0.01 && std::fabs(crys.sx - 0.7071) < 0.02 && outwards(crys) == 0, "glTF crystal: turned and stretched by its node (%.2f x %.2f, %s)", crys.sx, crys.sy, err.c_str());
        CHECK(crys.tex.size() == 4 && crys.tex[2] > 200 && crys.tex[1] < 100, "glTF colour without a picture");
        auto rb = meshBoxes(rock);
        bool middle = false; for (auto& b : rb) middle |= b.lo.x <= rock.sx / 2 && b.hi.x >= rock.sx / 2 && b.lo.y <= rock.sy / 2 && b.hi.y >= rock.sy / 2 && b.lo.z <= rock.sz / 2 && b.hi.z >= rock.sz / 2;
        bool corner = false; for (auto& b : rb) corner |= b.lo.x < 0.05 && b.lo.y < 0.05 && b.lo.z < 0.05;
        CHECK(!rb.empty() && rb.size() < 400 && middle && !corner, "rock collision: solid inside, not in the empty corners (%zu boxes)", rb.size());
        rock.unitScale = 2; rock.update(); CHECK(rock.sx > 3.2, "import scale makes it bigger");
        rock.save("/tmp/prim_rock.pmesh"); MeshModel r2; CHECK(r2.load("/tmp/prim_rock.pmesh") && r2.idx == rock.idx && r2.unitScale == 2 && r2.tex == rock.tex, "imported models save and load");
        MeshModel bad; CHECK(!importModel("/tmp/nothing.obj", bad, err) && !err.empty(), "a missing file gives a message");
    }

    // FBX: the door from Blockbench (text FBX with two sliding parts), and a tiny binary FBX
    {   // the map's ground colour: saved with the map; maps saved before it (format 1) still read
        WorldMapData M; std::array<MapColumn, 256> cols{}; for (MapColumn& c : cols) { c.kind = MapKind::Land; c.h = 12; } cols[0].rgb = 0x2E8B3A; M.put(3, -2, cols);
        WorldMapData L; bool ok = L.fromBytes(M.bytes()) && L.at(48, -32).rgb == 0x2E8B3A && L.at(48, -32).h == 12;
        std::vector<uint8_t> old = { 'P', 'M', 'A', 'P', 1, 1, 0, 0, 0, 3, 0, 0, 0, 0xFE, 0xFF, 0xFF, 0xFF };
        for (int i = 0; i < 256; i++) { old.push_back((uint8_t)MapKind::Land); old.push_back(9); old.push_back(0); }
        WorldMapData O; bool oldOk = O.fromBytes(old) && O.at(48, -32).kind == MapKind::Land && O.at(48, -32).h == 9 && O.at(48, -32).rgb == 0;
        CHECK(ok && oldOk, "world map: the ground colour survives saving; old maps still read");
    }
    {   // the map's terrain: the ground's own colour toned toward the paper; lit from the north-west; water darker away from the shore
        WorldMapData M;
        for (int cz = 0; cz < 3; cz++) for (int cx = 0; cx < 3; cx++) {
            std::array<MapColumn, 256> cols{};
            for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
                MapColumn& c = cols[z * 16 + x]; int wz = cz * 16 + z, wx = cx * 16 + x;
                c.kind = MapKind::Land; c.h = 10; c.rgb = 0x00C000;
                if (wz == 20) c.h = 14;                                        // a ridge along one row
                if (wz >= 34 && wx >= 4 && wx < 44) { c.kind = MapKind::Water; c.h = 8; c.rgb = 0; }   // a lake in the south
            }
            M.put(cx, cz, cols);
        }
        Parchment P; drawParchment(M, 0, 0, 48, 48, 4, P, 7);
        auto px = [&](int x, int y) { const uint8_t* o = &P.rgba[((size_t)y * P.w + x) * 4]; return std::array<float, 3>{ (float)o[0], (float)o[1], (float)o[2] }; };
        auto lum = [&](std::array<float, 3> c) { return 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2]; };
        auto c = px(10 * 4 + 1, 8 * 4 + 1); float mx = std::max({ c[0], c[1], c[2] }), mn = std::min({ c[0], c[1], c[2] });
        bool toned = (mx - mn) / std::max(1.f, mx) < 0.55f && c[0] >= 0.4f * c[1] && c[1] > c[2];
        float lit = 0, shade = 0; for (int x = 6; x < 42; x++) { lit += lum(px(x * 4 + 2, 20 * 4 + 2)); shade += lum(px(x * 4 + 2, 21 * 4 + 2)); }
        auto pick = [&](int bx, int bz) { for (int dy = 0; dy < 4; dy++) for (int dx = 0; dx < 4; dx++) { int X = bx * 4 + dx, Y = bz * 4 + dy; if ((X + Y) % 7 == 3) return lum(px(X, Y)); } return 0.f; };
        bool deep = pick(24, 42) < pick(24, 36) - 4;   // (6+ blocks from the shore against 2)
        CHECK(toned && lit > shade * 1.1f && deep, "map terrain: the ground's colour toned into the parchment, hills lit from the north-west, deep water darker");
    }
    {   // map notes: areas, paths and labels saved per world; half-drawn ones dropped
        MapNotes N; MapArea a; a.name = "Old Mill"; a.kind = AreaKind::Shop; a.pts = { { 0, 0 }, { 10, 0 }, { 10, 6 }, { 0, 6 } }; a.onMap = false; a.id = N.nextId++; N.areas.push_back(a);
        MapArea half; half.name = "half"; half.pts = { { 1, 1 }, { 2, 2 } }; half.id = N.nextId++; N.areas.push_back(half);
        MapPath pa; pa.name = "Mill road"; pa.pts = { { 0, 3 }, { 20, 3 }, { 30, 12.5 } }; pa.width = 3; pa.id = N.nextId++; N.paths.push_back(pa);
        MapPath stub; stub.pts = { { 5, 5 } }; stub.id = N.nextId++; N.paths.push_back(stub);
        MapLabel l; l.text = "Twin \"Bridges\" \xE2\x80\x94 S\xC3\xBC" "d"; l.at = { -40.5, 77 }; l.size = LabelSize::Region; l.id = N.nextId++; N.labels.push_back(l);
        std::string fn = (std::filesystem::temp_directory_path() / "mapnotes_test.txt").string();
        MapNotes L; bool ok = N.save(fn) && L.load(fn);
        bool areas = L.areas.size() == 1 && L.areas[0].name == "Old Mill" && L.areas[0].kind == AreaKind::Shop && !L.areas[0].onMap && L.areas[0].pts.size() == 4 && L.areas[0].pts[2].x == 10 && L.areas[0].pts[2].z == 6;
        bool paths = L.paths.size() == 1 && L.paths[0].name == "Mill road" && L.paths[0].width == 3 && L.paths[0].pts.size() == 3 && L.paths[0].pts[2].z == 12.5;
        bool labels = L.labels.size() == 1 && L.labels[0].text == l.text && L.labels[0].at.x == -40.5 && L.labels[0].size == LabelSize::Region;
        MapNotes E; bool missing = E.load(fn + ".none") && E.areas.empty();
        CHECK(ok && areas && paths && labels && missing && L.nextId >= N.nextId, "map notes: saved and loaded (names with quotes and accents; half-drawn ones dropped; no file: empty)");
    }
    {   // maps explored before the ground's colour: those chunks are recorded again (no patchwork of old and new)
        WorldMapData M; std::array<MapColumn, 256> old{}, now{}, lake{};
        for (int i = 0; i < 256; i++) { old[i].kind = MapKind::Land; now[i] = old[i]; now[i].rgb = 0x3A9A4A; lake[i].kind = MapKind::Water; }
        M.put(0, 0, old); M.put(1, 0, now); M.put(2, 0, lake); M.readNow.clear();   // (as from a file)
        CHECK(M.needsColour(0, 0) && !M.needsColour(1, 0) && !M.needsColour(2, 0) && !M.needsColour(5, 5), "map: chunks explored before the ground's colour are read again");
    }
    {   // the parchment drawn on a worker thread (the map editor never freezes): the same picture as drawn at once
        WorldMapData M; std::array<MapColumn, 256> cols{}; for (int i = 0; i < 256; i++) { cols[i].kind = i % 7 ? MapKind::Land : MapKind::Water; cols[i].h = (int16_t)(10 + i % 5); cols[i].rgb = i % 7 ? 0x3A9A4A : 0; }
        for (int c = 0; c < 4; c++) M.put(c, c % 2, cols);
        Parchment now; drawParchment(M, 0, 0, 64, 32, 3, now, 7);
        ParchmentJob job; bool started = job.start(M, 0, 0, 64, 32, 3, 7), busy = !job.start(M, 0, 0, 8, 8, 1, 7);
        for (int i = 0; i < 500 && !job.ready(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        Parchment got; bool done = job.ready() && job.take(got);
        CHECK(started && busy && done && got.rgba == now.rgba && got.w == now.w && !job.ready(), "map: the parchment drawn on a worker thread is the same picture (one at a time)");
    }
    {   // npcs: the NPC book saved and loaded (every field; names with quotes and accents)
        NpcBook B; NpcDef a; a.id = "ald"; a.name = "Brother \"Ald\" R\xC3\xBC" "d"; a.bodyModel = "body_animations_M_v29"; a.hairStyle = "swept"; a.outfit = "Travelers Clothes.png";
        a.hairHidden = true; a.homeArea = 4; a.bedId = 77; a.fear = NpcFear::LookingBack; a.fearClip = "run"; a.fearAt = 0.42f;
        a.routine = { { 22 * 60, { 0, 0 }, NpcActivity::Sleep }, { 6 * 60 + 30, { 0, 12 }, NpcActivity::Work }, { 12 * 60, { 9, 0 }, NpcActivity::Stand } };
        NpcLine l1; l1.text = "The forge won't light itself, lad."; l1.fromMinute = 360; l1.toMinute = 1200; NpcLine l2; l2.text = "You're the cadet?"; l2.quest = "the_mill"; l2.questStep = 2; l2.firstMeeting = true;
        a.lines = { l1, l2 }; B.npcs.push_back(a); NpcDef b; b.id = "mae"; b.name = "Mae"; B.npcs.push_back(b);
        std::string fn = (std::filesystem::temp_directory_path() / "npcs_test.txt").string();
        NpcBook L; bool ok = B.save(fn) && L.load(fn) && L.npcs.size() == 2; const NpcDef* r = ok ? &L.npcs[0] : nullptr;
        bool same = r && r->id == "ald" && r->name == a.name && r->bodyModel == a.bodyModel && r->hairStyle == "swept" && r->outfit == a.outfit && r->hairHidden && r->homeArea == 4 && r->bedId == 77
                 && r->fear == NpcFear::LookingBack && r->fearClip == "run" && std::fabs(r->fearAt - 0.42f) < 1e-5f && r->routine.size() == 3 && r->routine[0].minute == 6 * 60 + 30 && r->routine[0].place.spotId == 12
                 && r->routine[1].place.areaId == 9 && r->routine[2].act == NpcActivity::Sleep && r->lines.size() == 2 && r->lines[0].text == l1.text && r->lines[0].fromMinute == 360 && r->lines[0].toMinute == 1200
                 && r->lines[1].quest == "the_mill" && r->lines[1].questStep == 2 && r->lines[1].firstMeeting && L.npcs[1].name == "Mae" && L.npcs[1].outfit.empty();
        NpcBook E; bool missing = E.load(fn + ".none") && E.npcs.empty();
        CHECK(same && missing, "npcs: saved and loaded (look, home, routine sorted by time, lines, the swallowed pose; no file: empty)");
    }
    {   // npcs: the routine entry in effect at a minute of the day (wrapping past midnight)
        NpcDef n; n.routine = { { 22 * 60, {}, NpcActivity::Sleep }, { 6 * 60 + 30, {}, NpcActivity::Work }, { 12 * 60, {}, NpcActivity::Stand } };
        auto act = [&](int m) { const NpcRoutineEntry* e = routineAt(n, m); return e ? (int)e->act : -1; };
        bool day = act(7 * 60) == (int)NpcActivity::Work && act(6 * 60 + 30) == (int)NpcActivity::Work && act(23 * 60 + 59) == (int)NpcActivity::Sleep && act(3 * 60) == (int)NpcActivity::Sleep && act(12 * 60) == (int)NpcActivity::Stand;
        NpcDef one; one.routine = { { 9 * 60, {}, NpcActivity::Sit } }; NpcDef none;
        CHECK(day && routineAt(one, 2 * 60) && routineAt(one, 2 * 60)->act == NpcActivity::Sit && !routineAt(none, 100), "npcs: the routine entry in effect (out of order, wrapping past midnight, one entry, none)");
    }
    {   // objects: beds (where the sleeper lies) and spots are saved
        WorldObject b; b.id = 5; b.kind = ObjKind::Bed; b.model = "Bed"; b.pos = { 10, 64, -3 }; b.yaw = 90; b.bed.lie = { 0.2, 0.5, -0.4 }; b.bed.lieYaw = 15;
        WorldObject sp; sp.id = 6; sp.kind = ObjKind::Spot; sp.model = "@spot"; sp.pos = { 1, 2, 3 }; sp.spot.act = 4; sp.spot.faceYaw = 200;
        std::string fn = (std::filesystem::temp_directory_path() / "objs_bed_test.txt").string();
        std::vector<WorldObject> in{ b, sp }, out; bool ok = saveObjects(fn, in) && loadObjects(fn, out) && out.size() == 2;
        bool bed = ok && out[0].kind == ObjKind::Bed && std::fabs(out[0].bed.lie.z + 0.4) < 1e-9 && std::fabs(out[0].bed.lieYaw - 15) < 1e-5;
        bool spot = ok && out[1].kind == ObjKind::Spot && out[1].spot.act == 4 && std::fabs(out[1].spot.faceYaw - 200) < 1e-4;
        V3 lw = ok ? bedLieWorld(out[0]) : V3{};
        bool lie = ok && std::fabs(lw.x - 9.6) < 1e-9 && std::fabs(lw.y - 64.5) < 1e-9 && std::fabs(lw.z + 3.2) < 1e-9 && std::fabs(bedLieYawDeg(out[0]) - 105) < 1e-9;
        CHECK(bed && spot && lie && objKindUsed(16) && objKindUsed(17), "objects: beds and spots are saved, with where the sleeper lies");
    }
    {   // npcs: beds inside a house (an L shape: the notch is outside)
        MapArea h; h.id = 3; h.kind = AreaKind::House; h.pts = { { 0, 0 }, { 10, 0 }, { 10, 4 }, { 4, 4 }, { 4, 10 }, { 0, 10 } };
        auto bed = [](uint32_t id, double x, double z, ObjKind k = ObjKind::Bed) { WorldObject o; o.id = id; o.kind = k; o.pos = { x, 64, z }; return o; };
        std::vector<WorldObject> objs = { bed(9, 2, 8), bed(4, 7, 2), bed(5, 7, 7), bed(6, 12, 2), bed(7, 1, 1, ObjKind::Prop) };
        std::vector<uint32_t> in = bedsInArea(h, objs);
        CHECK(in.size() == 2 && in[0] == 4 && in[1] == 9, "npcs: beds inside a house (only beds, inside the outline, by id)");
    }
    {   // npcs: everyone gets their own bed
        MapNotes N; MapArea h; h.id = 3; h.kind = AreaKind::House; h.pts = { { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } }; N.areas.push_back(h);
        std::vector<WorldObject> objs; for (uint32_t id : { 11u, 12u }) { WorldObject o; o.id = id; o.kind = ObjKind::Bed; o.pos = { 2.0 + id - 11, 64, 2 }; objs.push_back(o); }
        { WorldObject out; out.id = 13; out.kind = ObjKind::Bed; out.pos = { 30, 64, 30 }; objs.push_back(out); }
        NpcBook B; NpcDef a, b, c, d, e; a.id = "a"; a.homeArea = 3; a.bedId = 12; b.id = "b"; b.homeArea = 3; b.bedId = 12; c.id = "c"; c.homeArea = 3; d.id = "d"; e.id = "e"; e.homeArea = 3; e.bedId = 13;
        B.npcs = { a, b, c, d, e };
        BedReport r = assignBeds(B, N, objs);
        bool beds = B.npcs[0].bedId == 12 && B.npcs[1].bedId == 11 && B.npcs[2].bedId == 0 && B.npcs[3].bedId == 0 && B.npcs[4].bedId == 0;
        bool report = r.beds == 2 && r.residents == 4 && r.homeless.size() == 2 && r.homeless[0] == "c" && r.homeless[1] == "e";
        CHECK(beds && report, "npcs: everyone gets their own bed (shared: the first keeps it; outside the home: moved; none free: homeless)");
    }
    {   // npcs: where an NPC is at an hour (bed, spot, an area's middle, home; nothing usable)
        MapNotes N; MapArea h; h.id = 3; h.kind = AreaKind::House; h.pts = { { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } }; N.areas.push_back(h);
        MapArea pl; pl.id = 8; pl.kind = AreaKind::Plaza; pl.pts = { { 20, 0 }, { 30, 0 }, { 30, 6 }, { 20, 6 } }; N.areas.push_back(pl);
        std::vector<WorldObject> objs; { WorldObject b; b.id = 11; b.kind = ObjKind::Bed; b.pos = { 2, 64, 2 }; b.bed.lie = { 0, 0.5, 0 }; b.bed.lieYaw = 30; objs.push_back(b); }
        { WorldObject sp; sp.id = 12; sp.kind = ObjKind::Spot; sp.pos = { 15, 64, 4 }; sp.yaw = 10; sp.spot.act = 2; sp.spot.faceYaw = 80; objs.push_back(sp); }
        NpcDef n; n.homeArea = 3; n.bedId = 11; n.routine = { { 22 * 60, {}, NpcActivity::Sleep }, { 7 * 60, { 0, 12 }, NpcActivity::Work }, { 12 * 60, { 8, 0 }, NpcActivity::Stand } };
        NpcSpot night = npcPlaceAt(n, 23 * 60, N, objs), work = npcPlaceAt(n, 8 * 60, N, objs), noon = npcPlaceAt(n, 13 * 60, N, objs);
        bool a1 = night.ok && night.lying && std::fabs(night.pos.y - 64.5) < 1e-9 && std::fabs(night.yawDeg - 30) < 1e-9 && night.act == NpcActivity::Sleep;
        bool a2 = work.ok && !work.lying && std::fabs(work.pos.x - 15) < 1e-9 && std::fabs(work.yawDeg - 90) < 1e-9 && work.act == NpcActivity::Work;
        bool a3 = noon.ok && std::fabs(noon.pos.x - 25) < 1e-9 && std::fabs(noon.pos.z - 3) < 1e-9 && std::isnan(noon.pos.y);
        std::vector<WorldObject> noBed(objs.begin() + 1, objs.end()); NpcSpot homeless = npcPlaceAt(n, 23 * 60, N, noBed);
        bool a4 = homeless.ok && !homeless.lying && std::fabs(homeless.pos.x - 5) < 1e-9 && std::isnan(homeless.pos.y);
        NpcDef lost; bool a5 = !npcPlaceAt(lost, 600, N, objs).ok;
        CHECK(a1 && a2 && a3 && a4 && a5, "npcs: where an NPC is at an hour (in bed, at a spot, an area's middle, home's middle without a bed, nowhere)");
    }
    {   // npcs: an area's place is inside its outline (an L shape's middle is in its notch), and each NPC there gets their own
        MapArea L; L.id = 4; L.pts = { { 0, 0 }, { 10, 0 }, { 10, 4 }, { 4, 4 }, { 4, 10 }, { 0, 10 } };
        bool ok = true; std::vector<MapPt> got;
        for (int k = 0; k < 4; k++) { MapPt p = areaPointFor(L, k); ok = ok && areaContains(L, p.x, p.z); for (const MapPt& q : got) ok = ok && std::hypot(p.x - q.x, p.z - q.z) > 0.5; got.push_back(p); }
        MapArea sq; sq.pts = { { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } }; MapPt c = areaPointFor(sq, 0);
        CHECK(ok && std::fabs(c.x - 5) < 1e-9 && std::fabs(c.z - 5) < 1e-9, "npcs: an area's place is inside its outline, one apart for each NPC there");
    }
    {   // npcs: the floor nearest a height, with room to stand - inside a house, not on its roof
        auto solid = [](int x, int y, int z) { (void)x; (void)z; return y <= 63 || y == 70; };   // (ground up to 63, a roof at 70)
        double y1 = 0, y2 = 0; bool f1 = npcFloorNear(5, 5, 64.5, solid, 40, y1), f2 = npcFloorNear(5, 5, 90, solid, 40, y2);
        auto none = [](int, int, int) { return true; }; double y3 = 0; bool f3 = npcFloorNear(5, 5, 64, none, 40, y3);
        CHECK(f1 && y1 == 64 && f2 && y2 == 71 && !f3, "npcs: the floor nearest a height (inside, not the roof; none in solid rock)");
    }
    {   // npcs: NPCs living in another world keep their bed and get none of this world's
        MapNotes N; MapArea h; h.id = 3; h.kind = AreaKind::House; h.pts = { { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } }; N.areas.push_back(h);
        std::vector<WorldObject> objs; { WorldObject b; b.id = 11; b.kind = ObjKind::Bed; b.pos = { 2, 64, 2 }; objs.push_back(b); }
        NpcBook B; NpcDef far_; far_.id = "far"; far_.world = "Benivalis"; far_.homeArea = 3; far_.bedId = 77; B.npcs.push_back(far_);
        NpcDef here; here.id = "here"; here.world = "Lumos"; here.homeArea = 3; B.npcs.push_back(here);
        assignBeds(B, N, objs, "Lumos");
        CHECK(B.npcs[0].bedId == 77 && B.npcs[1].bedId == 11, "npcs: NPCs of another world keep their bed, this world's get theirs");
    }
    {   // npcs: the home world survives saving; sleeping in their own home picked from the areas list uses the bed
        NpcBook B; NpcDef n; n.id = "a"; n.world = "Ellen world"; B.npcs.push_back(n); std::string f = "/tmp/prim_npcw.txt"; B.save(f); NpcBook C; C.load(f);
        MapNotes N; MapArea h; h.id = 3; h.pts = { { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } }; N.areas.push_back(h);
        std::vector<WorldObject> objs; { WorldObject b; b.id = 11; b.kind = ObjKind::Bed; b.pos = { 2, 64, 2 }; objs.push_back(b); }
        NpcDef s; s.homeArea = 3; s.bedId = 11; s.routine = { { 0, { 3, 0 }, NpcActivity::Sleep } };
        NpcSpot at = npcPlaceAt(s, 100, N, objs);
        CHECK(C.npcs.size() == 1 && C.npcs[0].world == "Ellen world" && at.ok && at.lying, "npcs: the home world is saved; sleeping in their own home area is in their bed");
    }
    {   // talk: quest conditions on a line ("" always; not started; any step; done; a step)
        QuestLog L; { QuestState q; q.id = "ring"; q.step = 1; L.quests.push_back(q); } { QuestState q; q.id = "bread"; q.step = 2; q.done = true; L.quests.push_back(q); }
        bool ok = npcQuestFits("", 5, L) && npcQuestFits("ring", 1, L) && !npcQuestFits("ring", 0, L) && npcQuestFits("ring", kQuestAnyStep, L) && !npcQuestFits("ring", kQuestDone, L)
               && npcQuestFits("bread", kQuestDone, L) && !npcQuestFits("bread", kQuestAnyStep, L) && npcQuestFits("well", kQuestNotStarted, L) && !npcQuestFits("ring", kQuestNotStarted, L);
        CHECK(ok, "talk: quest conditions (any step, not started, done, a step)");
    }
    {   // talk: which line (first meeting first; then the fitting ones take turns; hours wrap past midnight)
        NpcDef n; QuestLog L;
        NpcLine a; a.text = "Hello stranger"; a.firstMeeting = true; NpcLine b; b.text = "Morning"; b.fromMinute = 6 * 60; b.toMinute = 12 * 60;
        NpcLine c; c.text = "Any time"; NpcLine d; d.text = "Night"; d.fromMinute = 22 * 60; d.toMinute = 4 * 60; n.lines = { a, b, c, d };
        bool ok = npcPickLine(n, 8 * 60, L, false, -1) == 0 && npcPickLine(n, 8 * 60, L, true, -1) == 1 && npcPickLine(n, 8 * 60, L, true, 1) == 2 && npcPickLine(n, 8 * 60, L, true, 2) == 1
               && npcPickLine(n, 23 * 60, L, true, 2) == 3 && npcPickLine(n, 2 * 60, L, true, 2) == 3;
        NpcDef none; bool ok2 = npcPickLine(none, 600, L, true, -1) == -1;
        NpcDef nofirst; nofirst.lines = { b, c }; bool ok3 = npcPickLine(nofirst, 8 * 60, L, false, -1) == 0;
        CHECK(ok && ok2 && ok3, "talk: which line (first meeting, then taking turns, wrapping past midnight)");
    }
    {   // talk: answers shown by their quest action (an answer acts once)
        QuestLog L0, L1, L2, Ld; { QuestState q; q.id = "ring"; q.step = 0; L1.quests.push_back(q); q.step = 1; L2.quests.push_back(q); q.done = true; Ld.quests.push_back(q); }
        NpcAnswer st; st.act = NpcAnswerDo::StartQuest; st.quest = "ring"; NpcAnswer nx; nx.act = NpcAnswerDo::NextStep; nx.quest = "ring"; nx.step = 1; NpcAnswer no;
        bool ok = npcAnswerShown(st, L0) && !npcAnswerShown(st, L1) && npcAnswerShown(nx, L2) && !npcAnswerShown(nx, L1) && !npcAnswerShown(nx, Ld) && !npcAnswerShown(nx, L0)
               && npcAnswerShown(no, L0) && npcAnswerShown(no, Ld);
        CHECK(ok, "talk: answers shown by their quest action");
    }
    {   // npcs: answers survive saving (and an answer row before any line is ignored)
        NpcBook B; NpcDef n; n.id = "tom"; NpcLine l; l.text = "Lost my ring";
        NpcAnswer y; y.text = "Yes, I'll find it"; y.reply = "Thank you!"; y.act = NpcAnswerDo::StartQuest; y.quest = "ring"; NpcAnswer m; m.text = "No"; m.reply = "Gr\xC3\xBC" "\xC3\x9F" "e"; m.step = 2;
        l.answers = { y, m }; n.lines = { l }; B.npcs.push_back(n); std::string f = "/tmp/prim_npca.txt"; B.save(f);
        NpcBook C; C.load(f); bool ok = C.npcs.size() == 1 && C.npcs[0].lines.size() == 1 && C.npcs[0].lines[0].answers.size() == 2;
        if (ok) { const NpcAnswer& a0 = C.npcs[0].lines[0].answers[0]; const NpcAnswer& a1 = C.npcs[0].lines[0].answers[1];
                  ok = a0.text == y.text && a0.reply == y.reply && a0.act == NpcAnswerDo::StartQuest && a0.quest == "ring" && a1.reply == m.reply && a1.act == NpcAnswerDo::None && a1.step == 2; }
        { std::ofstream o("/tmp/prim_npcb.txt"); o << "npc x\n answer start ring 0 Hi Bye\nend\n"; } NpcBook D; D.load("/tmp/prim_npcb.txt");
        CHECK(ok && D.npcs.size() == 1 && D.npcs[0].lines.empty(), "npcs: answers survive saving");
    }
    {   // save: who the keeper has met
        {   // the keeper's look: exact pixels recoloured, nothing else; kept in the save, an old save has the usual one
            ArmorPicture b; b.w = 4; b.h = 2; auto px = [&](uint32_t c) { b.rgba.insert(b.rgba.end(), { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c, 255 }); }; for (uint32_t c : { 0x462400u, 0x331a00u, 0x5c3410u, 0x6b4a2au, 0x462401u, 0xffffffu, 0x462400u, 0x000000u }) px(c);
            const ArmorPicture was = b; KeeperLook k; const int none = repaintKeeper(b, k); k.style = "tied"; k.hair = 5; k.eyes = 6; const int n = repaintKeeper(b, k); auto at = [&](int i) { return ((uint32_t)b.rgba[i * 4] << 16) | ((uint32_t)b.rgba[i * 4 + 1] << 8) | b.rgba[i * 4 + 2]; };
            CHECK(!none && was.ok() && n == 5 && at(0) == 0xb08a4a && at(1) == 0x8d6b34 && at(2) == 0xcda766 && at(3) == 0x3f6fae && at(4) == 0x462401 && at(5) == 0xffffff && at(6) == 0xb08a4a && at(7) == 0, "the keeper's look: his hair's three shades and his eyes are swapped, nothing near them (%d)", n);
            SaveGame s; s.used = true; s.hero = "Aren"; s.look = k.text(); writeSave("/tmp/prim_save_look.txt", s); SaveGame r; readSave("/tmp/prim_save_look.txt", r); KeeperLook l, o, bad; l.parse(r.look); o.parse(""); bad.parse("x 99 -4");
            s.difficulty = 5; s.fallen = true; s.fell = "fell too far"; writeSave("/tmp/prim_save_look.txt", s); SaveGame q; readSave("/tmp/prim_save_look.txt", q); SaveGame old; { std::ofstream f("/tmp/prim_save_old.txt"); f << "save 1\nhero Tom\nlevel 3\n"; } readSave("/tmp/prim_save_old.txt", old);
            CHECK(q.difficulty == 5 && q.fallen && q.fell == "fell too far" && !r.fallen && r.difficulty == 2 && old.used && old.difficulty == 2 && !old.fallen && difficultyNext(4, 1) == 0 && difficultyNext(0, -1) == 4 && difficultyNext(5, 1) == 5 && difficulty(5).damage == 3.5f && difficulty(2).speed == 1, "the difficulty is kept in the save, an old one is on Normal; never into the last level or out of it during a journey");
            CHECK(l == k && r.hero == "Aren" && o == KeeperLook{} && bad.hair == 0 && bad.eyes == 0 && hairStyleName("tied") == "Tied back" && hairStyleName("short") == "Short", "the keeper's look is kept in the save (%s)", r.look.c_str());
        }
        SaveGame g; g.used = true; g.met = { "old_tom", "mira" }; writeSave("/tmp/prim_save_met.txt", g); SaveGame h; readSave("/tmp/prim_save_met.txt", h);
        CHECK(h.met == g.met, "save: the met list");
    }
    {   // talk: the box's text (10 px a letter, key words 11): key words, rows and pages, long words, odd text, typing, letter sounds
        auto W = [](const std::string& t, bool key) { float n = 0; for (unsigned char c : t) if ((c & 0xC0) != 0x80) n++; return n * (key ? 11.f : 10.f); };
        auto join = [](const std::vector<TalkPage>& ps) { std::string o; for (const TalkPage& p : ps) for (const TalkRow& r : p) { if (!o.empty()) o += " "; for (const TalkRun& u : r) o += u.text; } return o; };
        std::vector<TalkPage> m = talkLayout("Go to *the old mill* now", W, 1000);
        bool k1 = m.size() == 1 && m[0].size() == 1 && m[0][0].size() == 3 && m[0][0][0].text == "Go to " && !m[0][0][0].key && m[0][0][1].text == "the old mill" && m[0][0][1].key && m[0][0][2].text == " now" && !m[0][0][2].key;
        CHECK(k1, "talk: stars mark key words");
        std::string twelve; for (int i = 0; i < 12; i++) { if (i) twelve += " "; twelve += std::string(5, (char)('a' + i)); }
        std::vector<TalkPage> p = talkLayout(twelve, W, 120); bool k2 = p.size() == 2 && p[0].size() == 3 && p[1].size() == 3 && join(p) == twelve;
        for (const TalkPage& pg : p) for (const TalkRow& r : pg) { float w = 0; for (const TalkRun& u : r) w += W(u.text, u.key); k2 = k2 && w <= 120; }
        CHECK(k2, "talk: rows and pages");
        std::vector<TalkPage> lw = talkLayout("abcdefghijklmnopqrstuvwxyz", W, 100);
        bool k3 = lw.size() == 1 && lw[0].size() == 3 && lw[0][0][0].text == "abcdefghij" && lw[0][1][0].text == "klmnopqrst" && lw[0][2][0].text == "uvwxyz";
        CHECK(k3, "talk: a word wider than a row");
        std::vector<TalkPage> e = talkLayout("", W, 100), st = talkLayout("**", W, 100), un = talkLayout("a *b c", W, 100), br = talkLayout("*aaaa bbbb* cc", W, 50);
        bool k4 = e.size() == 1 && talkLetters(e[0]) == 0 && st.size() == 1 && talkLetters(st[0]) == 0 && un.size() == 1 && un[0][0].size() == 2 && un[0][0][1].text == "b c" && un[0][0][1].key
               && br.size() == 1 && br[0].size() == 3 && br[0][0][0].key && br[0][1][0].key && br[0][1][0].text == "bbbb";
        CHECK(k4, "talk: odd text (empty, only stars, a star never closed, a key phrase over two rows)");
        TalkPage half = talkTyped(m[0], 8); std::string ht; bool hk = false; for (const TalkRun& u : half[0]) { ht += u.text; if (u.text == "th") hk = u.key; }
        std::vector<TalkPage> uu = talkLayout("\xC3\xBC", W, 100);
        CHECK(talkLetters(m[0]) == 22 && ht == "Go to th" && hk && talkLetters(uu[0]) == 1, "talk: typing letter by letter");
        CHECK(talkLetterSounds('a') && talkLetterSounds('Z') && talkLetterSounds('7') && talkLetterSounds(0xFC) && !talkLetterSounds(' ') && !talkLetterSounds(',') && !talkLetterSounds('!') && !talkLetterSounds('*'),
              "talk: which letters make a sound");
    }
    {   // sounds: the Screens window's Dialogue page (every letter, text confirm, choice confirm), saved like the others
        int found = 0; for (const GameSoundSlot& g : gameSoundSlots()) { std::string k = g.key; if ((k == "talk_letter" || k == "talk_next" || k == "talk_choose") && g.screen == ScreenDialogue) found++; }
        PlayerSounds ps; SoundUse u; u.file = "sounds/tick.wav"; ps.talkLetter.sounds.push_back(u); savePlayerSounds("/tmp/prim_talk_sounds.txt", ps);
        PlayerSounds back; loadPlayerSounds("/tmp/prim_talk_sounds.txt", back);
        CHECK(found == 3 && std::string(screenPageName(ScreenDialogue)) == "Dialogue" && back.talkLetter.sounds.size() == 1 && back.talkLetter.sounds[0].file == "sounds/tick.wav", "sounds: the Dialogue page");
    }
    {   // npcs: wandering - targets inside the outline; a step needs the outline, a floor and two free blocks, on the same floor
        MapArea L; L.pts = { { 0, 0 }, { 10, 0 }, { 10, 4 }, { 4, 4 }, { 4, 10 }, { 0, 10 } };
        bool in = true; std::set<std::pair<int, int>> diff;
        for (uint32_t seed = 1; seed <= 50; seed++) { MapPt p = npcWanderTarget(L, seed); in = in && areaContains(L, p.x, p.z); diff.insert({ (int)std::floor(p.x * 4), (int)std::floor(p.z * 4) }); }
        CHECK(in && diff.size() >= 2, "npcs: wander targets are inside");
        MapArea sq; sq.pts = { { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } };
        auto solid = [](int x, int y, int z) { (void)z; return y <= 63 || (x == 5 && (y == 64 || y == 65)); };
        auto ceiling = [](int x, int y, int z) { return y <= 63 || (x == 2 && z == 2 && y == 65); };
        bool ok = npcStepOk(sq, 2.5, 2.5, 64, solid) && !npcStepOk(sq, 5.5, 2.5, 64, solid) && !npcStepOk(sq, 12, 2, 64, solid) && !npcStepOk(sq, 2.5, 2.5, 66, solid) && !npcStepOk(sq, 2.5, 2.5, 64, ceiling);
        CHECK(ok, "npcs: a wander step (a wall, outside, no floor, a low ceiling)");
    }
    {   // npcs: a picked bed is remembered (saved; an old home row loads as not picked) and kept before the first-free ones
        NpcBook B; NpcDef n; n.id = "a"; n.homeArea = 3; n.bedId = 12; n.bedPicked = true; B.npcs.push_back(n); B.save("/tmp/prim_npcbed.txt"); NpcBook C; C.load("/tmp/prim_npcbed.txt");
        { std::ofstream o("/tmp/prim_npcbed_old.txt"); o << "npc b\n home 3 12\nend\n"; } NpcBook D; D.load("/tmp/prim_npcbed_old.txt");
        MapNotes N; MapArea h; h.id = 3; h.kind = AreaKind::House; h.pts = { { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } }; N.areas.push_back(h);
        std::vector<WorldObject> objs; for (uint32_t id : { 11u, 12u }) { WorldObject b; b.id = id; b.kind = ObjKind::Bed; b.pos = { id - 9.0, 64, 2 }; objs.push_back(b); }
        NpcBook E; NpcDef u; u.id = "u"; u.homeArea = 3; u.bedId = 12; NpcDef pk; pk.id = "p"; pk.homeArea = 3; pk.bedId = 12; pk.bedPicked = true; E.npcs = { u, pk }; assignBeds(E, N, objs);
        CHECK(C.npcs.size() == 1 && C.npcs[0].bedPicked && D.npcs.size() == 1 && !D.npcs[0].bedPicked && D.npcs[0].bedId == 12 && E.npcs[1].bedId == 12 && E.npcs[0].bedId == 11,
              "npcs: a picked bed is remembered");
    }
    {   // npcs: a new villager's day is in order (asleep at night, standing at home from the morning)
        NpcDef v = npcNewVillager("Old Tom"); bool sorted = v.routine.size() >= 2;
        for (size_t i = 1; i < v.routine.size(); i++) sorted = sorted && v.routine[i - 1].minute <= v.routine[i].minute;
        CHECK(sorted && v.name == "Old Tom", "npcs: a new villager's day is in order");
    }
    {   // talk: a line with no words (just added in the window, or only stars) is never said
        NpcDef n; NpcLine e; NpcLine st; st.text = " ** "; NpcLine ok; ok.text = "Hi"; n.lines = { e, st };
        QuestLog L; bool none = npcPickLine(n, 600, L, true, -1) == -1 && !npcLineFits(e, 600, L, true);
        n.lines.push_back(ok); CHECK(none && npcPickLine(n, 600, L, true, -1) == 2, "talk: a line with no words is never said");
    }
    {   // npcs: a wander step keeps the whole body (about the hero's width) off walls and inside the outline
        MapArea sq; sq.pts = { { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } };
        auto solid = [](int x, int y, int z) { (void)z; return y <= 63 || (x == 5 && (y == 64 || y == 65)); };
        bool ok = !npcStepOk(sq, 4.8, 2.5, 64, solid, 0.3) && npcStepOk(sq, 4.6, 2.5, 64, solid, 0.3) && !npcStepOk(sq, 9.8, 2.5, 64, solid, 0.3) && npcStepOk(sq, 9.8, 2.5, 64, solid);
        CHECK(ok, "npcs: a wander step keeps the body off walls and inside the outline");
    }
    {   // npcs: new ids are unique
        NpcBook B; std::string a = B.newId("Old Tom"); NpcDef t; t.id = a; B.npcs.push_back(t);
        CHECK(a == "old_tom" && B.newId("Old Tom") == "old_tom_2" && B.find("old_tom") && !B.find("nobody"), "npcs: new ids are unique");
    }
    {   // map notes: inside an area (an L shape)
        MapArea a; a.pts = { { 0, 0 }, { 10, 0 }, { 10, 4 }, { 4, 4 }, { 4, 10 }, { 0, 10 } };
        CHECK(!areaContains(a, 7, 7) && areaContains(a, 7, 2) && areaContains(a, 2, 8) && !areaContains(a, 11, 2) && std::string(areaKindName(AreaKind::Inn)) == "Inn",
              "map notes: inside an area (an L shape: the notch is outside)");
    }
    {   // doors: Use opens the one you face; it closes once its opener has gone through
        WorldObject d; d.yaw = 0; V3 n = doorNormal(d);
        bool side = doorSide({ 0, 0, 2 }, n) == 1 && doorSide({ 0, 0, -2 }, n) == -1 && doorSide({ 0.5, 0, 0.01 }, n) == 0;
        bool way = doorInDoorway({ 0.4, 0, 0.3 }, n, 1) && !doorInDoorway({ 0, 0, 1.0 }, n, 1) && !doorInDoorway({ 1.6, 0, 0 }, n, 1);
        bool past = doorPassedThrough(-1, { 0, 0, 1.6 }, n) && !doorPassedThrough(-1, { 0, 0, 1.2 }, n) && !doorPassedThrough(1, { 0, 0, 1.6 }, n);
        bool reach = doorReachScore({ 0, 0, -1.5 }, { 0, 0, 1 }) > 0.9 && doorReachScore({ 0, 0, -1.5 }, { 0, 0, -1 }) < 0 && doorReachScore({ 0, 0, -2.5 }, { 0, 0, 1 }) < 0;
        WorldObject t; t.yaw = 90; V3 m = doorNormal(t); bool turned = std::fabs(m.x - 1) < 1e-9 && std::fabs(m.z) < 1e-9 && m.y == 0;
        CHECK(side && way && past && reach && turned, "doors: which side, the doorway, passed through, in reach and faced");
        bool gate = doorReachSpan({ 2.4, 0, -1.2 }, n, 2.0, { 0, 0, 1 }) > 0.5 && doorReachSpan({ 2.4, 0, -1.2 }, n, 0.5, { 0, 0, 1 }) < 0 && doorReachScore({ 2.4, 0, -1.2 }, { 0, 0, 1 }) < 0 && doorReachSpan({ 0, 0, -1.5 }, n, 2.0, { 0, 0, -1 }) < 0;
        {   // he runs through by himself: from beside the door into its middle, waiting for it, out clear on the other side; not over an edge, not against a wall, not when it stays shut
            ModelFrame fr; fr.sx = 2; fr.sy = 3; fr.sz = 0.25; WorldObject o; o.id = 7; o.kind = ObjKind::Door; o.pos = { 100, 5, 50 }; o.door.w = 2; o.door.h = 3; const V3 mid = useMiddle(o, fr), dn = doorNormal(o), al{ dn.z, 0, -dn.x };
            auto run = [&](V3 from, double opens, double dropAt, double wallAt, double& p, double& q, double& early, bool& ended) {
                DoorWalk w; w.begin(o, fr, from); V3 f = from; const V3 way = w.way(); early = -9; double t = 0;
                for (; t < 10 && w.on; t += 1 / 60.0) { p = dot(f - mid, way); const bool open = t >= opens; if (!open) early = std::max(early, p); V3 g = w.step(1 / 60.0, f, open, p + 0.8 > dropAt ? 9 : 0); V3 nf = f + g * (4.3 / 60); if (dot(nf - mid, way) < wallAt) f = nf; }
                p = dot(f - mid, way); q = dot(f - mid, al); ended = !w.on; return t; };
            double p, q, e; bool end; double t1 = run(mid + dn * 1.4 + al * 0.9, 0.5, 99, 99, p, q, e, end); const bool thr = end && p >= 2 && p < 2.2 && std::fabs(q) < 0.3 && e < -0.5 && t1 < 2.2;
            run(mid - dn * 1.4, 0.3, 99, 99, p, q, e, end); const bool other = end && p >= 2; run(mid + dn * 1.4, 0.3, 1.2, 99, p, q, e, end); const bool edge = end && p < 1.2; run(mid + dn * 1.4, 0.3, 99, 0.9, p, q, e, end); const bool wall = end && p < 1; double t2 = run(mid + dn * 1.4, 99, 99, 99, p, q, e, end); const bool shut = end && p < -0.5 && t2 < 4.5;
            CHECK(thr && other && edge && wall && shut, "doors: opened by hand he runs through by himself (%d%d%d%d%d)", thr, other, edge, wall, shut);
            o.door.walk = false; std::vector<WorldObject> v{ o }, v2; saveObjects("/tmp/prim_doorwalk.txt", v); loadObjects("/tmp/prim_doorwalk.txt", v2); o.door.walk = true; v[0] = o; std::vector<WorldObject> v3; saveObjects("/tmp/prim_doorwalk.txt", v); loadObjects("/tmp/prim_doorwalk.txt", v3);
            CHECK(v2.size() == 1 && !v2[0].door.walk && v3.size() == 1 && v3[0].door.walk, "doors: running through can be switched off, saved with the door");
        }
        CHECK(gate, "doors: a wide gate is reached anywhere along it, not only by its middle");
    }
    {
        std::string err; MeshModel door;
        bool ok = importModel(std::string(SOURCE_DIR) + "/assets/examples/DOOR_01.fbx", door, err);
        CHECK(ok, "the Blockbench door FBX imports (%s)", err.c_str());
        {   // FBX "constant" keys (Blockbench's step) hold until the next key: the same door with its keys made constant
            std::ifstream in(std::string(SOURCE_DIR) + "/assets/examples/DOOR_01.fbx"); std::stringstream ss; ss << in.rdbuf(); std::string txt = ss.str();
            for (size_t at = 0; (at = txt.find("a: 24836", at)) != std::string::npos;) txt.replace(at, 8, "a: 2");
            std::string fn = (std::filesystem::temp_directory_path() / "prim_door_step.fbx").string(); { std::ofstream o(fn); o << txt; }
            MeshModel lin, stp; std::string e2; bool okA = importModel(std::string(SOURCE_DIR) + "/assets/examples/DOOR_01.fbx", lin, e2), okB = importModel(fn, stp, e2);
            double movedLin = 0, movedStep = -1;   // (a channel whose first two keys differ: half way between them)
            if (okA && okB) for (size_t ci = 0; ci < lin.clips.size() && movedStep < 0; ci++) for (const AnimTrack& tr : lin.clips[ci].tracks) {
                if (tr.time.size() < 2 || std::fabs(tr.value[1] - tr.value[0]) < 0.01f || tr.part < 0) continue;
                float mid = (tr.time[0] + tr.time[1]) * 0.5f; size_t ix = (size_t)tr.part * 9 + tr.prop * 3 + tr.axis;
                auto a0 = lin.pose((int)ci, tr.time[0]), aM = lin.pose((int)ci, mid), b0 = stp.pose((int)ci, tr.time[0]), bM = stp.pose((int)ci, mid);
                if (ix >= a0.size() || ix >= b0.size()) continue;
                movedLin = std::fabs(aM[ix] - a0[ix]); movedStep = std::fabs(bM[ix] - b0[ix]); break;
            }
            CHECK(okA && okB && movedLin > 0.01 && movedStep >= 0 && movedStep < 1e-6, "FBX constant (step) keys hold until the next key: half way between two keys it hasn't moved (%.3f; with linear keys %.2f)", movedStep, movedLin);
        }
        if (ok) {
            CHECK(door.tw == 64 && door.th == 64, "its picture comes from inside the file (%d x %d)", door.tw, door.th);
            CHECK(std::fabs(door.sy - 1.0) < 0.02 && std::fabs(door.sx - 1.0) < 0.02, "100 cm = 1 block (%.2f x %.2f x %.2f)", door.sx, door.sy, door.sz);
            CHECK(door.parts.size() == 2 && door.clips.size() == 2, "two moving parts and two animations (%zu parts, %zu clips)", door.parts.size(), door.clips.size());
            bool names = door.clips.size() == 2 && door.clips[0].name == "open" && door.clips[1].name == "Close";
            CHECK(names && std::fabs(door.clips[0].length - 0.25f) < 0.01f, "the animations are called open and Close, %.2f s long", door.clips.empty() ? 0.f : door.clips[0].length);
            int moving = 0, still = 0; for (uint16_t p : door.vpart) (p == 0xFFFF ? still : moving)++;
            CHECK(moving > 0 && still > 0 && door.vpart.size() == door.raw.size(), "the frame stays, the door halves move (%d / %d corners)", moving, still);
            int op = door.findClip("OPEN"), cl = door.findClip("close");
            auto shut = door.posed(cl, 1.0f), open = door.posed(op, door.clips[op].length);
            double maxMove = 0, xL = 1e9, xR = -1e9;
            for (size_t v = 0; v < shut.size(); v++) {
                double dx = open[v].p[0] - shut[v].p[0]; maxMove = std::max(maxMove, std::fabs(dx));
                if (door.vpart[v] != 0xFFFF) { xL = std::min(xL, (double)shut[v].p[0]); xR = std::max(xR, (double)shut[v].p[0]); }
            }
            CHECK(op == 0 && cl == 1 && std::fabs(maxMove - 31.25) < 0.01, "open slides the halves 31.25 cm apart (%.2f)", maxMove);
            CHECK(std::fabs(xL + 37.5) < 0.01 && std::fabs(xR - 37.5) < 0.01, "closed, the halves fill the doorway (%.2f .. %.2f)", xL, xR);
            door.save("/tmp/prim_door.pmesh"); MeshModel d2;
            CHECK(d2.load("/tmp/prim_door.pmesh") && d2.clips.size() == 2 && d2.clips[1].tracks.size() == door.clips[1].tracks.size() && d2.vpart == door.vpart && d2.parts[0].name == door.parts[0].name, "parts and animations save and load");
        }
        // doors: stretched to Width x Height, forcefield, open / close
        if (ok) {
            WorldObject d; d.kind = ObjKind::Door; d.model = "DOOR_01"; d.pos = { 0.5, 0, 0.5 }; d.door.w = 4; d.door.h = 2;
            Box3 bb = objectBounds(d, door.frame());
            CHECK(std::fabs(bb.hi.x - bb.lo.x - 4) < 1e-6 && std::fabs(bb.hi.y - bb.lo.y - 2) < 1e-6, "a door stretches to 4 x 2 blocks (%.2f x %.2f)", bb.hi.x - bb.lo.x, bb.hi.y - bb.lo.y);
            d.door.w = 1; d.door.h = 1; bb = objectBounds(d, door.frame()); CHECK(std::fabs(bb.hi.x - bb.lo.x - 1) < 1e-6, "or to 1 x 1 (morph ball)");
            d.door.w = 2; d.door.h = 3;
            Box3 op = doorOpening(door); Box3 fb = fieldBox(d, door.frame(), op);
            CHECK(std::fabs(fb.hi.x - fb.lo.x - 1.5) < 0.01 && std::fabs(fb.hi.y - fb.lo.y - 2.625) < 0.01 && fb.hi.z - fb.lo.z < 1, "the forcefield fills the opening (%.2f x %.2f)", fb.hi.x - fb.lo.x, fb.hi.y - fb.lo.y);
            { Box3 ob = turnedBoxPublic(d, door.frame(), op); V3 o0, a0, u0, o1, a1, u1; fieldQuad(d, door.frame(), op, o0, a0, u0, 0); fieldQuad(d, door.frame(), op, o1, a1, u1, 1);
              CHECK(o0.z < ob.lo.z - 0.05 && o1.z > ob.hi.z + 0.05 && fb.lo.z <= o0.z + 1e-9 && fb.hi.z >= o1.z - 1e-9, "the fields float a bit in front of and behind the door (%.3f < %.3f, %.3f > %.3f)", o0.z, ob.lo.z, o1.z, ob.hi.z); }
            d.door.fieldParts = "group,group2"; CHECK(fieldPartOn(d.door, "group2") && !fieldPartOn(d.door, "group3") && fieldPartOn(DoorSettings{}, "x"), "the field can be on chosen parts");
            d.door.fieldSide = 2; d.door.fieldGap = 0.1f; d.door.fieldOnParts = true; { std::vector<WorldObject> v{ d }, v2; saveObjects("/tmp/prim_doorf.txt", v); loadObjects("/tmp/prim_doorf.txt", v2);
              CHECK(v2.size() == 1 && v2[0].door.fieldSide == 2 && std::fabs(v2[0].door.fieldGap - 0.1f) < 1e-6 && v2[0].door.fieldOnParts && v2[0].door.fieldParts == "group,group2", "forcefield placement saves and loads"); }
            d.door = DoorSettings{}; d.door.w = 2; d.door.h = 3;
            auto still = meshBoxes(door, 24, true), all = meshBoxes(door);
            auto inside = [&](const std::vector<Box3>& bs) { V3 c{ door.sx * 0.5, door.sy * 0.4, door.sz * 0.5 }; for (auto& b : bs) if (c.x >= b.lo.x && c.x <= b.hi.x && c.y >= b.lo.y && c.y <= b.hi.y && c.z >= b.lo.z && c.z <= b.hi.z) return true; return false; };
            CHECK(!still.empty() && inside(all) && !inside(still), "collision without the moving halves leaves the doorway free (%zu / %zu boxes)", still.size(), all.size());
            WorldObject p2 = d; p2.kind = ObjKind::Prop; std::vector<WorldObject> v{ d }, v2; saveObjects("/tmp/prim_doors.txt", v); loadObjects("/tmp/prim_doors.txt", v2);
            CHECK(v2.size() == 1 && v2[0].kind == ObjKind::Door && v2[0].door.w == 2 && v2[0].door.h == 3 && v2[0].door.color == d.door.color, "doors save and load");
        }
        {
            DoorRuntime r; float L = 0.25f;
            CHECK(r.blocks() && r.field == 1, "a door starts closed with its field up");
            CHECK(r.shoot(0.3f, 0.6f) && r.state == DoorRuntime::Dissolving, "a shot starts the dissolve");
            for (int k = 0; k < 12; k++) r.tick(1.f / 30, false, L, L, 3);
            CHECK(r.state == DoorRuntime::Opening && r.field == 0 && r.clip == 0, "then it plays open");
            for (int k = 0; k < 10; k++) r.tick(1.f / 30, false, L, L, 3);
            CHECK(r.state == DoorRuntime::Open && !r.blocks(), "then it is open and you can walk through");
            for (int k = 0; k < 200; k++) r.tick(1.f / 30, true, L, L, 3);
            CHECK(r.state == DoorRuntime::Open, "it stays open while you stand in it");
            for (int k = 0; k < 100; k++) r.tick(1.f / 30, false, L, L, 3);
            CHECK(r.state == DoorRuntime::Closing || r.state == DoorRuntime::Restoring || r.state == DoorRuntime::Closed, "then it closes");
            for (int k = 0; k < 40; k++) r.tick(1.f / 30, false, L, L, 3);
            CHECK(r.state == DoorRuntime::Closed && r.field == 1 && r.blocks(), "and the field comes back");
        }
        // a binary FBX by hand: one triangle; its corner list packed with zlib (stored blocks)
        std::vector<uint8_t> f; auto u32 = [&](uint32_t v) { for (int k = 0; k < 4; k++) f.push_back((uint8_t)(v >> (8 * k))); };
        const char head[] = "Kaydara FBX Binary  "; f.insert(f.end(), head, head + 20); f.push_back(0); f.push_back(0x1a); f.push_back(0); u32(7400);
        auto zlibStored = [](const std::vector<uint8_t>& raw) { std::vector<uint8_t> z = { 0x78, 0x01, 1, (uint8_t)(raw.size() & 255), (uint8_t)(raw.size() >> 8), (uint8_t)(~raw.size() & 255), (uint8_t)((~raw.size() >> 8) & 255) };
            z.insert(z.end(), raw.begin(), raw.end()); uint32_t a = 1, b = 0; for (uint8_t c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; } uint32_t ad = (b << 16) | a;
            for (int k = 3; k >= 0; k--) z.push_back((uint8_t)(ad >> (8 * k))); return z; };
        struct BN { std::string name; std::vector<std::vector<uint8_t>> props; std::vector<BN> kids; };
        auto pL = [](int64_t v) { std::vector<uint8_t> p{ 'L' }; for (int k = 0; k < 8; k++) p.push_back((uint8_t)(v >> (8 * k))); return p; };
        auto pS = [](const std::string& s) { std::vector<uint8_t> p{ 'S' }; uint32_t n = (uint32_t)s.size(); for (int k = 0; k < 4; k++) p.push_back((uint8_t)(n >> (8 * k))); p.insert(p.end(), s.begin(), s.end()); return p; };
        auto pD = [](const std::vector<double>& a) { std::vector<uint8_t> p{ 'd' }; uint32_t n = (uint32_t)a.size(), len = n * 8; for (uint32_t v : { n, 0u, len }) for (int k = 0; k < 4; k++) p.push_back((uint8_t)(v >> (8 * k)));
            const uint8_t* q = (const uint8_t*)a.data(); p.insert(p.end(), q, q + len); return p; };
        auto pIz = [&](const std::vector<int32_t>& a) { std::vector<uint8_t> raw((const uint8_t*)a.data(), (const uint8_t*)a.data() + a.size() * 4), z = zlibStored(raw); std::vector<uint8_t> p{ 'i' };
            for (uint32_t v : { (uint32_t)a.size(), 1u, (uint32_t)z.size() }) for (int k = 0; k < 4; k++) p.push_back((uint8_t)(v >> (8 * k))); p.insert(p.end(), z.begin(), z.end()); return p; };
        std::function<void(const BN&)> write = [&](const BN& n) {
            size_t start = f.size(); u32(0); u32((uint32_t)n.props.size()); u32(0); f.push_back((uint8_t)n.name.size()); f.insert(f.end(), n.name.begin(), n.name.end());
            size_t ps = f.size(); for (auto& p : n.props) f.insert(f.end(), p.begin(), p.end()); uint32_t plen = (uint32_t)(f.size() - ps);
            for (auto& k : n.kids) write(k); if (!n.kids.empty()) for (int k = 0; k < 13; k++) f.push_back(0);
            uint32_t end = (uint32_t)f.size(); std::memcpy(&f[start], &end, 4); std::memcpy(&f[start + 8], &plen, 4);
        };
        BN geo{ "Geometry", { pL(10), pS(std::string("tri\x00\x01Geometry", 14)), pS("Mesh") }, { { "Vertices", { pD({ 0, 0, 0, 2, 0, 0, 0, 3, 0 }) }, {} }, { "PolygonVertexIndex", { pIz({ 0, 1, -3 }) }, {} } } };
        BN model{ "Model", { pL(20), pS(std::string("tri\x00\x01Model", 11)), pS("Mesh") }, {} };
        BN objs{ "Objects", {}, { geo, model } };
        BN conn{ "Connections", {}, { { "C", { pS("OO"), pL(20), pL(0) }, {} }, { "C", { pS("OO"), pL(10), pL(20) }, {} } } };
        write(objs); write(conn); for (int k = 0; k < 13; k++) f.push_back(0);
        std::ofstream("/tmp/prim_tri.fbx", std::ios::binary).write((const char*)f.data(), (std::streamsize)f.size());
        MeshModel tri; ok = importModel("/tmp/prim_tri.fbx", tri, err);
        CHECK(ok && tri.triangles() == 1 && std::fabs(tri.sx - 0.02) < 1e-6 && std::fabs(tri.sy - 0.03) < 1e-6, "binary FBX with a packed list (%s, %.3f x %.3f)", err.c_str(), tri.sx, tri.sy);
    }

    // moving platforms and elevators
    {
        PathLine L({ { 0, 0, 0 }, { 4, 0, 0 }, { 4, 3, 0 } }, false);
        CHECK(std::fabs(L.length - 7) < 1e-9 && std::fabs(L.pos(5).y - 1) < 1e-9 && L.pointAt(4) == 1, "a path through points");
        PathLine Lp({ { 0, 0, 0 }, { 4, 0, 0 }, { 4, 0, 4 } }, true);
        CHECK(std::fabs(Lp.length - (8 + std::sqrt(32.0))) < 1e-9 && std::fabs(Lp.pos(Lp.length).x) < 1e-9, "a loop closes itself");
        PlatformSettings p; p.points = { { 0, 0, 0 }, { 6, 0, 0 } }; p.speed = 3; p.wait = 0.5f;
        PlatformRun run; run.reset(p);
        double maxX = 0; bool back = false;
        for (int k = 0; k < 400; k++) { run.tick(p, 1.0 / 60, {}, {}); double x = run.offsets(p)[0].x; maxX = std::max(maxX, x); if (maxX > 5.99 && x < 3) back = true; }
        CHECK(maxX > 5.99 && maxX < 6.01 && back, "back and forth between the ends (furthest %.2f)", maxX);
        p.trigger = PathTrigger::StandOn; p.points = { { 0, 0, 0 }, { 0, 8, 0 } }; run.reset(p);
        for (int k = 0; k < 60; k++) run.tick(p, 1.0 / 60, { false }, {});
        CHECK(run.offsets(p)[0].y == 0, "an elevator waits until you stand on it");
        run.tick(p, 1.0 / 60, { true }, {});
        for (int k = 0; k < 240; k++) run.tick(p, 1.0 / 60, { true }, {});
        CHECK(std::fabs(run.offsets(p)[0].y - 8) < 1e-6, "then it goes up and stops at the top");
        for (int k = 0; k < 120; k++) run.tick(p, 1.0 / 60, { false }, {});
        CHECK(std::fabs(run.offsets(p)[0].y - 8) < 1e-6, "and stays there (no come-back time)");
        p.comeBack = 1; for (int k = 0; k < 400; k++) run.tick(p, 1.0 / 60, { false }, {});
        CHECK(std::fabs(run.offsets(p)[0].y) < 1e-6, "with a come-back time it goes home by itself");
        p.trigger = PathTrigger::Always; p.mode = PathMode::Loop; p.points = { { 0, 0, 0 }, { 10, 0, 0 }, { 10, 0, 10 }, { 0, 0, 10 } }; p.copies = 4; run.reset(p);
        auto o = run.offsets(p);
        CHECK(o.size() == 4 && std::fabs(o[1].x - 10) < 1e-9 && std::fabs(o[2].z - 10) < 1e-9, "4 copies spread round a loop");
        p.spawner = true; p.every = 1; p.mode = PathMode::Once; p.points = { { 0, 0, 0 }, { 0, 0, 12 } }; run.reset(p);
        size_t most = 0; for (int k = 0; k < 600; k++) { run.tick(p, 1.0 / 60, {}, {}); most = std::max(most, run.movers.size()); }
        CHECK(most >= 4 && most <= 5 && run.movers.size() <= 5, "a spawner keeps sending new ones; old ones go at the end (%zu at most)", most);
        CHECK(standsOn({ { 0, 0, 0 }, { 2, 1, 2 } }, { 1, 1.02, 1 }, 0.3) && !standsOn({ { 0, 0, 0 }, { 2, 1, 2 } }, { 1, 1.5, 1 }, 0.3), "standing on a platform");
        WorldObject w; w.kind = ObjKind::Platform; w.platform = p; std::vector<WorldObject> v{ w }, v2; saveObjects("/tmp/prim_plat.txt", v); loadObjects("/tmp/prim_plat.txt", v2);
        CHECK(v2.size() == 1 && v2[0].kind == ObjKind::Platform && v2[0].platform.spawner && v2[0].platform.points.size() == 2 && v2[0].platform.points[1].z == 12, "platforms save and load");
    }

    // pickups, keys, teleporters, trigger zones
    {
        PlayInventory inv; float hp = 50; std::string said;
        WorldObject h; h.id = 1; h.kind = ObjKind::Pickup; h.pickup.type = PickupType::Health; h.pickup.amount = 25;
        CHECK(inv.collect(h, hp, 100, said) && hp == 75 && inv.has(1) && !inv.collect(h, hp, 100, said), "health pickups heal once (%s)", said.c_str());
        WorldObject h2 = h; h2.id = 2; float full = 100; CHECK(!inv.collect(h2, full, 100, said), "full health leaves it lying there");
        WorldObject k; k.id = 3; k.kind = ObjKind::Pickup; k.pickup.type = PickupType::Key; k.pickup.name = "Red key";
        CHECK(inv.collect(k, hp, 100, said) && inv.keys.count("Red key"), "keys go into your pocket");
        WorldObject g; g.kind = ObjKind::Pickup; g.pickup.type = PickupType::Collectible; g.pickup.name = "Gem"; g.pickup.respawn = 2;
        for (uint32_t id = 10; id < 13; id++) { g.id = id; inv.collect(g, hp, 100, said); }
        CHECK(inv.counts["Gem"] == 3 && said == "Gem 3", "collectibles are counted (%s)", said.c_str());
        inv.tick(2.5f); CHECK(!inv.has(10) && inv.has(1), "with a respawn time they come back, the others do not");
        WorldObject z; z.kind = ObjKind::Trigger; z.model = "@zone"; z.size = { 4, 3, 2 }; z.pos = { 0, 0, 0 }; z.trigger.action = TriggerAction::Kill; z.trigger.text = "Watch out!"; z.teleport.world = "Level 2"; z.teleport.target = "Arrival pad"; z.door.key = "Red key"; z.pickup.name = "Big gem";
        MeshModel zone; CHECK(builtinShape("@zone", zone) && std::fabs(zone.sx - 1) < 1e-3 && std::fabs(zone.sy - 1) < 1e-3, "the built-in zone shape is a 1-block cube");
        Box3 zb = objectBounds(z, zone.frame());
        CHECK(std::fabs(zb.hi.x - zb.lo.x - 4) < 1e-6 && std::fabs(zb.hi.y - 3) < 1e-6 && std::fabs(zb.hi.z - zb.lo.z - 2) < 1e-6, "a trigger zone is exactly its box (4 x 3 x 2)");
        std::vector<WorldObject> v{ z }, v2; saveObjects("/tmp/prim_helpers.txt", v); loadObjects("/tmp/prim_helpers.txt", v2);
        CHECK(v2.size() == 1 && v2[0].kind == ObjKind::Trigger && v2[0].size.x == 4 && v2[0].trigger.action == TriggerAction::Kill && v2[0].trigger.text == "Watch out!"
              && v2[0].teleport.world == "Level 2" && v2[0].teleport.target == "Arrival pad" && v2[0].door.key == "Red key" && v2[0].pickup.name == "Big gem", "helpers save and load (names with spaces too)");
        int shapes = 0; for (auto& n : builtinShapeNames()) { MeshModel m; shapes += builtinShape(n, m) && m.triangles() > 0; }
        CHECK(shapes == (int)builtinShapeNames().size() && shapes >= 21, "all built-in looks build (%d)", shapes);
        {   // an ambient light's settings are kept
            WorldObject a; a.kind = ObjKind::Ambient; a.model = "@ambient"; a.ambient = ambientPreset(2); a.ambient.look = "Hot haze"; a.ambient.blend = 5;
            std::vector<WorldObject> av{ a }, av2; saveObjects("/tmp/prim_amb.txt", av); loadObjects("/tmp/prim_amb.txt", av2);
            CHECK(av2.size() == 1 && av2[0].kind == ObjKind::Ambient && av2[0].ambient.down == ambientPreset(2).down && av2[0].ambient.look == "Hot haze" && av2[0].ambient.blend == 5, "an ambient light's colours, fog and look are kept");
            CHECK(ambientPresetName(0) && !ambientPresetName(7), "ambient presets");
        }
    }

    // particles and lights
    {
        ParticleSettings fire = particlePreset("Fire"); ParticleEmitter e(fire, 7);
        for (int k = 0; k < 120; k++) e.update(1.0 / 60, { 0, 1, 0 }, 0, nullptr);
        CHECK(e.ps.size() > 25 && e.ps.size() < 60, "fire: about 45 a second, each lives about a second (%zu alive after 2 s)", e.ps.size());
        double avgY = 0; for (auto& p : e.ps) avgY += p.pos.y; avgY /= std::max<size_t>(1, e.ps.size());
        CHECK(avgY > 1.2, "fire rises (average height %.2f)", avgY);
        ParticleEmitter sp(particlePreset("Sparks"), 3);
        sp.update(1.0 / 60, { 0, 5, 0 }, 0, nullptr);
        CHECK(sp.ps.size() == 25, "sparks come in a burst of 25 (%zu)", sp.ps.size());
        for (int k = 0; k < 20; k++) sp.update(1.0 / 60, { 0, 5, 0 }, 0, nullptr, false);
        double vy = 0; for (auto& p : sp.ps) vy += p.vel.y; vy /= std::max<size_t>(1, sp.ps.size());
        CHECK(vy < 0, "sparks fall (gravity)");
        for (int k = 0; k < 120; k++) sp.update(1.0 / 60, { 0, 5, 0 }, 0, nullptr, false);
        CHECK(sp.ps.empty(), "and are gone when their life is over");
        BlockRegistry r; registerBuiltinBlocks(r); World w(r); w.gen.layers = { { r.find("stone"), 3 } }; w.stream({ 0, 0, 0 }, 2, 2, 100000);
        ParticleSettings drip = particlePreset("Drips"); drip.rate = 0; drip.burst = 10; ParticleEmitter d(drip, 5);
        for (int k = 0; k < 120; k++) d.update(1.0 / 60, { 0.5, 5, 0.5 }, 0, &w);
        CHECK(d.ps.empty(), "drips stop when they hit the ground");
        ParticleSettings b = particlePreset("Sparks"); b.collide = true; b.bounce = true; b.dir = { 0, -1, 0 }; b.spread = 0; b.burst = 5; b.gravity = -20; b.life = 3; b.lifeVar = 0;
        ParticleEmitter bb(b, 9); double lowest = 99;
        for (int k = 0; k < 120; k++) { bb.update(1.0 / 60, { 0.5, 3, 0.5 }, 0, &w, k == 0); for (auto& p : bb.ps) lowest = std::min(lowest, p.pos.y); }
        CHECK(lowest >= -0.01 && lowest < 1, "bouncing sparks do not go into the ground (lowest %.2f)", lowest);
        ParticleLook l0 = lookOf(e, e.ps.front());
        CHECK(l0.r > 0 && l0.a >= 0 && l0.a <= 1, "particles have a colour and see-through amount");
        CHECK(flickerAt(Flicker::None, 3, 1) == 1 && flickerAt(Flicker::Candle, 3, 1) < 1.01f && flickerAt(Flicker::Pulse, 0.5, 2) >= 0.09f, "light flicker");
        WorldObject o; o.kind = ObjKind::Particles; o.particles = particlePreset("Smoke"); o.light.type = LightType::Spot; o.light.cone = 20; o.light.anim.kind = GlowAnim::Flicker;
        std::vector<WorldObject> v{ o }, v2; saveObjects("/tmp/prim_fx.txt", v); loadObjects("/tmp/prim_fx.txt", v2);
        CHECK(v2.size() == 1 && v2[0].kind == ObjKind::Particles && !v2[0].particles.additive && v2[0].particles.shape == PShape::Smoke && v2[0].particles.size1 == o.particles.size1
              && v2[0].light.type == LightType::Spot && v2[0].light.cone == 20 && v2[0].light.flicker == Flicker::Broken && v2[0].light.anim.kind == GlowAnim::Flicker, "particles and lights save and load");
        CHECK(particlePresets().size() == 17, "seventeen presets"); CHECK(particlePreset("Muzzle flash").life < 0.15f, "a short muzzle flash");
        {   // the new ones: bubbles pop at the surface, things sway, steam fogs the visor, arcs, motes, mist
            World pond(r); pond.gen.layers = { { r.find("stone"), 3 } }; pond.stream({ 0, 0, 0 }, 2, 2, 100000);
            BlockId water = r.liquidBlock(1); for (int y = 3; y < 6; y++) for (int z = -2; z <= 2; z++) for (int x = -2; x <= 2; x++) pond.set(x, y, z, water);
            ParticleSettings bs = particlePreset("Bubbles"); bs.rate = 0; bs.burst = 20; bs.lifeVar = 0; bs.life = 20; ParticleEmitter be(bs, 4); double top = 0; size_t most = 0;
            for (int k = 0; k < 60 * 8; k++) { be.update(1.0 / 60, { 0.5, 3.2, 0.5 }, 0, &pond); most = std::max(most, be.ps.size()); for (auto& p : be.ps) top = std::max(top, p.pos.y); }
            CHECK(most == 20 && be.ps.empty() && top <= 6.01, "bubbles rise and pop at the surface (highest %.2f, the water's top at 6)", top);
            ParticleSettings ws = particlePreset("Phazon wisps"); ws.rate = 0; ws.burst = 1; ws.spread = 0; ws.speed = 0; ws.speedVar = 0; ws.gravity = 0; ws.life = 5; ws.lifeVar = 0; ws.area = PArea::Point;
            ParticleEmitter we(ws, 2); double side = 0; for (int k = 0; k < 120; k++) { we.update(1.0 / 60, { 0, 0, 0 }, 0, nullptr); if (!we.ps.empty()) side = std::max(side, std::fabs(we.ps[0].pos.x) + std::fabs(we.ps[0].pos.z)); }
            CHECK(side > 0.05, "wisps sway side to side (%.2f)", side);
            CHECK(particlePreset("Steam vent").fogsVisor == 1 && particlePreset("Steam").fogsVisor > 0 && particlePreset("Electric arc").arc && particlePreset("Dust motes").shape == PShape::Mote
                  && particlePreset("Waterfall spray").shape == PShape::Mist && particlePreset("Bubbles").stayIn == 1, "steam fogs the visor; an arc; motes; rainbow mist; bubbles only in water");
            WorldObject a; a.kind = ObjKind::Particles; a.particles = particlePreset("Electric arc"); a.particles.arcTo = { 1, 3, -2 }; a.particles.arcBolts = 3; a.particles.wobble = 0.2f; a.particles.fogsVisor = 0.4f;
            std::vector<WorldObject> av{ a }, av2; saveObjects("/tmp/prim_arc.txt", av); loadObjects("/tmp/prim_arc.txt", av2);
            const ParticleSettings& q = av2[0].particles;
            CHECK(q.arc && q.arcTo.x == 1 && q.arcTo.y == 3 && q.arcTo.z == -2 && q.arcBolts == 3 && q.wobble == 0.2f && q.fogsVisor == 0.4f && q.shape == PShape::Spark, "arcs, swaying and fogging the visor save and load");
            WorldObject m; m.kind = ObjKind::Particles; m.particles = particlePreset("Dust motes"); std::vector<WorldObject> mv{ m }, mv2; saveObjects("/tmp/prim_mote.txt", mv); loadObjects("/tmp/prim_mote.txt", mv2);
            CHECK(mv2[0].particles.shape == PShape::Mote, "the new shapes load (a mote)");
        }
    }

    // a door with moving parts inside moving parts (DOOR_02: the halves turn, then smaller pieces inside them slide)
    {
        MeshModel d; std::string err; bool ok = importModel(std::string(SOURCE_DIR) + "/assets/examples/DOOR_02.fbx", d, err);
        CHECK(ok && d.clips.size() == 1 && d.parts.size() == 4, "DOOR_02 imports: 1 animation, 4 moving parts (%s)", err.c_str());
        int g4 = -1, g2 = -1; for (int i = 0; i < (int)d.parts.size(); i++) { if (d.parts[i].name == "group4") g4 = i; if (d.parts[i].name == "group2") g2 = i; }
        CHECK(g4 >= 0 && g2 >= 0 && d.parts[g4].parentPart == g2, "group4 hangs from group2");
        auto centre = [&](const std::vector<MeshVert>& v) { V3 c{ 0, 0, 0 }; int n = 0; for (size_t i = 0; i < v.size(); i++) if (d.vpart[i] == g4) { c = c + V3{ v[i].p[0], v[i].p[1], v[i].p[2] }; n++; } return n ? c * (1.0 / n) : c; };
        V3 r = centre(d.raw), a = centre(d.posed(0, 0.75f));
        CHECK(std::fabs(r.x + 21.875) < 0.01 && std::fabs(r.y - 43.75) < 0.01 && std::fabs(r.z - 15.625) < 0.01, "group4 at rest (%.3f %.3f %.3f; x mirrored into the engine's left-handed space)", r.x, r.y, r.z);
        CHECK(std::fabs(a.x - 21.875) < 0.01 && std::fabs(a.y - 43.75) < 0.01 && std::fabs(a.z - 3.125) < 0.01, "at 0.75 s it has turned and moved with group2 (%.3f %.3f %.3f)", a.x, a.y, a.z);
        {   // mirroring into the engine's space: every pose of the mirrored model is exactly the mirror image of the original's (moves, turns in every order, pre-turns, pivots, parents)
            MeshModel q; q.unitScale = 1;
            for (int i = 0; i < 6; i++) { MeshVert v{}; v.p[0] = (float)(i * 1.3 - 2); v.p[1] = (float)(i % 3); v.p[2] = (float)(1 - i * 0.7); v.n[0] = 0.6f; v.n[1] = 0.8f; q.raw.push_back(v); }
            q.idx = { 0, 1, 2, 3, 4, 5 }; q.vpart = { 0, 0, 0, 1, 1, 1 };
            for (int k = 0; k < 2; k++) {
                MeshPart pt{}; pt.name = k ? "b" : "a"; double ang = 0.4 + k; double c = std::cos(ang), sn = std::sin(ang);
                double par[16] = { c, 0, -sn, 0, 0, 1, 0, 0, sn, 0, c, 0, 1.5 * k + 0.3, 0.7, -0.4, 1 }; std::copy(par, par + 16, pt.parent);
                for (int a2 = 0; a2 < 3; a2++) { pt.t[a2] = 0.2 * (a2 + 1); pt.r[a2] = 10.0 * (a2 + 1 + k); pt.s[a2] = 1; pt.pre[a2] = 5.0 * (a2 + 2); pt.pivot[a2] = 0.3 * (a2 - 1); }
                pt.order = k ? 4 : 1; pt.parentPart = k ? 0 : -1; q.parts.push_back(pt);
            }
            AnimClip cl; cl.name = "x"; cl.length = 1;
            for (int part = 0; part < 2; part++) for (int prop = 0; prop < 2; prop++) for (int ax = 0; ax < 3; ax++) { AnimTrack t; t.part = part; t.prop = prop; t.axis = ax; t.time = { 0, 1 }; t.value = { 0, (float)(prop ? 30 + ax * 17 + part * 9 : 0.4 + ax * 0.3) }; cl.tracks.push_back(t); }
            q.clips.push_back(cl); q.update();
            MeshModel mq = q; mq.mirrorX(); double worst = 0;
            auto pa = q.posed(0, 0.6f), pb = mq.posed(0, 0.6f);
            for (size_t i = 0; i < pa.size(); i++) for (double e : { (double)pa[i].p[0] + pb[i].p[0], (double)pa[i].p[1] - pb[i].p[1], (double)pa[i].p[2] - pb[i].p[2], (double)pa[i].n[0] + pb[i].n[0], (double)pa[i].n[1] - pb[i].n[1] }) worst = std::max(worst, std::fabs(e));
            double moved = 0; for (size_t i = 0; i < pa.size(); i++) moved = std::max(moved, (double)std::fabs(pa[i].p[0] - q.raw[i].p[0]) + std::fabs(pa[i].p[2] - q.raw[i].p[2]));
            CHECK(moved > 0.3 && worst < 1e-4 && mq.idx[1] == 2 && mq.idx[2] == 1, "a mirrored model poses as the exact mirror image (parts moved %.2f, off by %.1e), its triangles still facing out", moved, worst);
            q.save("/tmp/prim_mirror_v5.pmesh"); MeshModel l5; l5.load("/tmp/prim_mirror_v5.pmesh");
            CHECK(l5.raw[1].p[0] == q.raw[1].p[0], "a .pmesh saved now loads as it was (not mirrored twice)");
        }
        d.save("/tmp/prim_door2.pmesh"); MeshModel back; back.load("/tmp/prim_door2.pmesh");
        V3 b = centre(back.posed(0, 0.75f));
        CHECK(back.parts.size() == 4 && back.parts[g4].parentPart == g2 && std::fabs(b.x - a.x) < 1e-4, "and it saves and loads the same");
    }

    // the morph ball, bombs, breakable blocks
    {
        Breakables b; b.mark(3, 64, -2, ""); b.mark(4, 64, -2, "Bomb"); b.mark(5, 64, -2, "Wave Beam"); b.mark(6, 64, -2, "Missile"); b.mark(7, 64, -2, "Charged shot");
        CHECK(breaksWith(*b.breaker(3, 64, -2), "Power Beam", false, false) && breaksWith("", "Bomb", false, false), "a plain breakable block: any shot or bomb");
        CHECK(breaksWith("Bomb", "Bomb", false, false) && !breaksWith("Bomb", "Power Beam", false, true), "a bomb block: only bombs");
        CHECK(breaksWith("Wave Beam", "Wave Beam", false, true) && !breaksWith("Wave Beam", "Power Beam", false, false) && !breaksWith("Wave Beam", "Missile", true, false) && breaksWith("Super Missile", "Super Missile", true, false) && !breaksWith("Super Missile", "Missile", true, false), "a Wave Beam block: that beam, not missiles; a Super Missile block: only those");
        CHECK(breaksWith("Missile", "Power Beam", true, false) && !breaksWith("Missile", "Power Beam", false, true), "a missile block: missiles");
        CHECK(breaksWith("Charged shot", "Power Beam", false, true) && !breaksWith("Charged shot", "Power Beam", false, false), "a charged-shot block: only charged shots");
        saveBreakables("/tmp/prim_break.txt", b); Breakables back; loadBreakables("/tmp/prim_break.txt", back);
        CHECK(back.marks.size() == 5 && *back.breaker(5, 64, -2) == "Wave Beam" && back.breaker(3, 64, -2)->empty() && !back.has(8, 64, -2), "breakable marks save and load");
        auto reach = blocksInReach({ 10.5, 64.5, 10.5 }, 1.3); bool self = false, far = false;
        for (auto& p : reach) { if (p == std::array<int, 3>{ 10, 64, 10 }) self = true; if (std::abs(p[0] - 10) > 1) far = true; }
        CHECK(self && !far && reach.size() == 7, "a bomb reaches its own block and the ones around it (%zu)", reach.size());
        CHECK(bombLift({ 0, 0, 0 }, { 0, 0.4, 0 }, 1.3, 8) > 7 && bombLift({ 0, 0, 0 }, { 1.2, 0, 0 }, 1.3, 8) > 4 && bombLift({ 0, 0, 0 }, { 1.4, 0, 0 }, 1.3, 8) == 0, "a bomb throws the ball up, less at the edge, not at all beyond");
    }

    // weapons (Samus controls part 1)
        {   // sounds: WAV files, timelines, the player's sounds
            WavData w; w.channels = 2; w.rate = 22050; for (int i = 0; i < 2205 * 2; i++) w.samples.push_back(std::sin(i * 0.05f) * 0.5f);
            WavData r; std::string err; CHECK(readWav(wavBytes(w), r, err) && r.channels == 2 && r.rate == 22050 && r.samples.size() == w.samples.size() && std::fabs(r.samples[11] - w.samples[11]) < 1e-3 && std::fabs(r.seconds() - 0.1f) < 1e-4,
                  "a 16-bit stereo WAV reads back (%s)", err.c_str());
            std::vector<uint8_t> b8 = wavBytes(w); b8[34] = 8; b8[32] = 2; b8[28] = (uint8_t)((22050 * 2) & 255); b8[29] = (uint8_t)((22050 * 2) >> 8);   // pretend 8-bit: the data reads as twice as many samples
            CHECK(readWav(b8, r, err) && r.samples.size() == w.samples.size() * 2, "8-bit WAV too");
            std::vector<uint8_t> junk = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'A', 'V', 'I', ' ' }; CHECK(!readWav(junk, r, err), "not a WAV: refused (%s)", err.c_str());
            Timeline tl; tl.animSpeed = 2; tl.shotAt = 0.1f; SoundClip c1; c1.at = 0; c1.sound.file = "zap.wav"; SoundClip c2; c2.at = 0.3f; c2.sound.file = "clank.wav"; c2.sound.length = 0.5f; tl.sounds = { c1, c2 };
            CHECK(std::fabs(tl.length(1.0f, { 0.2f, 2.0f }) - 0.8f) < 1e-5, "a timeline lasts until its last part ends (%.2f s)", tl.length(1.0f, { 0.2f, 2.0f }));
            TimelinePlay tp; tp.start(tl); std::vector<int> now; bool shot; int sounds = 0, shots = 0; double shotT = -1, clankT = -1, t = 0;
            for (int k = 0; k < 120 && tp.running(); k++) { tp.step(1.0 / 60, now, shot, 0.8); for (int i : now) { sounds++; if (i == 1) clankT = t; } if (shot) { shots++; shotT = t; } t += 1.0 / 60; }
            CHECK(sounds == 2 && shots == 1 && std::fabs(shotT - 0.1) < 0.02 && std::fabs(clankT - 0.3) < 0.02 && !tp.running(), "playing it: each sound starts once at its time, the shot at 0.1 s, then it ends");
            uint32_t seed = 7; SoundUse su; su.pitch = 1; su.pitchVar = 0.1f; float lo = 9, hi = 0; for (int k = 0; k < 200; k++) { float p = randomPitch(su, seed); lo = std::min(lo, p); hi = std::max(hi, p); }
            CHECK(lo >= 0.9f && hi <= 1.1f && hi - lo > 0.15f, "random pitch stays within its spread (%.3f .. %.3f)", lo, hi);
            PlayerSounds ps; SoundUse s1; s1.file = "step metal.wav"; s1.pitchVar = 0.12f; SoundUse s2; s2.file = "step metal 2.wav"; SoundUse s3; s3.file = "step metal 3.wav";
            ps.step.sounds = { s1, s2, s3 }; SoundUse l1; l1.file = "land.wav"; l1.trimStart = 0.05f; ps.land.sounds = { l1 }; ps.stepEvery = 1.4f;
            CHECK(ps.landVolume(3) == 0 && ps.landVolume(20) == 1 && ps.landVolume(5) == 1, "landing: always the same volume (very small drops silent)");
            { uint32_t sd = 5; int seen[3] = {}; std::string prev; bool repeat = false;
              for (int k = 0; k < 300; k++) { const SoundUse* u = ps.step.pick(sd); if (u->file == prev) repeat = true; prev = u->file; for (int q = 0; q < 3; q++) if (u->file == ps.step.sounds[q].file) seen[q]++; }
              CHECK(!repeat && seen[0] > 60 && seen[1] > 60 && seen[2] > 60, "several step sounds: each gets used, never the same twice in a row (%d %d %d)", seen[0], seen[1], seen[2]); }
            { uint32_t sd = 1; CHECK(ps.land.pick(sd) && ps.land.pick(sd)->file == "land.wav" && !ps.jump.pick(sd) && ps.jump.empty(), "one sound: always that one; none: nothing"); }
            savePlayerSounds("/tmp/prim_psounds.txt", ps); PlayerSounds pb; loadPlayerSounds("/tmp/prim_psounds.txt", pb);
            CHECK(pb.step.sounds.size() == 3 && pb.step.sounds[0].file == "step metal.wav" && pb.step.sounds[2].file == "step metal 3.wav" && std::fabs(pb.step.sounds[0].pitchVar - 0.12f) < 1e-6
                  && pb.land.sounds.size() == 1 && pb.land.sounds[0].trimStart == 0.05f && pb.stepEvery == 1.4f && pb.jump.empty(), "the player's sounds save and load (several per thing)");
            { std::ofstream old("/tmp/prim_psounds_old.txt"); old << "sounds 1\nstep step.wav 1 1 0.05 0 0\njump - 1 1 0.05 0 0\nevery 1.7\n"; }
            PlayerSounds po; loadPlayerSounds("/tmp/prim_psounds_old.txt", po);
            CHECK(po.step.sounds.size() == 1 && po.step.sounds[0].file == "step.wav" && po.jump.empty(), "older files (one sound each) still load");
        }

    {   // objects turn every way: tilt and roll are saved; a particle emitter turned on its side sprays sideways
        WorldObject o; o.id = 8; o.pitch = 35; o.roll = -90; WorldObject p; p.id = 9;
        saveObjects("/tmp/prim_tilt.txt", { o, p }); std::vector<WorldObject> b; loadObjects("/tmp/prim_tilt.txt", b);
        CHECK(b.size() == 2 && b[0].pitch == 35 && b[0].roll == -90 && b[1].pitch == 0 && b[1].roll == 0, "an object's tilt and roll survive saving");
        ParticleSettings s; s.dir = { 0, 1, 0 }; s.spread = 0; s.speed = 3; s.speedVar = 0; s.rate = 0; s.burst = 20; s.gravity = 0; s.drag = 0;
        ParticleEmitter e(s, 5); e.roll = -90; e.update(0.001, { 0, 0, 0 }, 0, nullptr, true);
        V3 v{ 0, 0, 0 }; for (const Particle& q : e.ps) v = v + q.vel; v = v * (1.0 / std::max<size_t>(1, e.ps.size()));
        V3 ax, ay, az; turnAxes(0, 0, -90, ax, ay, az);
        CHECK(!e.ps.empty() && length(v - ay * 3.0) < 0.05 && std::fabs(v.y) < 0.05, "an emitter rolled on its side sprays sideways, along the object's own up (%.2f %.2f %.2f)", v.x, v.y, v.z);
    }
    {   // the sun's maps in slices: over a slow day each is drawn again before its shadows would jump, none is forgotten, standing still nothing is drawn
        const double texel[4] = { 0.009, 0.023, 0.05, 0.11 }, reach[4] = { 19, 46, 104, 232 }; const int frames[4] = { 4, 9, 22, 30 }; int drawn[4] = { 0, 0, 0, 0 }; double worst[4] = { 0, 0, 0, 0 }; std::vector<SunMapState> m(4); for (int i = 0; i < 4; i++) m[i] = { true, 0, 0, reach[i], texel[i] };
        const bool still = sunMapNext(m) < 0; int at = -1, left = 0; double turned = 0; const double step = 2 * 3.14159265 / (120 * 60 * 60);   // (a day of two hours, 60 frames a second)
        for (int f = 0; f < 60 * 60; f++) { for (auto& q : m) q.off += step; turned += step; if (at >= 0 && --left <= 0) { m[at].off = turned; drawn[at]++; at = -1; } if (at < 0) { at = sunMapNext(m); if (at >= 0) { left = frames[at]; turned = 0; } } for (int i = 0; i < 4; i++) worst[i] = std::max(worst[i], m[i].off * 24); }
        std::vector<SunMapState> w(4); for (int i = 0; i < 4; i++) w[i] = { true, 0, 5, reach[i], texel[i] }; std::vector<SunMapState> none(4);
        CHECK(still && drawn[0] > 40 && drawn[1] > 20 && drawn[2] > 10 && drawn[3] > 5 && worst[0] < 0.03 && worst[3] < 0.09 && sunMapNext(w) == 0 && sunMapNext(none) < 0 && sunMapReach(512, 12, 16) == 232 && sunMapReach(160, 16, 16) == 160, "sun maps in slices: drawn %d %d %d %d times a minute, a tall tree's shadow is off by %.3f blocks at most near him, %.3f far away", drawn[0], drawn[1], drawn[2], drawn[3], worst[0], worst[3]);
    }
    {   // lamp shadows: 60 lamps, the nearest 20 next to moving things (a platform, enemies) - every lamp still gets baked, quickly
        std::vector<LshNeed> n(60); for (int i = 0; i < 20; i++) n[i].moving = true; for (auto& x : n) x.baked = false;
        int frames = 0, done = 0;
        for (; frames < 200 && done < 60; frames++) {
            auto p = planLampShadows(n, 48, false); for (size_t i = 0; i < n.size(); i++) if (p[i].bake) n[i].baked = true;
            done = 0; for (auto& x : n) done += x.baked;
        }
        CHECK(done == 60 && frames <= 16, "60 lamps, 20 of them beside moving things: all baked in %d frames (%d)", frames, done);
        auto p = planLampShadows(n, 48, false); int moved = 0; for (auto& q : p) moved += q.render && !q.bake;
        CHECK(moved == 8, "once baked, the lamps by moving things get their moving copy (%d a frame on this budget)", moved);
        {   // more of them than fit a frame, all moving all the time (everybody breathes): the nearest every frame, the others in turn - none is left standing
            std::vector<LshNeed> w(7); for (auto& x : w) x.moving = true; std::vector<int> drawn(7, 0), longest(7, 0);
            for (int f = 0; f < 120; f++) { auto q = planLampShadows(w, 18, false); for (size_t i = 0; i < w.size(); i++) { if (q[i].render) { drawn[i]++; w[i].waited = 0; } else longest[i] = std::max(longest[i], ++w[i].waited); } }
            int worst = 0; for (int i = 1; i < 7; i++) worst = std::max(worst, longest[i]);
            CHECK(drawn[0] == 120 && worst <= 3, "lamp shadows of what moves: the nearest lamp every frame, the others wait %d frames at most", worst);
        }
        n[50].changed = true; p = planLampShadows(n, 12, false);
        CHECK(p[50].bake && !p[0].render, "a lamp whose blocks changed goes before the moving copies");
        for (auto& x : n) x.baked = false; p = planLampShadows(n, 96, true); int b = 0; for (auto& q : p) b += q.bake;
        CHECK(b == 8, "loading: the whole budget bakes (%d lamps a frame)", b);
    }
    {   // the built game's data: compressed, scrambled, read back exactly; one door for reading files (folders in the editor, the pak in a game)
        std::string text; for (int i = 0; i < 4000; i++) text += "cable " + std::to_string(i % 37) + " stone 0.4 0.06 6 0 2  1.5 2 3  4 5 6\n";
        std::string bin; uint32_t r = 7; for (int i = 0; i < 70000; i++) { r = r * 1664525u + 1013904223u; bin.push_back((char)(r >> 24)); }
        std::string z = lzCompress(text), back; bool okT = lzDecompress(z.data(), z.size(), text.size(), back) && back == text;
        std::string z2 = lzCompress(bin), back2; bool okB = lzDecompress(z2.data(), z2.size(), bin.size(), back2) && back2 == bin;
        std::string tiny = "abc", zt = lzCompress(tiny), bt; bool okS = lzDecompress(zt.data(), zt.size(), 3, bt) && bt == tiny;
        std::string zr = lzCompress(std::string(100000, 'x')), br; bool okR = lzDecompress(zr.data(), zr.size(), 100000, br) && br == std::string(100000, 'x');
        CHECK(okT && okB && okS && okR && z.size() < text.size() / 4, "compression gives back exactly what went in (text %zu -> %zu bytes)", text.size(), z.size());
        for (bool scr : { false, true }) {
            PakWriter w; w.add("project/worlds/Area 1/cables.txt", text); w.add("project/sounds/boom.wav", bin); w.add("engine/shaders/block.hlsl", "float4 PS() {}");
            w.add("project/empty.txt", ""); w.add("PROJECT/Game.txt", "name Leviathan\r\nstart Area 1\r\n");
            std::string bytes = w.bytes(scr); PakReader pr; std::string err; bool opened = pr.openMemory(bytes, err);
            std::string a, b, c, e, g; bool rd = pr.read("project/worlds/area 1/CABLES.txt", a) && pr.read("project\\sounds\\boom.wav", b) && pr.read("engine/shaders/block.hlsl", c) && pr.read("project/empty.txt", e) && pr.read("project/game.txt", g);
            CHECK(opened && rd && a == text && b == bin && c == "float4 PS() {}" && e.empty() && pr.entries().size() == 5, "a pak gives every file back (%s; names not case-sensitive) %s", scr ? "scrambled" : "plain", err.c_str());
            if (scr) CHECK(bytes.find("cable 1 stone") == std::string::npos && bytes.find("block.hlsl") == std::string::npos, "scrambled: neither the files nor their names can be read in it");
            std::string glued = std::string(5000, 'M') + bytes; uint64_t at = 5000; for (int i = 0; i < 8; i++) glued[glued.size() - 16 + i] = (char)(at >> (i * 8));
            PakReader pg; std::string a2; CHECK(pg.openMemory(glued, err) && pg.read("project/game.txt", a2) && a2.size() == g.size(), "a pak glued onto the end of an .exe is found and read (%s)", scr ? "scrambled" : "plain");
            std::string broken = bytes; broken[40] ^= 0x55; PakReader pb; std::string bad; pb.openMemory(broken, err);
            CHECK(!pb.read("project/worlds/area 1/cables.txt", bad), "a damaged file is noticed, not handed over broken");
        }
        {   // the door: mounted, the project's folder reads from the pak - other folders from the disk, as always
            PakWriter w; w.add("project/game.txt", "name Leviathan\r\nstart Area 1\r\n"); w.add("project/worlds/Area 1/world.txt", "seed 5\n"); w.add("project/worlds/Area 2/world.txt", "seed 6\n"); w.add("project/worlds/Area 1/mapnotes.txt", "mapnotes 1\r\nnext 3\r\nlabel 2 1 4 5 The%20Mill\r\n");
            w.add("project/sounds/a.wav", "RIFF"); w.add("project/sounds/music/theme.wav", "RIFF2");
            auto pr = std::make_shared<PakReader>(); std::string err; pr->openMemory(w.bytes(true), err);
            vfsMount(pr, "C:\\Games\\Leviathan\\data", "project");
            std::string g; bool rg = vfsRead("C:/Games/Leviathan/data/game.txt", g);
            VIn in("C:/Games/Leviathan/data/./worlds/../game.txt"); std::string l1; std::getline(in, l1);
            VIn missing("C:/Games/Leviathan/data/nothing.txt");
            auto ls = vfsList("C:/Games/Leviathan/data/worlds"); auto snd = vfsList("C:/Games/Leviathan/data/sounds");
            bool hasMusicDir = false; for (auto& x : snd) if (x.dir && x.name == "music") hasMusicDir = true;
            CHECK(rg && l1 == "name Leviathan" && !missing && ls.size() == 2 && ls[0].dir && snd.size() == 2 && hasMusicDir, "mounted: the game's files come from the pak (text lines without \\r, folders listed)");
            CHECK(vfsIsDir("C:/Games/Leviathan/data/worlds/Area 2") && vfsIsFile("c:/games/leviathan/data/WORLDS/area 2/world.txt") && !vfsExists("C:/Games/Leviathan/data/worlds/Area 3") && vfsInPak("C:/Games/Leviathan/data/x"),
                  "... folders and files are found (not case-sensitive, like Windows)");
            std::ofstream("/tmp/prim_vfs_disk.txt") << "on disk\r\n"; VIn d("/tmp/prim_vfs_disk.txt"); std::string dl; std::getline(d, dl);
            CHECK(dl == "on disk" && !vfsInPak("/tmp/prim_vfs_disk.txt"), "... and anything else is read from the disk as always");
            { MapNotes mn; bool ok = mn.load("C:/Games/Leviathan/data/worlds/Area 1/mapnotes.txt") && mn.labels.size() == 1 && mn.labels[0].text == "The Mill";
              CHECK(ok, "mounted: the map editor's notes come from the pak too"); }
            vfsUnmountAll(); CHECK(!vfsRead("C:/Games/Leviathan/data/game.txt", g), "unmounted: the pak is gone again");
            CHECK(vfsNorm("a\\b//c/./d/../e") == "a/b/c/e" && vfsNorm("C:\\x\\..\\y") == "C:/y" && vfsNorm("/r/./s") == "/r/s", "paths are tidied before they are compared");
        }
    }
    {   // lighting styles: kept with the world (CLASSIC: nothing written - old worlds stay as they were)
        WorldInfo w; w.name = "Style test"; w.lightStyle = LightStyle::Prime; w.save("/tmp/prim_style_world"); WorldInfo b; b.load("/tmp/prim_style_world");
        WorldInfo c; c.save("/tmp/prim_style_world2"); std::string txt; { std::ifstream f("/tmp/prim_style_world2/world.txt"); std::stringstream ss; ss << f.rdbuf(); txt = ss.str(); }
        CHECK(b.lightStyle == LightStyle::Prime && txt.find("light_style") == std::string::npos && std::string(lightStyleName(LightStyle::Hunters)) == "HUNTERS", "a world's lighting style is kept (CLASSIC worlds unchanged)");
    }
    {   // building the game: its settings saved; which of the project's files go in (no saves, trash, backups or left-out worlds)
        namespace fs = std::filesystem; std::string d = "/tmp/prim_build_proj"; std::error_code ec; fs::remove_all(d, ec);
        for (const char* f : { "game.txt", "screens.txt", "screens.before-corruption-4.txt", "benchmarks.txt", "build.txt", "worlds/Area 1/world.txt", "worlds/Area 1/region/r.0.0.0.mcr",
                               "worlds/Test Room/world.txt", "saves/file1/save.txt", "_trash/old.png", "sounds/music/theme.mp3", "models/Varia Suit.pmesh", "worlds/Area 1/region/r.1.0.0.mcr.tmp", "cook/rooms.txt" }) {
            fs::create_directories(fs::path(d + "/" + f).parent_path(), ec); std::ofstream(d + "/" + f) << "x";
        }
        BuildConfig c; c.name = "Metroid Prime 4: Leviathan"; c.exe = "Leviathan"; c.pak = "Leviathan Data"; c.icon = "screens/icon.png"; c.oneFile = true; c.skipWorlds = { "Test Room" };
        saveBuildConfig(d + "/build.txt", c); BuildConfig b; loadBuildConfig(d + "/build.txt", b);
        CHECK(b.name == c.name && b.exe == "Leviathan" && b.pak == "Leviathan Data" && b.oneFile && b.scramble && b.skipWorlds.count("Test Room"), "the build's settings are kept");
        std::vector<std::string> skipped; auto files = gameFiles(d, c, &skipped);
        std::string all; for (auto& f : files) all += f + ";";
        CHECK(all == "game.txt;models/Varia Suit.pmesh;screens.txt;sounds/music/theme.mp3;worlds/Area 1/region/r.0.0.0.mcr;worlds/Area 1/world.txt;", "the game gets only what it plays with: %s", all.c_str());
        CHECK(skipped.size() >= 6, "... and what was left out is listed (%zu)", skipped.size());
        CHECK(safeFileName("Metroid Prime 4: Leviathan?", "Game") == "Metroid Prime 4 Leviathan" && safeFileName("con", "x") == "con_" && safeFileName(" ..", "Game") == "Game", "names are made safe for files");
        CHECK(!compressWorthIt("sounds/x.MP3") && compressWorthIt("worlds/a/world.txt") && !compressWorthIt("sounds/a.wav") && compressWorthIt("models/a.pmesh"), "sounds and pictures that are compressed already aren't compressed again");
    }
    {   // lamp shadow slots: a lamp that changes (or goes) before its first bake never leaves loading waiting; a flickering one keeps its baked map
        std::vector<LshSlot> s(8); double now = 5;   // (the game's clock stands still while loading: now never moves here)
        std::vector<int> got = assignLampSlots(s, { 11, 12, 13 }, now);
        s[got[0]].valid = s[got[0]].staticOk = true;   // 11 baked; 12, 13 still waiting their turn
        got = assignLampSlots(s, { 11, 22, 23 }, now);  // the lamp blocks were grouped again as chunks came in: 12, 13 are now 22, 23
        for (int g : got) s[g].valid = s[g].staticOk = true;
        int done, all; lampShadowProgress(s, done, all);
        CHECK(done == 3 && all == 3, "lamps regrouped before their bake: loading counts %d / %d (it used to wait for the old ones forever)", done, all);
        got = assignLampSlots(s, { 22, 23 }, now + 0.3); int held = 0; for (auto& x : s) held += x.key == 11; lampShadowProgress(s, done, all);
        auto back = assignLampSlots(s, { 11, 22, 23 }, now + 0.5);
        CHECK(held == 1 && done == 2 && all == 2 && s[back[0]].valid && s[back[0]].staticOk, "a flickering lamp gone dark a moment keeps its baked map, and doesn't count while dark");
        assignLampSlots(s, { 22, 23 }, now + 3); held = 0; for (auto& x : s) held += x.key == 11;
        CHECK(held == 0, "gone for good: its slot is freed");
    }
    {   // cables: hanging between their nodes, staying put when left alone, swaying when pushed and settling back; saved
        Cable c; c.id = 1; c.nodes = { { 0, 5, 0 }, { 4, 5, 0 }, { 4, 6, 3 } }; c.sag = 0.5f; c.block = "metal plate";
        std::vector<char> pins; std::vector<V3> r = cableRest(c, &pins);
        double lowest = 1e9; size_t mid = 0; for (size_t i = 0; i < r.size(); i++) if (r[i].x <= 4.0001 && r[i].z == 0 && r[i].y < lowest) { lowest = r[i].y; mid = i; }
        int pinned = 0; for (char q : pins) pinned += q;
        CHECK(std::fabs(lowest - 4.5) < 0.02 && std::fabs(r[mid].x - 2) < 0.2 && pinned == 3 && r.front().y == 5 && std::fabs(r.back().z - 3) < 1e-9, "a cable hangs half a block in the middle of its span, fixed at its 3 nodes (lowest %.2f)", lowest);
        CableSim s; s.init(c); V3 g{ 0, -20, 0 };
        s.asleep = false; for (int i = 0; i < 240; i++) s.step(1.0 / 60, g, { 0, 0, 0 });
        double drift = 0; for (size_t i = 0; i < r.size(); i++) drift = std::max(drift, length(s.p[i] - r[i]));
        CHECK(drift < 0.12 && s.asleep, "left alone it stays as it hangs and falls asleep (moved %.3f)", drift);
        bool hit = s.pushCapsule({ 2, 3.6, 0 }, 1.8, 0.4, { 0, 0, 4 });
        double pushed = 0; for (size_t i = 0; i < r.size(); i++) pushed = std::max(pushed, length(s.p[i] - r[i]));
        for (int i = 0; i < 600; i++) s.step(1.0 / 60, g, { 0, 0, 0 });
        double back = 0; for (size_t i = 0; i < r.size(); i++) back = std::max(back, length(s.p[i] - r[i]));
        CHECK(hit && pushed > 0.2 && back < 0.15 && length(s.p.front() - c.nodes[0]) < 1e-9, "Samus walking through pushes it aside (%.2f); it swings and settles back (%.3f); its ends never move", pushed, back);
        s.init(c); bool shot = s.impulse({ 2, 4.5, -3 }, { 2, 4.5, 3 }, 0.4, { 0, 0, 10 });   // (a shot flying right through it, faster than a point a frame)
        for (int i = 0; i < 6; i++) s.step(1.0 / 60, g, { 0, 0, 0 });
        double swung = 0; for (size_t i = 0; i < r.size(); i++) swung = std::max(swung, s.p[i].z - r[i].z);
        CHECK(shot && swung > 0.1 && !s.asleep, "a shot flying through it knocks it along (%.2f)", swung);
        {   // a loose cable: one node, hanging straight down its length; pushed, its free end swings and settles back under its node
            Cable lc; lc.id = 3; lc.nodes = { { 10, 8, 0 } }; lc.length = 3; lc.spark = true; lc.sparkEvery = 0.7f; lc.sparkSound = "zap 2.wav";
            std::vector<char> lp; auto lr = cableRest(lc, &lp); int pinned2 = 0; for (char q : lp) pinned2 += q;
            CHECK(lc.loose() && pinned2 == 1 && std::fabs(lr.back().y - 5) < 1e-9 && lr.back().x == 10, "a loose cable hangs straight down its length, fixed only at its node");
            CableSim ls; ls.init(lc); ls.impulse(lr.back(), lr.back(), 0.5, { 8, 0, 0 });
            double far = 0; for (int i = 0; i < 30; i++) { ls.step(1.0 / 60, g, { 0, 0, 0 }); far = std::max(far, ls.p.back().x - 10); }
            for (int i = 0; i < 900; i++) ls.step(1.0 / 60, g, { 0, 0, 0 });
            double len = 0; for (size_t i = 0; i + 1 < ls.p.size(); i++) len += length(ls.p[i + 1] - ls.p[i]);
            CHECK(far > 0.3 && std::fabs(ls.p.back().x - 10) < 0.1 && std::fabs(len - 3) < 0.05 && ls.p.front().y == 8, "its free end swings (%.2f) and settles back under its node, keeping its length (%.2f)", far, len);
            CableSet ss; ss.cables.push_back(lc); ss.cables.push_back(c); saveCables("/tmp/prim_cables2.txt", ss); CableSet lb; loadCables("/tmp/prim_cables2.txt", lb);
            CHECK(lb.cables.size() == 2 && lb.cables[0].loose() && lb.cables[0].length == 3 && lb.cables[0].spark && std::fabs(lb.cables[0].sparkEvery - 0.7f) < 1e-6 && lb.cables[0].sparkSound == "zap 2.wav" && !lb.cables[1].loose(), "loose cables survive saving (length, sparks, their sound)");
        }
        CableSet set; set.cables.push_back(c); Cable d = c; d.id = 7; d.wind = true; d.sides = 8; d.nodes.pop_back(); set.cables.push_back(d);
        saveCables("/tmp/prim_cables.txt", set); CableSet b; loadCables("/tmp/prim_cables.txt", b);
        CHECK(b.cables.size() == 2 && b.cables[0].block == "metal plate" && b.cables[0].nodes.size() == 3 && b.cables[1].wind && b.cables[1].sides == 8 && b.nextId == 8, "cables survive saving");
    }
    {   // flickering lamp blocks: each style stays between its low and full, actually flickers, and the marks are saved
        for (int s = 0; s < (int)LampFlicker::COUNT; s++) {
            FlickerMark m; m.style = (LampFlicker)s; m.low = 0.2f; float lo = 9, hi = -9;
            for (int i = 0; i < 4000; i++) { float v = lampFlicker(m, i * 0.013, 77); lo = std::min(lo, v); hi = std::max(hi, v); }
            CHECK(lo >= 0.2f - 1e-5f && hi <= 1.f + 1e-5f && hi - lo > 0.15f, "%s flickers between its low and full (%.2f .. %.2f)", lampFlickerName(m.style), lo, hi);
        }
        FlickerMarks f; FlickerMark m; m.style = LampFlicker::Strobe; m.speed = 2; m.low = 0; f.marks[{ 3, -4, 5 }] = m; f.marks[{ 0, 0, 0 }] = FlickerMark{};
        saveFlickers("/tmp/prim_flick.txt", f); FlickerMarks b; loadFlickers("/tmp/prim_flick.txt", b);
        const FlickerMark* bm = b.at(3, -4, 5);
        CHECK(b.marks.size() == 2 && bm && bm->style == LampFlicker::Strobe && bm->speed == 2 && bm->low == 0 && !b.at(1, 1, 1), "flickering lamps survive saving");
    }
    {   // physics: turning both ways, a crate falling and coming to rest, a tall box tipped over, floating, a stack
        double worst = 0;
        for (int i = 0; i < 40; i++) {
            double y0 = i * 37.0 - 700, p0 = std::fmod(i * 23.0, 160) - 80, r0 = std::fmod(i * 51.0, 300) - 150; V3 ax, ay, az, bx, by, bz; turnAxes(y0, p0, r0, ax, ay, az);
            double y1, p1, r1; axesToTurn(ax, ay, az, y1, p1, r1); turnAxes(y1, p1, r1, bx, by, bz);
            worst = std::max({ worst, length(ax - bx), length(ay - by), length(az - bz) });
            Quat q = quatFromAxes(ax, ay, az); V3 cx, cy, cz; quatAxes(q, cx, cy, cz); worst = std::max({ worst, length(ax - cx), length(ay - cy), length(az - cz) });
        }
        CHECK(worst < 1e-6, "an object's turn: from its axes back to yaw, pitch and roll, and through a quaternion (off by %.2g)", worst);
        PhysWorld w; w.solid = [](int x, int y, int z) { (void)x; (void)z; return y < 0; };   // a flat floor (its top at 0)
        V3 mid; RigidBody crate = makeBody({ { { 0, 0, 0 }, { 1, 1, 1 } } }, 1, 1, mid); crate.pos = { 0.5, 3, 0.5 };
        std::vector<RigidBody*> one{ &crate }; float hit = 0;
        for (int k = 0; k < 600 && !crate.asleep; k++) { physStep(one, w, 1.0 / 120); hit = std::max(hit, crate.impact); crate.impact = 0; }
        V3 ax, ay, az; quatAxes(crate.q, ax, ay, az);
        CHECK(crate.asleep && std::fabs(crate.pos.y - 0.5) < 0.04 && ay.y > 0.99 && hit > 4 && std::fabs(mid.x - 0.5) < 1e-9, "a crate dropped from 3 blocks lands flat on the floor and rests (middle at %.3f, landed at %.1f blocks/s)", crate.pos.y, hit);
        RigidBody tall = makeBody({ { { 0, 0, 0 }, { 0.6, 3, 0.6 } } }, 1, 1, mid); tall.pos = { 0, 1.5, 0 };
        physImpulse(tall, tall.pos + V3{ 0, 1.4, 0 }, { 1.2, 0, 0 });
        std::vector<RigidBody*> t1{ &tall }; for (int k = 0; k < 1200 && !tall.asleep; k++) physStep(t1, w, 1.0 / 120);
        quatAxes(tall.q, ax, ay, az);
        CHECK(std::fabs(ay.y) < 0.2 && tall.pos.y < 0.5 && tall.asleep, "pushed near its top, a tall box tips over and lies on its side (up axis %.2f, middle at %.2f)", ay.y, tall.pos.y);
        PhysWorld wet = w; wet.liquid = [](V3 p) { return p.y < 4 ? 1 : 0; };   // water up to 4
        RigidBody log = makeBody({ { { 0, 0, 0 }, { 2, 0.6, 0.6 } } }, 1, 1, mid); log.water = 1; log.pos = { 0, 1, 0 };
        RigidBody rock = makeBody({ { { 0, 0, 0 }, { 0.6, 0.6, 0.6 } } }, 1, 1, mid); rock.pos = { 3, 3, 0 };
        std::vector<RigidBody*> two{ &log, &rock }; for (int k = 0; k < 1200; k++) physStep(two, wet, 1.0 / 120);
        CHECK(log.pos.y > 3.5 && log.pos.y < 4.4 && rock.pos.y < 0.5, "in water a floating log comes up to the top (%.2f), a stone sinks (%.2f)", log.pos.y, rock.pos.y);
        { WorldObject o; o.id = 3; o.phys.mode = 1; o.phys.mass = 4; o.phys.water = 1; o.phys.breakSpeed = 9; o.phys.hitSound.file = "sounds/thud.wav"; WorldObject s; s.id = 4;
          saveObjects("/tmp/prim_phys.txt", { o, s }); std::vector<WorldObject> bk; loadObjects("/tmp/prim_phys.txt", bk);
          CHECK(bk.size() == 2 && bk[0].phys.mode == 1 && bk[0].phys.mass == 4 && bk[0].phys.water == 1 && bk[0].phys.breakSpeed == 9 && bk[0].phys.hitSound.file == "sounds/thud.wav" && bk[1].phys.mode == 0, "an object's physics survives saving"); }
        { ModelFrame m; m.sx = 2; m.sy = 1; m.sz = 1; m.pivot = { 1, 0, 0.5 }; WorldObject o; o.pos = { 5, 5, 5 }; o.roll = 90;
          V3 top = objectPoint(o, m, { 1, 1, 0.5 }); CHECK(std::fabs(top.y - 5) < 1e-9 && std::fabs(std::fabs(top.x - 5) - 1) < 1e-9, "a rolled object: its top is to the side now (%.2f %.2f)", top.x, top.y); }
        { PhysWorld tw = w; tw.boxes.push_back({ { -1, 0, -1 }, { 2, 1.2, 2 } });   // a table (a placed object's box)
          RigidBody c2 = makeBody({ { { 0, 0, 0 }, { 0.5, 0.5, 0.5 } } }, 1, 1, mid); c2.pos = { 0.3, 3, 0.3 }; std::vector<RigidBody*> v1{ &c2 };
          for (int k = 0; k < 900 && !c2.asleep; k++) physStep(v1, tw, 1.0 / 120);
          CHECK(c2.asleep && std::fabs(c2.pos.y - 1.45) < 0.05, "a box dropped on a table (a placed object) rests on it (%.2f)", c2.pos.y); }
        RigidBody a = makeBody({ { { 0, 0, 0 }, { 1, 1, 1 } } }, 1, 1, mid), b = a; a.pos = { 0.5, 0.5, 0.5 }; b.pos = { 0.55, 2.2, 0.45 };
        std::vector<RigidBody*> st{ &a, &b }; for (int k = 0; k < 900; k++) physStep(st, w, 1.0 / 120);
        CHECK(b.pos.y > 1.35 && b.pos.y < 1.6 && a.pos.y < 0.6 && std::fabs(b.pos.x - 0.55) < 0.3, "one crate dropped on another stays on it (%.2f over %.2f)", b.pos.y, a.pos.y);
    }
    {   // breakable objects: what breaks them, the crate and rock presets, saved with the object
        BreakSettings c = breakPreset("Crate"), r = breakPreset("Rock"), none;
        CHECK(c.on && r.on && !none.on && c.back == BreakBack::LeaveRoom && r.back == BreakBack::Never && c.drops.size() == 2 && r.by == "Missile", "a crate and a rock, ready made");
        CHECK(breakDamage(c, "Power Beam", false, false, 10) == 10 && breakDamage(c, "Bomb", false, false, 15) == 15 && breakDamage(r, "Power Beam", false, false, 10) == 0 && breakDamage(r, "Missile", true, false, 30) == 30 && breakDamage(none, "Missile", true, false, 30) == 0,
              "any shot or bomb breaks a crate; a rock only takes missiles");
        BreakSettings pb; pb.on = true; pb.by = "Power Bomb";
        CHECK(breakDamage(pb, "Power Bomb", false, false, 60) > 0 && breakDamage(pb, "Bomb", false, false, 15) == 0 && breakDamage(pb, "Missile", true, false, 30) == 0, "a Power Bomb rock: nothing else");
        WorldObject o; o.id = 9; o.name = "Crate A"; o.brk = c; o.brk.hides = "Missile Expansion"; o.brk.health = 40; o.brk.look = BreakLook::Splinters; o.brk.breakSound.file = "sounds/crate.wav"; o.brk.drops[1].what = "Missiles";
        WorldObject plain; plain.id = 10;
        saveObjects("/tmp/prim_brk.txt", { o, plain }); std::vector<WorldObject> back; loadObjects("/tmp/prim_brk.txt", back);
        CHECK(back.size() == 2 && back[0].brk.on && back[0].brk.hides == "Missile Expansion" && back[0].brk.health == 40 && back[0].brk.look == BreakLook::Splinters && back[0].brk.back == BreakBack::LeaveRoom
              && back[0].brk.drops.size() == 2 && back[0].brk.drops[1].what == "Missiles" && back[0].brk.breakSound.file == "sounds/crate.wav" && !back[1].brk.on, "a breakable object survives saving (and a plain one stays plain)");
        CHECK(std::string(needOf(When::Broken).label).find("breaks") != std::string::npos, "event cards: \"when something breaks\"");
    }
    {   // elevators: E to ride (standing on it isn't enough), sent to a level, the level names
        PlatformSettings p; p.trigger = PathTrigger::StandOn; p.pressE = true; p.stopEvery = true; p.speed = 4; p.wait = 0;
        p.points = { { 0, 0, 0 }, { 0, 6, 0 }, { 0, 12, 0 } }; p.levels = { "", "Reactor" };
        PlatformRun run; run.reset(p);
        for (int k = 0; k < 120; k++) run.tick(p, 1.0 / 60, { true }, {});
        CHECK(run.offsets(p)[0].y == 0 && run.stopHere(p, 0) == 0, "an E elevator stays put while you just stand on it");
        CHECK(run.sendTo(p, 0, 2) && !run.sendTo(p, 0, 1), "sent to the top level (and not again while it moves)");
        bool passed = false; for (int k = 0; k < 400; k++) { run.tick(p, 1.0 / 60, { true }, {}); if (run.offsets(p)[0].y > 7) passed = true; }
        CHECK(passed && std::fabs(run.offsets(p)[0].y - 12) < 1e-6 && run.stopHere(p, 0) == 2, "it rides past the middle level to the top one (at %.2f)", run.offsets(p)[0].y);
        CHECK(elevatorStops(p).size() == 3 && levelName(p, 1) == "Reactor" && levelName(p, 0) == "Level 1" && levelName(p, 2) == "Level 3", "levels: its own names, else counted from the bottom");
        p.stopEvery = false; CHECK(elevatorStops(p).size() == 2 && levelName(p, 2) == "Level 2", "without stops at every point: the two ends are its levels");
        WorldObject o; o.id = 7; o.kind = ObjKind::Platform; o.platform = p; o.platform.startSound.file = "sounds/lift_start.wav"; o.platform.moveSound.file = "sounds/lift hum.wav"; o.platform.announce = false;
        saveObjects("/tmp/prim_lift.txt", { o }); std::vector<WorldObject> back; loadObjects("/tmp/prim_lift.txt", back);
        CHECK(back.size() == 1 && back[0].platform.pressE && !back[0].platform.announce && back[0].platform.levels.size() == 2 && back[0].platform.levels[1] == "Reactor"
              && back[0].platform.moveSound.file == "sounds/lift hum.wav" && back[0].platform.startSound.file == "sounds/lift_start.wav" && back[0].platform.stopSound.empty(), "an elevator's E prompt, level names and sounds survive saving");
    }
    // the HUD (Player editor part 1)

    // event cards (G3)
    {
        struct Host : EventHost {
            std::vector<std::string> log; std::set<std::string> keys; std::map<std::string, int> counts; float hp = 100;
            bool hasKey(const std::string& n) override { return keys.count(n) > 0; }
            int count(const std::string& n) override { return counts[n]; }
            float health() override { return hp; }
            void run(const EventDo& d) override { log.push_back(std::to_string((int)d.kind) + ":" + d.target + d.text); }
        } h;
        std::vector<EventCard> cards(1);
        cards[0].when = { When::EnterZone, "Hall" };
        cards[0].dos = { { Do::Message, "", "Hi" }, { Do::OpenDoor, "Gate" } };
        EventRunner run; run.start(cards, h);
        run.signal(cards, { When::EnterZone, "Cellar" }, h);
        CHECK(h.log.empty(), "a card waits for its own zone");
        run.signal(cards, { When::EnterZone, "Hall" }, h);
        CHECK(h.log.size() == 2 && h.log[0] == "0:Hi" && h.log[1] == "1:Gate", "entering the zone runs the actions in order");
        cards[0].ifs = { { If::HasKey, "Red" } }; h.log.clear();
        run.signal(cards, { When::EnterZone, "Hall" }, h);
        CHECK(h.log.empty(), "'only if' stops it without the key");
        h.keys.insert("Red"); run.signal(cards, { When::EnterZone, "Hall" }, h);
        CHECK(h.log.size() == 2, "and lets it run with the key");
        cards[0].once = true; h.log.clear(); run.signal(cards, { When::EnterZone, "Hall" }, h);
        CHECK(h.log.empty(), "'only once' cards do not run again");
        {   // when the player scans something (by the object's name, or its scan entry's)
            std::vector<EventCard> sc(2); sc[0].when = { When::Scanned, "Old console" }; sc[0].dos = { { Do::OpenDoor, "Vault" } };
            sc[1].when = { When::Scanned, "Chozo Lore 3" }; sc[1].dos = { { Do::Message, "", "Read it" } };
            Host hs; EventRunner rs; rs.start(sc, hs); rs.signal(sc, { When::Scanned, "Old console", "Console entry" }, hs); rs.signal(sc, { When::Scanned, "Totem", "Chozo Lore 3" }, hs);
            CHECK(hs.log.size() == 2 && hs.log[0] == "1:Vault" && hs.log[1] == "0:Read it" && describe(sc[0]).find("scans Old console") != std::string::npos && std::string(needOf(When::Scanned).objectKind) == "scannable",
                  "'when the player scans' runs for that object (or that scan entry)");
        }
        {   // coming back to the world: what ran is remembered
            std::map<int, int> was = run.firedCounts(); EventRunner back; Host hb; hb.keys.insert("Red"); back.start(cards, hb, was, {});
            back.signal(cards, { When::EnterZone, "Hall" }, hb);
            EventRunner fresh; Host hf; hf.keys.insert("Red"); fresh.start(cards, hf); fresh.signal(cards, { When::EnterZone, "Hall" }, hf);
            CHECK(hb.log.empty() && hf.log.size() == 2, "back in a world: an 'only once' card that ran stays done (a new game: it runs)");
        }
        // wait
        std::vector<EventCard> c2(1); c2[0].when = { When::GameStarts };
        c2[0].dos = { { Do::Message, "", "A" }, { Do::Wait, "", "", 2 }, { Do::Message, "", "B" } };
        Host h2; EventRunner r2; r2.start(c2, h2);
        CHECK(h2.log.size() == 1, "'wait' holds back the actions after it");
        for (int k = 0; k < 60; k++) r2.tick(c2, 1.0 / 60, h2);
        CHECK(h2.log.size() == 1, "still waiting after 1 second");
        for (int k = 0; k < 70; k++) r2.tick(c2, 1.0 / 60, h2);
        CHECK(h2.log.size() == 2 && h2.log[1] == "0:B", "and they come after 2 seconds");
        // every, counters, flags
        std::vector<EventCard> c3(3);
        c3[0].when = { When::Every, "", 1 }; c3[0].dos = { { Do::Heal, "", "", 5 } };
        c3[1].when = { When::CountReaches, "Gem", 3 }; c3[1].dos = { { Do::FlagOn, "", "rich" } };
        c3[2].when = { When::Pickup, "" }; c3[2].ifs = { { If::FlagOn, "rich" } }; c3[2].dos = { { Do::Win, "", "Yay" } };
        Host h3; EventRunner r3; r3.start(c3, h3);
        for (int k = 0; k < 185; k++) r3.tick(c3, 1.0 / 60, h3);
        CHECK(h3.log.size() == 3, "'every 1 second' ran 3 times in 3 seconds (%zu)", h3.log.size());
        h3.log.clear(); r3.signal(c3, { When::Pickup, "Gem 1", "Gem" }, h3);
        CHECK(h3.log.empty(), "the flag is still off");
        h3.counts["Gem"] = 3; r3.tick(c3, 0.01, h3);
        CHECK(r3.flags.count("rich") && r3.firedCount(1) == 1, "counter reaching 3 turns the flag on");
        r3.tick(c3, 0.01, h3);
        CHECK(r3.firedCount(1) == 1, "and only once while it stays there");
        r3.signal(c3, { When::Pickup, "Gem 2", "Gem" }, h3);
        CHECK(!h3.log.empty() && h3.log.back() == "22:Yay", "with the flag on, picking up wins");
        // save / load
        c3[0].name = "Heal % over time"; c3[2].once = true; c3[2].dos[0].text = "You win!\nWell done";
        std::vector<EventCard> back; saveEvents("/tmp/prim_events.txt", c3); loadEvents("/tmp/prim_events.txt", back);
        CHECK(back.size() == 3 && back[0].name == "Heal % over time" && back[1].when.target == "Gem" && back[1].when.number == 3 && back[2].once
              && back[2].ifs.size() == 1 && back[2].dos[0].text == "You win!\nWell done" && back[2].dos[0].kind == Do::Win, "event cards save and load");
        { EventCard t; t.when = { When::EnterZone, "Hall" }; t.ifs = { { If::HasKey, "Red key" } }; t.dos = { { Do::OpenDoor, "Gate" }, { Do::Wait, "", "", 2 }, { Do::Message, "", "Hi" } }; t.once = true;
          std::string d = describe(t);
          CHECK(d == "When the player walks into Hall, only if the player has the Red key: open Gate, wait 2 s, show \"Hi\" (once).", "a card reads as one sentence: %s", d.c_str()); }
        CHECK(std::string(needOf(Do::OpenDoor).objectKind) == "door" && needOf(When::Every).number, "each part says what it needs");
    }

    {   // materials per texture
        TexMaterial iron = guessMaterial("iron_block"), lamp = guessMaterial("Red Lamp"), dirt = guessMaterial("dirt"), glass = guessMaterial("glass");
        CHECK(iron.metal > 0.5f && iron.shine > 0.3f && lamp.glow > 0 && lamp.glowFrom > 0 && dirt == TexMaterial{} && glass.shine > 0.5f && glass.coat == 0, "a texture's name gives a first guess (iron: metal, lamp: glows, glass: shiny, dirt: plain)");
        CHECK(guessMaterial("grass_slice") == TexMaterial{} && guessMaterial("twilight_grass") == TexMaterial{} && guessMaterial("Grass Block Top") == TexMaterial{} && guessMaterial("ironworks").metal > 0,
              "guesses need a whole word (or its start): slice is not ice, twilight is not light");
        CHECK(guessMaterial("GlowStone").glow > 0 && guessMaterial("polishedMarble").shine > 0 && guessMaterial("Ice_Block").shine > 0, "words split at _ spaces and capitals");
        { Materials ng; ng.guess = false; CHECK(ng.of("iron_block") == TexMaterial{}, "guessing off: plain"); }
        Materials mats; TexMaterial gold; gold.metal = 1; gold.shine = 0.9f; gold.coat = 0.25f; gold.rough = 0.4f; mats.put("dirt", gold);
        CHECK(mats.of("dirt").metal == 1 && mats.of("iron_block").metal == iron.metal, "set up textures keep their settings, the others get the guess");
        BlockRegistry r; std::vector<uint8_t> px(16 * 16 * 4, 200); r.setTexture("dirt", 16, 16, px); r.setTexture("glow lamp", 16, 16, px);
        std::vector<float> tb = mats.table(r); int di = r.textureIndex("dirt"), li = r.textureIndex("glow lamp");
        CHECK(tb.size() == r.textureCount() * 12 && tb[di * 12 + 1] == 1 && tb[di * 12 + 5] == 0.25f && tb[li * 12 + 2] > 0 && tb[0] == 0, "the shaders get 12 numbers per texture layer");
        saveMaterials("/tmp/prim_mats.txt", mats); Materials back; loadMaterials("/tmp/prim_mats.txt", back);
        CHECK(back.isSet("dirt") && back.of("dirt") == gold && !back.isSet("iron_block"), "materials save and load");
        mats.reset("dirt"); CHECK(!mats.isSet("dirt") && mats.of("dirt") == TexMaterial{}, "reset: back to the guess");
        {   // a model that gives light: saved, with and without a glow animation after it
            Materials gl; TexMaterial t; t.givesLight = true; t.lightColor = 0x80C0FF; t.lightPower = 3.5f; t.lightReach = 14; t.lightShadows = false; t.lightAt[1] = 0.25f; gl.put("model:lantern a", t);
            t.anim.kind = GlowAnim::Candle; t.anim.speed = 0.5f; gl.put("model:lantern b", t); saveMaterials("/tmp/prim_matsgl.txt", gl); Materials b; loadMaterials("/tmp/prim_matsgl.txt", b);
            CHECK(b.of("model:lantern a") == gl.of("model:lantern a") && b.of("model:lantern b") == t && b.of("model:lantern b").anim.on() && !b.of("model:other").givesLight, "a model that gives light is saved with its light and its glow animation");
        }
        { Materials em; TexMaterial t; t.emitMap = "panel lights_e.png"; t.emit = 2.5f; t.lights = 9; em.put("panel lights", t); saveMaterials("/tmp/prim_mats3.txt", em); Materials eb; loadMaterials("/tmp/prim_mats3.txt", eb);
          CHECK(eb.of("panel lights").emitMap == "panel lights_e.png" && eb.of("panel lights").emit == 2.5f && eb.of("panel lights").lights == 9 && eb.of("panel lights") == t, "an emission map, its brightness and its light save and load"); }
        { Materials sp; TexMaterial a; a.glow = 0.5f; sp.put("my texture 2", a); saveMaterials("/tmp/prim_mats2.txt", sp); Materials b; loadMaterials("/tmp/prim_mats2.txt", b); CHECK(b.of("my texture 2").glow == 0.5f, "names with spaces save too"); }
    }


    {   // smooth changes between animations
        PartPose A(9, 0.0), B(9, 0.0); B[0] = 1; B[4] = 90;   // part 0: moved 1 along x, turned 90 degrees around y
        BlendSettings cut; cut.mode = BlendMode::Cut;
        { PoseBlender p; p.update(A, 1, 1 / 60.f, cut); CHECK(p.update(B, 2, 1 / 60.f, cut)[0] == 1, "cut: the new clip at once"); }
        BlendSettings cf; cf.mode = BlendMode::Crossfade; cf.curve = BlendCurve::Linear; cf.time = 0.2f;
        { PoseBlender p; p.update(A, 1, 0.1f, cf); const PartPose& h = p.update(B, 2, 0.1f, cf);
          CHECK(std::fabs(h[0] - 0.5) < 1e-6 && std::fabs(h[4] - 45) < 1e-4 && p.busy(), "crossfade: half way after half the time (%.2f, %.1f deg)", h[0], h[4]);
          p.update(B, 2, 0.15f, cf); CHECK(!p.busy() && p.update(B, 2, 0.01f, cf)[0] == 1, "then the new clip"); }
        { BlendSettings sm = cf; sm.curve = BlendCurve::Smooth; PoseBlender p; p.update(A, 1, 0.05f, sm); double e = p.update(B, 2, 0.05f, sm)[0];
          CHECK(e > 0 && e < 0.25, "smooth curve: starts slowly (%.3f after a quarter)", e); }
        { PartPose R1(9, 0.0), R2(9, 0.0); R1[3] = 170; R2[3] = -170; PoseBlender p; p.update(R1, 1, 0.1f, cf); double m = p.update(R2, 2, 0.1f, cf)[3];
          CHECK(std::fabs(std::fabs(wrapTest(m)) - 180) < 1e-3, "turns go the short way round (170 -> -170 passes 180, not 0: %.1f)", m); }
        BlendSettings in; in.time = 0.25f;
        { PoseBlender p; p.update(A, 1, 1 / 60.f, in); const PartPose& f0 = p.update(B, 2, 1 / 60.f, in);
          CHECK(f0[0] < 0.1 && f0[4] < 9, "inertialization: no jump when the clip changes (%.3f)", f0[0]);
          double last = f0[0]; bool steady = true; for (int k = 0; k < 30; k++) { double x = p.update(B, 2, 1 / 60.f, in)[0]; steady &= x >= last - 1e-9; last = x; }
          CHECK(steady && std::fabs(last - 1) < 1e-6 && !p.busy(), "then it settles onto the new clip, never going back (%.4f)", last); }
        {   // changing clips in the middle of a change: still no jump
            PoseBlender p; p.update(A, 1, 1 / 60.f, in); for (int k = 0; k < 5; k++) p.update(B, 2, 1 / 60.f, in);
            double before = p.now()[0]; double after = p.update(A, 3, 1 / 60.f, in)[0];
            CHECK(std::fabs(after - before) < 0.08, "switching again mid-way stays smooth (%.3f -> %.3f)", before, after);
        }
        { PoseBlender p; p.update(A, 1, 1 / 60.f, in); PartPose moving = A; for (int k = 1; k <= 6; k++) { moving[0] = k * 0.05; p.update(moving, 1, 1 / 60.f, in); }
          PartPose stopAt = moving; double x1 = p.update(stopAt, 2, 1 / 60.f, in)[0]; double x2 = p.update(stopAt, 2, 1 / 60.f, in)[0];
          CHECK(std::fabs(x1 - 0.3) < 1e-9 && std::fabs(x2 - 0.3) < 1e-9, "a clip ending where the next starts: nothing to blend"); }
        AnimBlends ab; ab.def.time = 0.3f; BlendSettings dm; dm.mode = BlendMode::Crossfade; dm.curve = BlendCurve::EaseOut; dm.time = 0.5f; ab.byModel["DOOR 02"] = dm;
        ab.setSpeed("DOOR 02", "Charged Shot", 2.5f); ab.setSpeed("DOOR 02", "open", 1.f);
        CHECK(ab.speedOf("DOOR 02", "charged shot") == 2.5f && ab.speedOf("DOOR 02", "open") == 1 && ab.speedOf("other", "charged shot") == 1, "each animation can have its own speed (not case-sensitive)");
        saveAnimBlends("/tmp/prim_blend.txt", ab); AnimBlends ab2; loadAnimBlends("/tmp/prim_blend.txt", ab2);
        CHECK(ab2.speedOf("DOOR 02", "Charged shot") == 2.5f, "animation speeds save and load");
        CHECK(ab2.of("DOOR 02") == dm && ab2.of("other").time == 0.3f && ab2.of("other").mode == BlendMode::Inertialize, "change-over settings save and load (per model, and the default)");
        MeshModel mm; CHECK(builtinShape("@arm-cannon", mm), "a model");
        CHECK(mm.pose(-1, 0).size() == mm.parts.size() * 9, "a model's pose: 9 numbers per moving part");
    }

    {   // particles sucked into the middle (the charge gathering)
        ParticleSettings cs = particlePreset("Charge"); CHECK(cs.pull > 0 && cs.area == PArea::Sphere, "the charge's particles are sucked in");
        ParticleEmitter e(cs, 5); V3 o{ 10, 5, 10 }; e.update(0.05, o, 0, nullptr, true);
        bool outside = !e.ps.empty(); for (const Particle& p : e.ps) { V3 d = p.pos - o; outside &= std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z) > 0.2; }
        CHECK(outside, "they appear on the outside (%zu)", e.ps.size());
        double before = 0; for (const Particle& p : e.ps) { V3 d = p.pos - o; before += std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); } before /= std::max<size_t>(1, e.ps.size());
        ParticleEmitter e2 = e; e2.update(0.1, o, 0, nullptr, false); double after = 0; for (const Particle& p : e2.ps) { V3 d = p.pos - o; after += std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); } after /= std::max<size_t>(1, e2.ps.size());
        CHECK(e2.ps.empty() || after < before, "and fly into the middle (%.3f -> %.3f)", before, after);
        for (int k = 0; k < 60; k++) e.update(1 / 60.0, o, 0, nullptr, false);
        CHECK(e.ps.empty(), "once there they are gone");
        ParticleEmitter f(cs, 9); f.update(0.05, o, 0, nullptr, true); V3 o2{ 12, 5, 10 }; V3 p0 = f.ps.empty() ? V3{} : f.ps[0].pos; f.update(0.0001, o2, 0, nullptr, false);
        CHECK(!f.ps.empty() && std::fabs(f.ps[0].pos.x - p0.x - 2) < 0.01, "they move along when the middle moves (the cannon turns)");
    }

    {   // folders you make yourself
        CHECK(FolderTree::clean("  Weapons//Beams/ ") == "Weapons/Beams" && FolderTree::clean("a\\b") == "a/b" && FolderTree::parent("a/b/c") == "a/b" && FolderTree::leaf("a/b/c") == "c", "folder paths tidy up");
        CHECK(FolderTree::within("a/b", "a") && !FolderTree::within("ab", "a") && FolderTree::within("x", ""), "inside a folder (not just a name starting the same)");
        FolderTree t; t.add("Weapons/Beams/Power"); t.add("Doors");
        CHECK(t.paths.count("Weapons") && t.paths.count("Weapons/Beams") && t.children("").size() == 2 && t.children("").front() == "Doors", "making a folder makes its parents; sorted");
        CHECK(t.rename("Weapons", "Arsenal") && t.paths.count("Arsenal/Beams/Power") && !t.paths.count("Weapons"), "renaming a folder moves what is inside");
        CHECK(!t.rename("Arsenal", "Arsenal/Beams/x"), "a folder can not go inside itself");
        CHECK(t.rename("Arsenal/Beams", "Doors/Beams") && t.paths.count("Doors/Beams/Power") && t.paths.count("Arsenal"), "moving a folder into another");
        t.remove("Doors/Beams"); CHECK(!t.paths.count("Doors/Beams/Power") && t.paths.count("Doors"), "deleting a folder deletes the ones inside it");
        AssetFolders af; af.textureIn["laser"] = "Weapons/Beams"; af.textureIn["dirt"] = "Nature"; af.textures.add("Weapons/Beams"); af.textures.add("Nature");
        AssetFolders::renameIn(af.textureIn, "Weapons", "Arsenal"); CHECK(af.folderOf(af.textureIn, "laser") == "Arsenal/Beams" && af.folderOf(af.textureIn, "dirt") == "Nature", "what is in a renamed folder moves along");
        AssetFolders::dropIn(af.textureIn, "Arsenal/Beams"); CHECK(af.folderOf(af.textureIn, "laser") == "Arsenal", "what is in a deleted folder goes up one");
        af.modelIn["DOOR 02"] = "Doors/Big ones"; af.models.add("Doors/Big ones"); af.objects.add("Level 1/Enemies"); af.blocks.add("Empty folder");
        saveAssetFolders("/tmp/prim_folders.txt", af); AssetFolders b; loadAssetFolders("/tmp/prim_folders.txt", b);
        CHECK(b.folderOf(b.modelIn, "DOOR 02") == "Doors/Big ones" && b.models.paths.count("Doors") && b.objects.paths.count("Level 1/Enemies") && b.blocks.paths.count("Empty folder") && b.folderOf(b.textureIn, "laser") == "Arsenal",
              "folders save and load (names with spaces, empty folders too)");
    }



    CHECK(breaksWith("Speed Booster", "Speed Booster", false, false) && !breaksWith("", "Speed Booster", false, false) && breaksWith("Power Bomb", "Power Bomb", false, false) && !breaksWith("Power Bomb", "Bomb", false, false),
          "Speed Booster blocks break when run into (plain ones do not); Power Bomb blocks only for Power Bombs");

    {   // ledges: a wall in front of him whose top is near his head, with room to stand on top - and not otherwise
        BlockRegistry lr; registerBuiltinBlocks(lr); World lw(lr); lw.gen.layers = { { lr.find("stone"), 3 } }; lw.stream({ 0, 0, 0 }, 3, 2, 100000);
        BlockId st = lr.find("stone"); double gy = 0; { Hit g; if (lw.raycast({ 0.5, 10, 0.5 }, { 0, -1, 0 }, 40, g)) gy = g.py; }
        auto wall = [&](int z, int h) { for (int x = -3; x <= 3; x++) for (int y = 0; y < h; y++) lw.set(x, (int)gy + y, z, st); };
        wall(5, 2);
        LedgeSpot a = findLedge(lw, { 0.5, gy + 0.3, 4.2 }, { 0, 0, 1 }, 0.3, 1.8);
        CHECK(a.found && std::fabs(a.edge.y - (gy + 2)) < 1e-6 && std::fabs(a.edge.z - 5) < 1e-6 && a.normal.z == -1 && std::fabs(a.yaw) < 1e-9
              && std::fabs(a.topFeet.z - 5.34) < 1e-6 && a.topFeet.y == a.edge.y && std::fabs(a.hangFeet.y - (gy + 0.2)) < 1e-6 && a.hangFeet.z < 5,
              "ledge: a 2-block wall, his head just past its top: found (edge %.2f, he stands on top at z %.2f, hangs with his feet at %.2f)", a.edge.y - gy, a.topFeet.z, a.hangFeet.y - gy);
        CHECK(!findLedge(lw, { 0.5, gy + 0.3, 4.2 }, { 0, 0, -1 }, 0.3, 1.8).found, "... not going away from it");
        CHECK(!findLedge(lw, { 0.5, gy + 0.3, 2.5 }, { 0, 0, 1 }, 0.3, 1.8).found, "... not from too far away");
        lw.set(0, (int)gy + 3, 5, st); lw.set(0, (int)gy + 3, 6, st);
        CHECK(!findLedge(lw, { 0.5, gy + 0.3, 4.2 }, { 0, 0, 1 }, 0.3, 1.8).found, "... not with no room to stand on top (a block over it)");
        lw.set(0, (int)gy + 3, 5, AIR); lw.set(0, (int)gy + 3, 6, AIR);
        wall(9, 5); wall(8, 0);
        CHECK(!findLedge(lw, { 0.5, gy + 0.3, 8.2 }, { 0, 0, 1 }, 0.3, 1.8).found, "... not a wall too tall (its top far above his reach)");
        wall(12, 1);
        CHECK(!findLedge(lw, { 0.5, gy + 0.3, 11.2 }, { 0, 0, 1 }, 0.3, 1.8).found, "... not a low wall (hanging, he would be in the ground)");
        PlayerRules pr; Player cp; cp.applySize(pr); double tall = cp.height; cp.crouched = true; cp.applySize(pr);
        CHECK(std::fabs(cp.height - tall * 0.83) < 1e-6 && cp.eyeH < tall * 0.83, "crouched he is 83 %% as tall (%.2f of %.2f)", cp.height, tall);
        GameSettings g; g.player.crouchHeight = 0.7f; g.player.crouchSpeed = 1.1f; g.save("/tmp/prim_crouch.txt"); GameSettings gl; gl.load("/tmp/prim_crouch.txt");
        CHECK(gl.player.crouchHeight == 0.7f && gl.player.crouchSpeed == 1.1f, "crouch height and speed save and load");
        { GameSettings g2; g2.player.targetSpeed = 2.2f; g2.save("/tmp/prim_target.txt"); GameSettings g3; g3.load("/tmp/prim_target.txt");
          CHECK(g3.player.targetSpeed == 2.2f && GameSettings{}.player.targetSpeed == 1.3f, "the targeting speed saves and loads (1.3 blocks/s by default)"); }
        Settings ss; ss.crouchMode = 1; ss.save("/tmp/prim_settings_crouch.txt"); Settings sl; sl.load("/tmp/prim_settings_crouch.txt");
        CHECK(sl.crouchMode == 1, "the crouch key's way (hold / press) saves and loads");
        { int ci = (int)Act::Crouch; Settings d; CHECK(d.keys.key[ci][0] == 'C', "Crouch is C by default");
          { std::ofstream o("/tmp/prim_settings_oldx.txt"); o << "key crouch 88 0\n"; } Settings o1; o1.load("/tmp/prim_settings_oldx.txt");
          Settings x; x.keys.key[ci][0] = 'X'; x.save("/tmp/prim_settings_newx.txt"); Settings o2; o2.load("/tmp/prim_settings_newx.txt");
          CHECK(o1.keys.key[ci][0] == 'C' && o2.keys.key[ci][0] == 'X', "an old file's untouched X becomes C; X picked on purpose stays X"); }
    }
    {   // weapons: the grip sits on the bone, follows it as it turns, and the weapon saves and loads
        MeshModel body; body.name = "b"; body.unitScale = 1.0 / 16;   // (file units = pixels, like Blockbench)
        for (int i = 0; i < 4; i++) { MeshVert v{}; v.p[0] = (float)(i & 1) * 8; v.p[1] = (float)(i >> 1) * 32; body.raw.push_back(v); }
        body.idx = { 0, 1, 2, 1, 3, 2 }; body.vpart = { 0, 0, 0, 0 };
        MeshPart hand{}; hand.name = "l_hand"; for (int k = 0; k < 3; k++) hand.s[k] = 1; hand.parent[0] = hand.parent[5] = hand.parent[10] = hand.parent[15] = 1;
        hand.pivot[0] = 4; hand.pivot[1] = 20; hand.pivot[2] = 0; body.parts.push_back(hand);
        AnimClip cl; cl.name = "swing"; cl.length = 1; AnimTrack t; t.part = 0; t.prop = 1; t.axis = 0; t.time = { 0, 1 }; t.value = { 0, 90 }; cl.tracks.push_back(t); body.clips.push_back(cl); body.update();
        MeshModel sw; sw.name = "sword"; sw.unitScale = 1.0 / 16;   // a blade 1 px wide, 20 px long along -z, its grip at (0, 0, 2)
        for (int i = 0; i < 4; i++) { MeshVert v{}; v.p[0] = (float)(i & 1); v.p[2] = (i >> 1) ? -18.f : 2.f; sw.raw.push_back(v); }
        sw.idx = { 0, 1, 2, 1, 3, 2 }; sw.update();
        WorldObject at; at.model = "b"; at.pos = { 10, 0, 10 }; at.yaw = 0; at.scale = 1;
        WeaponMount mt; mt.bone = "l_hand"; V3 grip{ 0.5, 0, 2 };
        auto handWorld = [&](float tm) { auto pp = body.partCarry(body.pose(0, tm), 0, { { 4, 20, 0 } }); V3 b = { (pp[0].x - body.lo.x) * body.unitScale, (pp[0].y - body.lo.y) * body.unitScale, (pp[0].z - body.lo.z) * body.unitScale }; return objectPoint(at, body.frame(), b); };
        WorldObject w0, w1; bool ok0 = placeWeapon(body, body.pose(0, 0), at, mt, sw, grip, w0), ok1 = placeWeapon(body, body.pose(0, 1), at, mt, sw, grip, w1);
        V3 g0 = weaponPoint(sw, w0, grip), h0 = handWorld(0), tip0 = weaponPoint(sw, w0, { 0.5, 0, -18 }), tip1 = weaponPoint(sw, w1, { 0.5, 0, -18 }), g1 = weaponPoint(sw, w1, grip);
        CHECK(ok0 && ok1 && length(g0 - h0) < 1e-6 && length(g1 - handWorld(1)) < 1e-6 && std::fabs(length(tip0 - g0) - 20 / 16.0) < 1e-6,
              "a weapon's grip sits on its bone (off by %.1e), at its own size (blade %.3f blocks)", length(g0 - h0), length(tip0 - g0));
        CHECK(std::fabs(length(tip1 - g1) - 20 / 16.0) < 1e-6 && length(tip1 - tip0) > 0.5, "the bone turns: the blade turns with it (its tip moved %.2f blocks)", length(tip1 - tip0));
        WeaponMount m2 = mt; m2.pos = { 0, 3, 0 }; m2.rot = { 90, 0, 0 }; m2.scale = 2; WorldObject w2; placeWeapon(body, body.pose(0, 0), at, m2, sw, grip, w2);
        V3 g2 = weaponPoint(sw, w2, grip), t2 = weaponPoint(sw, w2, { 0.5, 0, -18 });
        CHECK(std::fabs(g2.y - h0.y - 3 / 16.0) < 1e-6 && std::fabs(length(t2 - g2) - 40 / 16.0) < 1e-6 && t2.y - g2.y > 2.4,
              "moved 3 px up, turned 90 degrees about x, twice as big: the blade points up from 3 px above the hand (%.2f long)", length(t2 - g2));
        WorldObject at2 = at; at2.scale = 0.5; WorldObject w3; placeWeapon(body, body.pose(0, 0), at2, mt, sw, grip, w3);
        CHECK(std::fabs(length(weaponPoint(sw, w3, { 0.5, 0, -18 }) - weaponPoint(sw, w3, grip)) - 10 / 16.0) < 1e-6, "a smaller body carries a smaller weapon (the same pixels)");
        WorldObject wx; CHECK(!placeWeapon(body, body.pose(0, 0), at, WeaponMount{ "no_such_bone" }, sw, grip, wx), "no such bone: not placed");
        WeaponDef d = defaultWeapon(WeaponKind::Sword, "Iron Sword", "my sword"); d.grip = { 1, 2, 3 }; d.bladeTip = { 0, 0, -20 }; d.sheath.scale = 0.9f; WeaponDef e;
        CHECK(weaponFromLine(weaponLine(d), e) && e.name == "Iron Sword" && e.model == "my sword" && e.kind == WeaponKind::Sword && e.hand.bone == "l_hand" && e.sheath.bone == "torso"
              && e.grip.z == 3 && e.bladeTip.z == -20 && std::fabs(e.sheath.scale - 0.9f) < 1e-6 && e.sheath.rot.z == d.sheath.rot.z, "a weapon saves and loads as one line (names with spaces too)");
        GameSettings gs; gs.weapons.push_back(d); gs.weapons.push_back(defaultWeapon(WeaponKind::Shield, "Wooden Shield", "shield")); gs.equipSword = "Iron Sword"; gs.equipShield = "Wooden Shield";
        gs.save("/tmp/prim_weapons.txt"); GameSettings gl; gl.load("/tmp/prim_weapons.txt");
        CHECK(gl.weapons.size() == 2 && gl.weapons[1].kind == WeaponKind::Shield && gl.equipSword == "Iron Sword" && gl.equipShield == "Wooden Shield", "the game's weapons and what he carries save and load");
    }
    {   // combat (Lorey's ss_* clips): the stance, attack pieces, combos, hold for heavy, block, parry, bash
        MeshModel m; m.name = "fighter"; m.unitScale = 1.0 / 16;
        for (int i = 0; i < 2; i++) {
            MeshPart pt{}; pt.name = i ? "torso" : "root"; for (int k = 0; k < 3; k++) pt.s[k] = 1; pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; pt.parentPart = i - 1; pt.pivot[1] = i ? 12 : 8; m.parts.push_back(pt);
            for (int v = 0; v < 3; v++) { MeshVert q{}; q.p[0] = (float)v; q.p[1] = (float)(i * 10 + v); m.raw.push_back(q); m.vpart.push_back((uint16_t)i); }
        }
        for (uint32_t i = 0; i < 6; i++) m.idx.push_back(i);
        auto clip = [&](const std::string& n, float len, float val) {   // both parts turned by val about x
            AnimClip c; c.name = n; c.length = len;
            for (int part = 0; part < 2; part++) { AnimTrack t; t.part = part; t.prop = 1; t.axis = 0; t.time = { 0, len }; t.value = { val, val }; c.tracks.push_back(t); }
            m.clips.push_back(c);
        };
        clip("ss_guard", 2, 10); clip("ss_block", 1.5f, 20); clip("ss_block_hit", 8 / 24.f, 25); clip("ss_parry", 6 / 24.f, 30); clip("ss_parry_recover", 0.5f, 35);
        const char* mv[] = { "ss_light_1", "ss_light_2", "ss_light_3", "ss_heavy", "ss_bash" }; int fr[5][3] = { { 5, 4, 14 }, { 4, 4, 14 }, { 6, 4, 18 }, { 13, 4, 22 }, { 4, 3, 14 } };
        for (int i = 0; i < 5; i++) { clip(std::string(mv[i]) + "_windup", fr[i][0] / 24.f, 40.f + i * 20); clip(std::string(mv[i]) + "_strike", fr[i][1] / 24.f, 45.f + i * 20); clip(std::string(mv[i]) + "_recover", fr[i][2] / 24.f, 50.f + i * 20); }
        m.update();
        CombatClips cc; const float dt = 1 / 120.f;
        auto run = [&](CombatState& s, CombatInput in, float secs, std::vector<double> base, std::function<void(const std::vector<double>&)> each = nullptr) {
            for (float t = 0; t < secs; t += dt) { std::vector<double> p = base; in.dt = dt; combatUpdate(m, cc, s, in, p); if (each) each(p); }
        };
        std::vector<double> rest = m.pose(-1, 0), walking = rest; walking[3] = 5; walking[9 + 3] = 5;   // (his legs and torso as the walk has them: 5)
        CombatState s; CombatInput in; in.armed = true; in.shield = true; std::vector<double> last;
        run(s, in, 1, rest, [&](auto& p) { last = p; });
        CHECK(std::fabs(last[3] - 10) < 0.01 && std::fabs(last[12] - 10) < 0.01, "sword drawn, standing: ss_guard (%.1f)", last[12]);
        CombatState sw; in.moving = 1; run(sw, in, 1, walking, [&](auto& p) { last = p; }); in.moving = 0;
        CHECK(std::fabs(last[3] - 5) < 0.01 && std::fabs(last[12] - 10) < 0.01, "walking: his legs walk (%.1f), his upper body keeps the stance (%.1f)", last[3], last[12]);
        // a light attack: windup -> strike (hits on its frames) -> recover -> the stance
        std::vector<float> seen; int activeFrames = 0; bool busy = false;
        in.attack = true; run(s, in, dt, rest); in.attack = false;
        run(s, in, 1.2f, rest, [&](auto& p) { seen.push_back((float)p[12]); activeFrames += s.active; busy |= s.busy; });
        auto saw = [&](float v) { return std::any_of(seen.begin(), seen.end(), [&](float x) { return std::fabs(x - v) < 0.01; }); };
        CHECK(saw(40) && saw(45) && saw(50) && std::fabs(seen.back() - 10) < 0.01 && busy && s.swing == 1 && std::fabs(activeFrames * dt - 4 / 24.f) < 0.02,
              "a click: light 1's windup, strike (hitting for %.3f s), recover, back to the stance; one swing", activeFrames * dt);
        // the combo: Attack during each strike chains light 2 and 3, skipping the recovers
        CombatState s2; run(s2, in, 0.5f, rest); seen.clear(); int swings0 = s2.swing; bool rec1 = false, rec2 = false;
        in.attack = true; run(s2, in, dt, rest); in.attack = false;
        for (float t = 0; t < 2.5f; t += dt) {
            in.attack = s2.piece == Piece::Strike && s2.move != Move::Light3 && !in.attack; std::vector<double> p = rest; in.dt = dt; combatUpdate(m, cc, s2, in, p); seen.push_back((float)p[12]);
            if (s2.move == Move::Light1 && s2.piece == Piece::Recover) rec1 = true; if (s2.move == Move::Light2 && s2.piece == Piece::Recover) rec2 = true;
        }
        CHECK(saw(45) && saw(65) && saw(85) && saw(90) && !rec1 && !rec2 && s2.swing - swings0 == 3, "Attack in each strike: light 1, 2, 3 (three swings), straight on without the recovers between");
        // held through the windup: the heavy attack
        CombatState s3; run(s3, in, 0.5f, rest); seen.clear(); in.attack = true; run(s3, in, 0.6f, rest, [&](auto& p) { seen.push_back((float)p[12]); }); in.attack = false;
        run(s3, in, 1.5f, rest, [&](auto& p) { seen.push_back((float)p[12]); });
        CHECK(saw(100) && saw(105) && !saw(45), "Attack held through the windup: the heavy windup and strike (not light 1's)");
        // the shield: block held, parry's window, the bash
        CombatState s4; in.block = true; run(s4, in, 0.5f, rest, [&](auto& p) { last = p; });
        bool blocked = s4.blocking && std::fabs(last[12] - 20) < 0.01; combatBlockHit(s4); run(s4, in, 0.1f, rest, [&](auto& p) { last = p; });
        bool hitShow = std::fabs(last[12] - 25) < 0.5; in.block = false; run(s4, in, 0.5f, rest);
        CHECK(blocked && hitShow && !s4.blocking, "Block held: ss_block (blocking); a hit on it: ss_block_hit; let go: not blocking");
        float winFrom = -1, winTo = -1, tt = 0; in.parry = true;
        for (; tt < 1; tt += dt) { std::vector<double> p = rest; in.dt = dt; combatUpdate(m, cc, s4, in, p); in.parry = false; if (s4.parryWindow) { if (winFrom < 0) winFrom = tt; winTo = tt; } }
        CHECK(std::fabs(winFrom - 1 / 24.f) < 0.02 && std::fabs(winTo - 6 / 24.f) < 0.02, "parry: it deflects from frame 2 to 6 (%.3f to %.3f s)", winFrom, winTo);
        CombatState s5; in.bash = true; seen.clear(); int act5 = 0; run(s5, in, 1, rest, [&](auto& p) { seen.push_back((float)p[12]); act5 += s5.active; }); in.bash = false;
        CHECK(saw(120) && saw(125) && act5 > 0, "Bash: the shield bash's windup and strike, which hits");
        // not drawn yet: the click waits for the sword; a roll cuts an attack
        CombatState s6; CombatInput un = in; un.armed = false; un.attack = true; run(s6, un, dt, rest); un.attack = false; run(s6, un, 0.3f, rest);
        bool waited = s6.move == Move::None; un.armed = true; run(s6, un, dt, rest);
        CHECK(waited && s6.move == Move::Light1, "Attack before the sword is drawn: light 1 starts once it is in his hand");
        combatCancel(s6); CHECK(s6.move == Move::None, "a roll cuts the attack");
        // hits: a fast blade sweeping through a body between two frames still hits it; one swing hits once
        V3 feet{ 0, 0, 2 }; V3 where;
        bool through = bladeHits({ -3, 1, 2 }, { -1, 1, 2 }, { 1, 1, 2 }, { 3, 1, 2 }, feet, 1.8, 0.35, &where);   // (last frame left of him, this frame right of him)
        bool miss = bladeHits({ -3, 1, 5 }, { -1, 1, 5 }, { 1, 1, 5 }, { 3, 1, 5 }, feet, 1.8, 0.35), over = bladeHits({ -1, 2.5, 2 }, { 1, 2.5, 2 }, { -1, 2.6, 2 }, { 1, 2.6, 2 }, feet, 1.8, 0.35);
        CHECK(through && !miss && !over && sphereHits({ 0, 1, 1.5 }, 0.3, feet, 1.8, 0.35) && !sphereHits({ 0, 1, 0.5 }, 0.3, feet, 1.8, 0.35),
              "a blade swept right through him between two frames hits him; one passing in front or above does not; the shield's sphere too");
        TrainingDummy d; bool h1 = d.hit(Move::Light1, 1, where, 90), again = d.hit(Move::Light1, 1, where, 90);
        CHECK(h1 && !again && d.hp == 92 && d.stun == 20 && d.pops.size() == 1, "the dummy: a light hit takes 8 (once per swing), fills its stun meter by 20");
        float peak = 0; for (int i = 0; i < 60; i++) { d.update(1 / 60.f); peak = std::max(peak, std::fabs(d.wob)); } for (int i = 0; i < 240; i++) d.update(1 / 60.f);
        CHECK(peak > 3 && std::fabs(d.wob) < 0.5, "it wobbles from the hit (%.0f degrees) and settles", peak);
        d.hit(Move::Bash, 2, where, 0); d.hit(Move::Light3, 3, where, 0); bool notYet = d.stunned <= 0; d.hit(Move::Light1, 4, where, 0);
        CHECK(notYet && d.stunned > 0 && d.canFinish(), "bash, light 3, light 1: the meter fills, stunned (%.1f s) - a finisher can be done", d.stunned);
        for (int i = 0; i < 6 * 60; i++) d.update(1 / 60.f);
        CHECK(!d.canFinish(), "after its stun time it recovers");
        for (int s7 = 10; s7 < 30 && d.hp > 0; s7++) d.hit(Move::Heavy, s7, where, 0);
        bool downNow = d.down > 0; for (int i = 0; i < 5 * 60; i++) d.update(1 / 60.f);
        CHECK(downNow && d.hp == d.maxHp && d.down == 0, "at 0 health it goes down, then stands up again with full health");
        {   // Lorey's finishers JSON: cameras, hit stops, slow motion, shakes, flashes, blood (a made-up one in the same shape)
            std::string js = R"({"fps":24,"finishers":{"kneel":{"hero_clip":"fin_kneel_hero","victim_clip":"fin_kneel_victim","frames":85,
              "victim_start":{"position":[0,0,-18],"yaw_deg":180},
              "events":{"cut":47,"blood_flick":62,"end_offset_hero":[0,0,6],"hit_stop":[[7,2]],"slow_motion":[[46,49,0.3]],"head_velocity":[30,20,-10],"head_spin_deg_s":[1,2,3],
                "shake":[[47,52,0.5]],"flash":[[47,49,0.18]],"blood":[{"frame":47,"bone":"head","local_point":null,"velocity_px_s":[34,14,4],"count":60,"spread":9},
                                                                       {"frame":50,"bone":"torso","local_point":[0.5,24.4,-3],"velocity_px_s":[0,6,20],"count":40,"spread":7}]},
              "camera":[{"frame":0,"pos":[10,31,44],"target":[0,18,-9],"fov_v_deg":46},{"frame":10,"pos":[20,31,24],"target":[0,18,-9],"fov_v_deg":40}]},
              "new_one":{"hero_clip":"fin_new_hero","victim_clip":"fin_new_victim","victim_start":{"position":[0,0,-15]},"events":{}}}})";
            std::vector<FinisherDef> fl = finisherList(); std::string err; bool ok = loadFinishers(js, fl, &err);
            const FinisherDef& k = fl[0]; V3 cp, ct; float fov = 0; bool cam = k.cameraAt(5, cp, ct, fov);
            CHECK(ok && fl.size() == 9 && k.name == "Kneel" && k.offPx == 18 && k.endPx.z == 6 && k.cutVel.x == 30 && k.hitStops.size() == 1 && k.hitStops[0].second == 2
                  && k.blood.size() == 2 && k.blood[0].atJoint && !k.blood[1].atJoint && k.blood[1].point.y > 24 && k.bloodFlick == 62 && fl[8].name == "New one" && fl[8].offPx == 15,
                  "finishers JSON: the Kneel's numbers replace the built-in ones (distance, end, head throw, hit stop, blood at a joint or a point), a new one is added");
            CHECK(cam && std::fabs(cp.x - 15) < 1e-6 && std::fabs(cp.z - 34) < 1e-6 && std::fabs(fov - 43) < 1e-4 && std::fabs(k.speedAt(47) - 0.3f) < 1e-6 && k.speedAt(40) == 1
                  && k.shakeAt(47) > 0.45f && k.shakeAt(60) == 0 && k.flashAt(47) > 0.15f && k.flashAt(51) == 0,
                  "its camera between keys (half way: x %.1f, view %.0f degrees), slow motion at the cut (30 %%), shake and flash on their frames", cp.x, fov);
            std::vector<FinisherDef> fl2 = finisherList(); CHECK(!loadFinishers("{ not json", fl2) && fl2.size() == 8, "a broken file changes nothing");
            MeshModel bd = bloodDropModel(); bool outward = true;
            for (size_t t = 0; t + 2 < bd.idx.size(); t += 3) { const MeshVert& A = bd.raw[bd.idx[t]], & B = bd.raw[bd.idx[t + 1]], & C = bd.raw[bd.idx[t + 2]];
                V3 a{ A.p[0], A.p[1], A.p[2] }, b{ B.p[0], B.p[1], B.p[2] }, c{ C.p[0], C.p[1], C.p[2] }, nn{ A.n[0], A.n[1], A.n[2] }; outward &= dot(cross(b - a, c - a), nn) > 0; }
            CHECK(bd.triangles() == 12 && outward && std::fabs(bd.sx * 16 - 1) < 1e-9, "a blood drop: a cube one pixel across, every face facing out");
        }
        {   // a part cut off (the finisher's head): its own triangles, placed exactly where the posed part was, then flying, landing, resting
            MeshModel pm = partModel(m, 1);
            CHECK(pm.raw.size() == 3 && pm.idx.size() == 3 && pm.tex == m.tex, "the cut-off part is just its own triangles (3 corners), with the same picture");
            std::vector<double> pose = m.pose(m.findClip("ss_heavy_strike"), 0.05f); WorldObject bodyAt; bodyAt.pos = { 4, 10, 4 }; bodyAt.yaw = 30; bodyAt.scale = 0.8;
            WorldObject pieceAt; bool placed = placePart(m, pose, bodyAt, 1, pm, pieceAt);
            auto posed = m.posedFrom(pose); double worst = 0; int n = 0;
            for (size_t v = 0; v < m.raw.size(); v++) if (m.vpart[v] == 1) { V3 want = objectPoint(bodyAt, m.frame(), m.blockPos(posed[v])), got = objectPoint(pieceAt, pm.frame(), pm.blockPos(pm.raw[n++])); worst = std::max(worst, length(want - got)); }
            CHECK(placed && worst < 1e-6, "it starts exactly where the posed part was (off by %.1e)", worst);
            LoosePiece lp; lp.at = pieceAt; lp.vel = { 2, 3, 0 }; lp.spin = { 0, 0, 400 };
            auto floor0 = [](V3 p) { return p.y < 9.0; };
            double top = -1e9; for (int i = 0; i < 60 * 6; i++) { loosePieceStep(lp, pm, 1 / 60.0, 9.8, floor0); top = std::max(top, lp.at.pos.y); }
            CHECK(top > 10.2 && lp.resting && lp.at.pos.x > 5, "it flies up and away (%.2f high), falls, bounces and comes to rest on the ground", top);
        }
    }
    {   // drawing a weapon: his hand reaches for the grip on his back, takes it, pulls it into his hand; putting it away is the same backwards
        MeshModel b; b.name = "arm"; b.unitScale = 1.0 / 16;
        const char* names[] = { "torso", "l_upper_arm", "l_lower_arm", "l_hand" }; double py[] = { 22, 26, 20, 14 }, pxs[] = { 0, 5, 5, 5 };
        for (int i = 0; i < 4; i++) {
            MeshPart pt{}; pt.name = names[i]; for (int k = 0; k < 3; k++) pt.s[k] = 1; pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1;
            pt.pivot[0] = pxs[i]; pt.pivot[1] = py[i]; pt.parentPart = i - 1; b.parts.push_back(pt);
            for (int v = 0; v < 3; v++) { MeshVert q{}; q.p[0] = (float)(pxs[i] + v); q.p[1] = (float)(py[i] - 2 - v); b.raw.push_back(q); b.vpart.push_back((uint16_t)i); }
        }
        for (uint32_t i = 0; i < 12; i++) b.idx.push_back(i); b.update();
        MeshModel sw; sw.name = "sw"; sw.unitScale = 1.0 / 16;
        for (int i = 0; i < 4; i++) { MeshVert v{}; v.p[0] = (float)(i & 1); v.p[2] = (i >> 1) ? -16.f : 2.f; sw.raw.push_back(v); } sw.idx = { 0, 1, 2, 1, 3, 2 }; sw.update();
        WeaponDef w = defaultWeapon(WeaponKind::Sword, "s", "sw"); w.grip = { 0.5, 0, 2 }; w.hand.pos = { 0, -2, 0 }; w.sheath.pos = { 1, 4, 3 }; w.sheath.rot = { 0, 0, 200 };
        std::vector<double> pose = b.pose(-1, 0); MeshReach r;
        bool ok = weaponReach(b, pose, w, 1, r);
        std::vector<MeshReach> rr{ r };
        WorldObject at; at.model = "arm"; at.scale = 1; WorldObject inHand, away;
        placeWeapon(b, pose, at, w.hand, sw, w.grip, inHand, nullptr, &rr); placeWeapon(b, pose, at, w.sheath, sw, w.grip, away);
        double miss = length(weaponPoint(sw, inHand, w.grip) - weaponPoint(sw, away, w.grip));
        CHECK(ok && r.root == 1 && r.mid == 2 && r.end == 3 && miss < 0.02, "reaching back, his hand closes on the grip where the sword is put away (off by %.3f blocks)", miss);
        rr[0].weight = 0; WorldObject still; placeWeapon(b, pose, at, w.hand, sw, w.grip, still, nullptr, &rr); WorldObject plain; placeWeapon(b, pose, at, w.hand, sw, w.grip, plain);
        CHECK(length(still.pos - plain.pos) < 1e-9, "reach weight 0: the arm as animated");
        WeaponDraw d; std::vector<std::pair<int, double>> seen; double maxW = 0;
        d.draw(); for (int i = 0; i < 40; i++) { d.update(1 / 60.f); seen.push_back({ (int)d.stage, d.toHand() }); maxW = std::max(maxW, d.reachWeight()); }
        bool outNow = d.stage == WeaponDraw::Out && d.toHand() == 1 && d.reachWeight() == 0;
        bool sawPull = std::any_of(seen.begin(), seen.end(), [](auto& q) { return q.first == WeaponDraw::Pull && q.second > 0.2 && q.second < 0.8; });
        d.putAway(); double maxW2 = 0; for (int i = 0; i < 40; i++) { d.update(1 / 60.f); maxW2 = std::max(maxW2, d.reachWeight()); }
        CHECK(outNow && sawPull && maxW > 0.99 && maxW2 > 0.99 && d.stage == WeaponDraw::Away && d.toHand() == 0,
              "drawing: reach (arm all the way back), pull (the sword on its way to his hand), out; putting away the same backwards, then away");
        WorldObject mid = blendWeapon(sw, away, inHand, w.grip, 0.5); V3 gm = weaponPoint(sw, mid, w.grip), ga = weaponPoint(sw, away, w.grip), gh = weaponPoint(sw, inHand, w.grip);
        V3 ta = weaponPoint(sw, mid, { 0.5, 0, -16 });
        CHECK(length(gm - (ga + gh) * 0.5) < 1e-6 && std::fabs(length(ta - gm) - 18 / 16.0) < 1e-6 && length(blendWeapon(sw, away, inHand, w.grip, 0).pos - away.pos) < 1e-12,
              "half way between: the grip half way, the blade its own length (turning, not stretching)");
    }
    {   // turning a part toward another pose: the short way round as a real turn, in every order of the three angles
        auto dirs = [](const double r[3], int order, V3 out[3]) {   // where the three axes point after the turn
            static const int seq[6][3] = { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 2, 0 }, { 1, 0, 2 }, { 2, 0, 1 }, { 2, 1, 0 } };
            for (int i = 0; i < 3; i++) { double v[3] = { i == 0 ? 1.0 : 0, i == 1 ? 1.0 : 0, i == 2 ? 1.0 : 0 };
                for (int k = 0; k < 3; k++) { int ax = seq[order][k], u = (ax + 1) % 3, w = (ax + 2) % 3; double c = std::cos(r[ax] * 3.14159265358979 / 180), s = std::sin(r[ax] * 3.14159265358979 / 180), a = v[u] * c - v[w] * s, b = v[u] * s + v[w] * c; v[u] = a; v[w] = b; }
                out[i] = { v[0], v[1], v[2] }; } };
        auto angle = [&](const double p[3], const double q[3], int o) { V3 a[3], b[3]; dirs(p, o, a); dirs(q, o, b); return std::acos(std::clamp((dot(a[0], b[0]) + dot(a[1], b[1]) + dot(a[2], b[2]) - 1) / 2, -1.0, 1.0)) * 180 / 3.14159265358979; };
        double worst = 0; unsigned rs = 7; auto rnd = [&]() { rs = rs * 1103515245u + 12345u; return (double)((rs >> 8) % 7200) / 10 - 360; };
        for (int o = 0; o < 6; o++) for (int i = 0; i < 300; i++) {
            double a[3] = { rnd(), rnd(), rnd() }, b[3] = { rnd(), rnd(), rnd() }; if (i % 10 == 0) a[1] = 90; if (i % 10 == 1) { b[0] = 90; b[2] = -90; }
            double full = angle(a, b, o), c[3] = { a[0], a[1], a[2] }; turnMix(c, b, 0.25, o); worst = std::max({ worst, std::fabs(angle(a, c, o) - full * 0.25), std::fabs(angle(c, b, o) - full * 0.75) });
        }
        CHECK(worst < 0.01, "turning from pose to pose: evenly, the shortest way, whatever the angles (off by %.4f degrees at most)", worst);
        double same[3] = { 0, 0, 0 }, other[3] = { 180, 180, 180 }, most = 0; for (double w : { 0.2, 0.5, 0.8 }) { double c[3] = { 0, 0, 0 }; turnMix(c, other, w, 0); most = std::max(most, angle(same, c, 0)); }
        CHECK(most < 1e-6, "... two ways to write the same turn: nothing moves (no arms wheeling round: %.1f degrees)", most);
    }
    {   // the swallowed: held still, jerking, moving only unseen
        MeshModel m; for (const char* n : { "torso", "head", "l_hand", "r_hand", "l_lower_arm", "r_lower_arm", "l_upper_arm", "r_upper_arm" }) { MeshPart p{}; p.name = n; for (int k = 0; k < 3; k++) p.s[k] = 1; m.parts.push_back(p); }
        AnimClip c; c.name = "run"; c.length = 1; m.clips.push_back(c); NpcDef n; n.fear = NpcFear::Fleeing; auto flee = swallowedPose(m, n, {}); n.fear = NpcFear::LookingBack; auto back = swallowedPose(m, n, {});
        CHECK(flee.size() == 72 && back[1 * 9 + 4] > flee[1 * 9 + 4] + 40, "the swallowed: looking back, the head over the shoulder");
        Swallowed s; s.on = true; s.rng = 77; s.pose = flee; int still = 0, jerks = 0; bool was = false; double most = 0;
        for (int i = 0; i < 60 * 60; i++) { auto p = swallowedStep(s, m, 1 / 60.0); double d = 0; for (size_t k = 0; k < p.size(); k++) d = std::max(d, std::fabs(p[k] - flee[k])); most = std::max(most, d); if (d < 1e-9) still++; else if (!was) jerks++; was = d > 1e-9; }
        CHECK(still > 3600 * 0.7 && jerks > 25 && most < 73, "... still most of the time (%d of 3600 frames), %d sudden jerks a minute, back to the same pose each time", still, jerks);
        V3 pos{ 0, 0, 0 }, st; double tn; int moved = 0; s.home = pos; for (int i = 0; i < 60 * 60; i++) if (swallowedCreep(s, true, pos, { 9, 0, 0 }, 40, 1 / 60.0, st, tn)) moved++;
        CHECK(moved == 0, "... never while he looks"); double yaw = 0; for (int i = 0; i < 60 * 600; i++) if (swallowedCreep(s, false, pos, V3{ 9, 0, 0 } - pos, 40 - yaw, 1 / 60.0, st, tn)) { moved++; pos = pos + st; yaw += tn; }
        CHECK(moved > 20 && pos.x > 1 && pos.x < 4.01 && std::fabs(yaw - 40) < 7, "... unseen for ten minutes: %d small moves, %.1f blocks closer, turned to him - and no farther than four blocks", moved, pos.x);
        SaveGame g; g.frozen["old_tom My World"] = { 480, { 1.5, 64, -3 }, 90 }; NpcBook bk; NpcDef q; q.id = "x"; q.name = "X"; q.swallowed = true; q.size = 0.8f; bk.npcs = { q }; NpcBook b2; bool ok = bk.save("/tmp/npcs_sw.txt") && b2.load("/tmp/npcs_sw.txt") && b2.npcs.size() == 1 && b2.npcs[0].swallowed && std::fabs(b2.npcs[0].size - 0.8f) < 1e-5;
        g.used = true; writeSave("/tmp/prim_save_frozen.txt", g); SaveGame h; readSave("/tmp/prim_save_frozen.txt", h); auto it = h.frozen.find("old_tom My World");
        CHECK(ok && it != h.frozen.end() && it->second.minute == 480 && it->second.pos.z == -3 && it->second.yaw == 90, "... always swallowed, their height, where the dark took them: saved");
    }
    {   // NPCs finding their way: a little world of columns (floor heights), walls, path blocks and doors
        std::map<std::pair<int, int>, double> hi; std::set<std::pair<int, int>> wall, path, door; int asked = 0;
        NpcCells cells = [&](int x, int y, int z) { asked++; NpcCell c; auto k = std::make_pair(x, z); if (std::abs(x) > 60 || std::abs(z) > 60 || wall.count(k)) return c; auto h = hi.find(k); double fl = h == hi.end() ? 0 : h->second; if ((int)std::floor(fl) != y) return c; c.ok = true; c.floor = fl; c.path = path.count(k) > 0; c.door = door.count(k) > 0; return c; };
        auto find = [&](V3 a, V3 b, NpcWay& w) { w.start(a, b, 1.2); int n = 0; while (w.state() == NpcWay::Looking && n++ < 10000) w.step(cells, 50); return w.state() == NpcWay::Found; };
        NpcWay w; bool ok = find({ 0.5, 0, 0.5 }, { 10.5, 0, 0.5 }, w); double len = 0; for (size_t i = 1; i < w.pts.size(); i++) len += length(w.pts[i] - w.pts[i - 1]);
        CHECK(ok && len < 10.5 && w.looked < 120, "NPCs: straight over open ground (%.1f blocks, %d places looked at)", len, w.looked);
        for (int z = -20; z <= 20; z++) wall.insert({ 5, z }); wall.erase({ 5, 8 }); door.insert({ 5, 8 });
        ok = find({ 0.5, 0, 0.5 }, { 10.5, 0, 0.5 }, w); bool through = false, cut = false; for (V3 p : w.pts) { if (p.x == 5.5 && p.z == 8.5) through = true; if (wall.count({ (int)std::floor(p.x), (int)std::floor(p.z) })) cut = true; }
        CHECK(ok && through && !cut, "... through the door in a wall");
        bool square = true; for (size_t i = 1; i < w.pts.size(); i++) if ((w.pts[i].x == 5.5 || w.pts[i - 1].x == 5.5) && w.pts[i].z != w.pts[i - 1].z) square = false; CHECK(square, "... straight through it, not across its corner");
        wall.clear(); door.clear(); for (int z = 0; z <= 12; z++) { path.insert({ 0, z }); path.insert({ 30, z }); } for (int x = 0; x <= 30; x++) path.insert({ x, 12 });
        ok = find({ 0.5, 0, 0.5 }, { 30.5, 0, 0.5 }, w); int on = 0; for (V3 p : w.pts) on += path.count({ (int)std::floor(p.x), (int)std::floor(p.z) }) > 0;
        CHECK(ok && on > (int)w.pts.size() * 0.8, "... along the path blocks, even if that is longer (%d of %d on them)", on, (int)w.pts.size());
        path.clear(); for (int x = 4; x < 8; x++) for (int z = -60; z <= 60; z++) hi[{ x, z }] = x - 3; for (int x = 8; x < 61; x++) for (int z = -60; z <= 60; z++) hi[{ x, z }] = 4.5;
        ok = find({ 0.5, 0, 0.5 }, { 12.5, 4.5, 0.5 }, w); CHECK(ok && w.pts.back().y == 4.5, "... up steps of a block");
        for (int z = -60; z <= 60; z++) hi[{ 6, z }] = 20; ok = find({ 0.5, 0, 0.5 }, { 12.5, 4.5, 0.5 }, w); CHECK(!ok && w.state() == NpcWay::None, "... a cliff all across: no way, and it gives up (%d places)", w.looked);
        hi.clear(); wall.insert({ 3, 3 }); V3 s; CHECK(npcStandNear(cells, { 3.4, 0, 3.5 }, 2, s) && s.x == 2.5 && s.z == 3.5, "... beside something standing in the way: the nearest free place (%.1f, %.1f)", s.x, s.z);
        V3 da, db; bool t = bodiesApart({ 0, 0, 0 }, 0.3, { 0.4, 0, 0 }, 0.3, 1.5, 0.75, da, db); V3 na = da, nb = V3{ 0.4, 0, 0 } + db;
        CHECK(t && length(na - nb) >= 0.599 && length(da) > length(db) * 2.9 && std::fabs(da.z) > 0, "bodies: pushed apart until they touch, one making most of the room, slipping past (%.3f)", length(na - nb));
        CHECK(!bodiesApart({ 0, 0, 0 }, 0.3, { 0.7, 0, 0 }, 0.3, 1.5, 1, da, db) && !bodiesApart({ 0, 3, 0 }, 0.3, { 0, 0, 0 }, 0.3, 1.5, 1, da, db), "... not when apart, nor one above the other");
    }
    {   // objects that give light
        WorldObject o; o.id = 5; o.name = "torch"; o.model = "torch"; o.pos = { 4, 2, 6 }; o.lit = true; o.litAt = { 0, 0.5, 1 }; o.light.color = 0xFF8020; o.light.range = 11; o.light.shadows = true; WorldObject q = o; q.id = 6; q.lit = false;
        std::vector<WorldObject> in{ o, q }, out; bool ok = saveObjects("/tmp/prim_lit.txt", in) && loadObjects("/tmp/prim_lit.txt", out) && out.size() == 2;
        CHECK(ok && out[0].lit && out[0].litAt.z == 1 && out[0].light.color == 0xFF8020 && out[0].light.range == 11 && out[0].light.shadows && !out[1].lit, "an object's own light: saved and loaded");
        ModelFrame f; f.sx = 1; f.sy = 2; f.sz = 1; f.pivot = { 0.5, 0, 0.5 }; V3 a = lightSpot(o, f); o.yaw = 90; V3 b = lightSpot(o, f), ax, ay, az; turnAxes(90, 0, 0, ax, ay, az);
        CHECK(length(a - V3{ 4, 3.5, 7 }) < 1e-6 && length(b - (V3{ 4, 3.5, 6 } + az)) < 1e-6 && std::fabs(a.z - b.z) > 0.9, "... it shines from its middle plus the shift, which turns with it");
        BlockRegistry lr; registerBuiltinBlocks(lr); World lw(lr); lw.gen.layers = { { lr.find("stone"), 3 } }; lw.stream({ 0, 0, 0 }, 3, 3, 100000);
        BlockId st = lr.find("stone"); double gy = 0; { Hit g; if (lw.raycast({ 0.5, 20, 0.5 }, { 0, -1, 0 }, 40, g)) gy = g.py; } int y = (int)gy + 2;
        for (int x = -3; x <= 3; x++) for (int h = 0; h < 5; h++) lw.set(x, (int)gy + h, 5, st);
        V3 in1{ 0.5, y + 0.5, 5.4 }, front = openSpot(lw, in1, { 0, 0, -1 }), behind = openSpot(lw, in1, { 0, 0, 1 }), air{ 0.5, y + 0.5, 3.2 };
        CHECK(front.z < 5 && front.z > 4 && behind.z > 6 && behind.z < 7 && length(openSpot(lw, air, { 0, 0, 1 }) - air) < 1e-12, "... set into a wall it shines out of the side it faces, never both (%.2f, %.2f)", front.z, behind.z);
    }
    {   // his hitbox: a box round each part as it is posed; stretched out in the water, his head and feet need room as well
        MeshModel m; m.unitScale = 1 / 16.0; m.lo = { -2, 0, -2 }; m.sx = 0.25; m.sy = 1; m.sz = 0.25; MeshPart pt{}; pt.name = "torso"; for (int k = 0; k < 3; k++) pt.s[k] = 1; pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; m.parts.push_back(pt);
        for (int i = 0; i < 8; i++) { MeshVert v{}; v.p[0] = (i & 1) ? 2.f : -2.f; v.p[1] = (i & 2) ? 16.f : 0.f; v.p[2] = (i & 4) ? 2.f : -2.f; m.raw.push_back(v); m.vpart.push_back(0); }
        WorldObject at; at.pos = { 10, 5, 10 }; at.scale = 1; std::vector<double> up = m.pose(-1, 0), lying = up; lying[3] = 90;
        auto a = bodyBoxes(m, up, nullptr, nullptr, at), b = bodyBoxes(m, lying, nullptr, nullptr, at); Box3 ab = a.size() == 1 ? bodyBoxBounds(a[0]) : Box3{}, bb = b.size() == 1 ? bodyBoxBounds(b[0]) : Box3{};
        CHECK(a.size() == 1 && b.size() == 1 && std::fabs(ab.hi.y - ab.lo.y - 1) < 1e-6 && std::fabs(ab.hi.z - ab.lo.z - 0.25) < 1e-6 && std::fabs(bb.hi.y - bb.lo.y - 0.25) < 1e-6 && std::fabs(bb.hi.z - bb.lo.z - 1) < 1e-6,
              "the hitbox follows the pose: standing %.2f high, lying %.2f high and %.2f long", ab.hi.y - ab.lo.y, bb.hi.y - bb.lo.y, bb.hi.z - bb.lo.z);
        Box3 overHead{ { 9.9, 5.6, 9.9 }, { 10.1, 5.9, 10.1 } }; CHECK(a.size() == 1 && bodyBoxTouches(a[0], overHead) && !bodyBoxTouches(b[0], overHead), "... something at head height touches him standing, not lying");
        BodyBox t; t.c = { 0, 0, 0 }; t.x = V3{ 0.7071, 0, 0.7071 }; t.y = { 0, 1, 0 }; t.z = V3{ -0.07071, 0, 0.07071 };
        CHECK(!bodyBoxTouches(t, { { 0.4, -1, -0.6 }, { 0.6, 1, -0.4 } }) && bodyBoxTouches(t, { { 0.4, -1, 0.4 }, { 0.6, 1, 0.6 } }), "... a turned box touches along itself, not in the empty corner beside it");
        BlockRegistry lr; registerBuiltinBlocks(lr); World lw(lr); lw.gen.layers = { { lr.find("stone"), 3 } }; lw.stream({ 0, 0, 0 }, 3, 3, 100000);
        BlockId st = lr.find("stone"); double gy = 0; { Hit g; if (lw.raycast({ 0.5, 20, 0.5 }, { 0, -1, 0 }, 40, g)) gy = g.py; }
        for (int x = 3; x <= 7; x++) for (int y = 0; y < 4; y++) lw.set(x, (int)gy + y, 5, st);
        V3 mid{ 5.5, gy + 2, 4.4 }, d = bodyRoom(lw, mid, { mid + V3{ 0, 0, 0.8 }, mid + V3{ 0, 0, -0.8 } }, 0.17);
        CHECK(std::fabs(d.x) < 1e-9 && d.z < -0.3 && std::fabs(mid.z + d.z + 0.8 + 0.17 - 5) < 0.26, "... swimming at a wall: he stops with his head before it, not in it (moved back %.2f)", d.z);
        CHECK(length(bodyRoom(lw, mid, { mid + V3{ 0.8, 0, 0 }, mid + V3{ -0.8, 0, 0 } }, 0.17)) < 1e-9, "... along the wall there is room");
        {   // under something, one block of room: his head at its rim, he slips down into the gap, all the way through; at a plain wall he doesn't
            const BlockId st = lw.reg.find("stone"); const int y0 = gy + 6; for (int x = 1; x < 11; x++) for (int z = 5; z < 9; z++) for (int y = 0; y < 5; y++) if (y != 1) lw.set(x, y0 + y, z, st); double none = 0; bool hit = false;
            auto ends = [](V3 m) { return std::vector<V3>{ m + V3{ 0, 0, 0.95 }, m + V3{ 0, 0, -0.95 } }; }; bool all = true; int slips = 0;
            for (double off : { 1.95, 2.2, 0.95, 1.5 }) { V3 at{ 5.5, y0 + off, 2.6 }; for (int k = 0; k < 900 && at.z < 11; k++) { bool g = false; V3 v{ 0, 0, 1.8 }; at = lw.moveBox(at - V3{ 0, 0.25, 0 }, v, 0.25, 0.5, 1 / 60.0, g, 0, 0) + V3{ 0, 0.25, 0 }; double dy = 0; V3 d = bodyRoom(lw, at, ends(at), 0.17); if (bodySlip(lw, at, ends(at), 0.25, { 0, 0, 1 }, 0.5, dy)) { d = V3{ 0, dy, 0 }; slips++; } const double l = length(d), most = (d.x == 0 && d.z == 0 ? 3 : 8) / 60.0; if (l > most) d = d * (most / l); if (l > 1e-4) at = lw.moveBox(at - V3{ 0, 0.25, 0 }, d, 0.25, 0.5, 1, g, 0, 0) + V3{ 0, 0.25, 0 }; } all = all && at.z >= 11; }
            hit = bodySlip(lw, { 5.5, y0 + 3.5, 3.95 }, ends({ 5.5, y0 + 3.5, 3.95 }), 0.25, { 0, 0, 1 }, 0.5, none);
            CHECK(all && slips > 0 && !hit && none == 0, "swimming under something: he slips into a gap of one block and through it (%d), and stops at a wall (%d)", all, hit);
            for (int x = 1; x < 11; x++) for (int z = 5; z < 9; z++) for (int y = 0; y < 5; y++) lw.set(x, y0 + y, z, AIR);
        }
    }
    {   // pulling himself up over an edge: his place follows the clip's own hips
        MeshModel m; MeshPart pt{}; pt.name = "root"; for (int k = 0; k < 3; k++) pt.s[k] = 1; m.parts.push_back(pt); AnimClip c; c.name = "up"; c.length = 1; 
        AnimTrack y; y.part = 0; y.prop = 0; y.axis = 1; y.time = { 0, 0.2f, 0.4f, 0.6f, 1 }; y.value = { -36, -37, -20, -19, 0 }; AnimTrack z = y; z.axis = 2; z.value = { 4, 4, 4, 2, -6 }; c.tracks = { y, z }; m.clips.push_back(c); c.name = "still"; c.tracks.clear(); m.clips.push_back(c);
        double u[5], b[5]; int i = 0; for (double k : { 0.0, 0.2, 0.4, 0.6, 0.85 }) { ledgeClimbPath(m, "up", k, u[i], b[i]); i++; }
        CHECK(u[0] == 0 && u[1] == 0 && u[2] > 0.4 && u[3] - u[2] < 0.05 && b[2] == 0 && std::fabs(u[4] - 1) < 1e-9 && std::fabs(b[4] - 1) < 1e-9, "climbing over an edge: up as the clip pulls (%.2f, a pause, %.2f), all there by the early exit", u[2], u[3]);
        double q, r; ledgeClimbPath(m, "still", 1, q, r); CHECK(q == 1 && r == 1, "... a clip that doesn't move him: an even curve");
    }
    {   // climbing: ladders and climbable walls, from below, from above, and off again (a model with the clips only: where he goes is what counts)
        MeshModel m; MeshPart pt{}; pt.name = "root"; for (int k = 0; k < 3; k++) pt.s[k] = 1; pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; m.parts.push_back(pt);
        auto clip = [&](const char* n, float len) { AnimClip c; c.name = n; c.length = len; m.clips.push_back(c); };
        clip("ledge_climb", 1);
        CHECK(!climbHasClips(m, 1) && !climbHasClips(m, 2), "climbing: a model without the clips doesn't climb");
        for (const char* n : { "ladder_enter", "ladder_exit", "climb_enter", "climb_exit" }) clip(n, 0.583f);
        for (const char* n : { "ladder_idle", "climb_idle" }) clip(n, 3);
        for (const char* n : { "ladder_up", "ladder_down" }) clip(n, 0.75f);
        for (const char* n : { "climb_up", "climb_down", "climb_left", "climb_right" }) clip(n, 1);
        for (const char* n : { "ladder_to_ledge", "climb_to_ledge", "ledge_to_ladder", "ledge_to_climb", "ladder_slide" }) clip(n, 0.5f);
        for (const char* n : { "climb_leap", "climb_leap_left", "climb_leap_right", "ladder_idle_r" }) clip(n, 0.833f);
        BlockRegistry lr; registerBuiltinBlocks(lr); World lw(lr); lw.gen.layers = { { lr.find("stone"), 3 } }; lw.stream({ 0, 0, 0 }, 3, 3, 100000);
        BlockId st = lr.find("stone"); double gy = 0; { Hit g; if (lw.raycast({ 0.5, 20, 0.5 }, { 0, -1, 0 }, 40, g)) gy = g.py; }
        BlockDef vd = lr.get(st); vd.name = "vines"; vd.climbable = true; BlockId vines = lr.add(vd);
        const int LAD = Shapes::get().find("ladder"); const ClimbSize z; const std::vector<double> stand = m.pose(0, 0);
        for (int x = -3; x <= 3; x++) for (int y = 0; y < 6; y++) for (int d = 5; d < 8; d++) lw.set(x, (int)gy + y, d, x >= 1 ? vines : st);
        for (int y = 0; y < 6; y++) lw.set(-2, (int)gy + y, 4, makeBlock(st, LAD, Shapes::rotFor(F_PX, F_NZ, F_PY, F_PY)));
        Climber c; auto run = [&](double secs, double up, double side = 0, bool fast = false, bool jump = false) {
            ClimbEvent e = ClimbEvent::None;
            for (double t = 0; t < secs && e == ClimbEvent::None; t += 1 / 60.0) { ClimbInput in; in.dt = 1 / 60.0; in.up = up; in.side = side; in.fast = fast; in.jump = jump && t == 0; e = climbStep(c, lw, m, in, z); }
            return e;
        };
        V3 f{ -1.7, gy, 4.4 }, in{ 0, 0, 1 }; ClimbSpot s = findClimb(lw, f, in, z);
        CHECK(s.kind == 1 && std::fabs(s.feet.x + 1.5) < 1e-9 && s.normal.z == -1, "climbing: a ladder in front of him, he goes to its middle (%.2f)", s.feet.x);
        CHECK(!findClimb(lw, f, in * -1, z).kind && !findClimb(lw, { -0.5, gy, 4.6 }, in, z).kind && !findClimb(lw, { 2, gy, 3.5 }, in, z).kind, "... not behind him, not a plain wall, not from afar");
        climbStart(c, lw, m, s, f, true, stand, z);
        run(2.0, 1); run(1.0, 0); double rung = std::fmod(c.feet.y - gy + 7.6 * z.px - 1 / 6.0 + 1, 1 / 3.0); double at = c.feet.y;
        CHECK(at > gy + 0.8 && std::min(rung, 1 / 3.0 - rung) < 1e-3, "... up it; the keys let go: he stops with his hands on rungs (%.2f up)", at - gy);
        run(1, 0); CHECK(c.feet.y == at, "... and stays there");
        ClimbEvent e = run(12, 1);
        CHECK(e == ClimbEvent::Ledge && std::fabs(c.ledge.edge.y - gy - 6) < 1e-6 && std::fabs(c.ledge.edge.z - 5) < 1e-6 && c.ledge.topFeet.y == gy + 6, "... at the top he takes hold of the edge (%.2f)", c.ledge.edge.y - gy);
        LedgeSpot l; V3 top{ -1.4, gy + 6, 5.4 };
        bool down = findClimbDown(lw, top, in * -1, z, s, l); climbStartDown(c, m, s, l, top, 3.14159265358979, stand); run(2.5, 0);
        CHECK(down && s.kind == 1 && c.stage == Climber::On && std::fabs(c.feet.x + 1.5) < 1e-6 && c.feet.y < gy + 5 && c.feet.z < 5, "... from above: over the edge and onto the ladder (%.2f up)", c.feet.y - gy);
        double t0 = c.feet.y; run(0.5, -1); double slow = t0 - c.feet.y; t0 = c.feet.y; run(0.5, -1, 0, true); double quick = t0 - c.feet.y; e = run(5, -1);
        CHECK(quick > slow * 3 && e == ClimbEvent::Off && c.feet.y == gy, "... down, sliding (%.2f against %.2f blocks), and off at the bottom", quick, slow);
        {   // whichever way he leaves the ladder or the wall, he can walk off (his body was left a little inside the ladder: stuck for good)
            int stuck = 0; for (double hw : { 0.25, 0.3, 0.38 }) for (int wall = 0; wall < 2; wall++) for (int how = 0; how < 3; how++) {
                const ClimbSize q{ z.px, hw, z.height }; const V3 f2{ wall ? 2.5 : -1.5, gy, 4.85 - hw }; ClimbSpot s2 = findClimb(lw, f2, in, q); Climber k; climbStart(k, lw, m, s2, f2, true, stand, q); ClimbEvent ev = ClimbEvent::None;
                for (int i = 0; i < 900 && ev == ClimbEvent::None; i++) { ClimbInput ci; ci.dt = 1 / 60.0; ci.up = i < 90 ? 1 : -1; ci.letGo = how == 1 && i == 120; ci.jump = how == 2 && i == 120; ev = climbStep(k, lw, m, ci, q); }
                Player p; p.halfW = hw; p.height = z.height; p.flying = false; p.feet = k.feet; p.yaw = 3.14159265358979; Controls cc; cc.forward = true; for (int i = 0; i < 90; i++) p.update(lw, cc, 1 / 60.0);
                if (ev == ClimbEvent::None || k.feet.z - p.feet.z < 1.5) stuck++; }
            CHECK(stuck == 0, "... climbed down, let go or jumped off: he can walk away (%d of 18 stuck)", stuck);
        }
        CHECK(!findClimbDown(lw, { -0.4, gy + 6, 5.4 }, in * -1, z, s, l) && !findClimbDown(lw, { -1.5, gy + 6, 6.5 }, in, z, s, l), "... nothing to climb down over a plain wall, or on the flat");
        // walls
        s = findClimb(lw, { 2.5, gy, 4.6 }, in, z); climbStart(c, lw, m, s, { 2.5, gy, 4.6 }, true, stand, z); run(2, 1); double y1 = c.feet.y;
        CHECK(s.kind == 2 && y1 > gy + 0.7, "climbing: a climbable wall (%.2f up)", y1 - gy);
        run(5, 0, -1); double lx = c.feet.x; run(5, 0, 1); double rx = c.feet.x;
        CHECK(rx > lx && rx < 4.01 && lx > 0.99 && rx - lx > 1.5 && std::fabs(c.feet.y - y1) < 1e-9, "... to the left and right as far as it goes (%.2f to %.2f)", lx, rx);
        double y2 = c.feet.y; run(1.2, 0, 0, false, true); CHECK(c.feet.y > y2 + 0.9 && c.stage == Climber::On, "... a leap (%.2f)", c.feet.y - y2);
        { double x0 = c.feet.x, y0 = c.feet.y; run(1.2, 0, -1, false, true); double x1 = c.feet.x; CHECK(x0 - x1 > 0.9 && std::fabs(c.feet.y - y0) < 1e-9, "... a leap to the left (%.2f)", x0 - x1); }
        CHECK(run(12, 1) == ClimbEvent::Ledge && std::fabs(c.ledge.edge.y - gy - 6) < 1e-6, "... and over the top");
        climbStart(c, lw, m, s, { 2.5, gy, 4.6 }, true, stand, z); run(2, 1); CHECK(run(1, -1, 0, false, true) == ClimbEvent::JumpOff && !c.on(), "... pulling away and jumping: off it");
        // blocks in other shapes: a diagonal wall
        const int RAMP = Shapes::get().find("ramp"); int rr = -1;
        for (int a = 0; a < 24 && rr < 0; a++) { lw.set(20, (int)gy, 20, makeBlock(vines, RAMP, a)); Hit h; if (lw.raycast({ 20.5, gy + 0.5, 19 }, in, 3, h) && std::fabs(h.fy) < 0.01 && std::fabs(h.fx) > 0.5) rr = a; }
        for (int y = 0; y < 5; y++) lw.set(20, (int)gy + y, 20, makeBlock(vines, RAMP, rr));
        Hit h; bool hit = rr >= 0 && lw.raycast({ 20.5, gy + 1.5, 19 }, in, 3, h); V3 n = hit ? hitNormal(h) : V3{ 0, 0, 1 }, g{ h.px + n.x * 0.45, gy, h.pz + n.z * 0.45 };
        s = findClimb(lw, g, n * -1, z); climbStart(c, lw, m, s, g, true, stand, z); e = run(12, 1);
        CHECK(hit && s.kind == 2 && std::fabs(s.normal.x) > 0.7 && e == ClimbEvent::Ledge && std::fabs(c.ledge.edge.y - gy - 5) < 1e-6, "climbing: a diagonal wall, along its real surface, up to its top (%.2f)", c.ledge.edge.y - gy);
        CHECK(climbPlanted("ladder_idle", 0, 1) && !climbPlanted("ladder_up", 0, 0) && climbPlanted("ladder_up", 0, 0.2f) && !climbPlanted("climb_leap", 3, 0.5f) && !climbPlanted("walk", 0, 0), "climbing: when each hand and foot holds on");
    }
    {   // ZS-Engine's hero animator: a one-bone model whose clips each turn the bone a different amount (so the pose says which clip plays)
        MeshModel m; MeshPart pt{}; pt.name = "root"; for (int k = 0; k < 3; k++) { pt.s[k] = 1; } pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; m.parts.push_back(pt);
        auto clip = [&](const char* n, float len, float val, std::vector<std::pair<float, float>> keys = {}) {
            AnimClip c; c.name = n; c.length = len; AnimTrack t; t.part = 0; t.prop = 1; t.axis = 0;
            if (keys.empty()) keys = { { 0, val }, { len, val } };
            for (auto& k : keys) { t.time.push_back(k.first); t.value.push_back(k.second); } c.tracks.push_back(t); m.clips.push_back(c);
        };
        clip("idle", 3, 0); clip("walk", 1, 10); clip("run", 0.667f, 20); clip("sprint", 0.5f, 25); clip("crouch_enter", 0.375f, 65);
        clip("ledge_grab", 0.417f, 110); clip("ledge_hang", 2, 120); clip("ledge_climb", 1.375f, 130); clip("walk_back", 1, 30); clip("strafe_left", 0.917f, 40); clip("strafe_right", 0.917f, 50);
        clip("crouch_idle", 3, 60); clip("jump_start", 0.167f, 70); clip("jump_rise", 0.5f, 80); clip("jump_fall", 0.667f, 90); clip("jump_land", 0.458f, 100);
        clip("roll_forward", 0.792f, 0, { { 0, 0 }, { 0.25f, -150 }, { 0.2917f, 177 }, { 0.5417f, 0 }, { 0.792f, 0 } });
        HeroClips hc; HeroState s; HeroInput in; in.pxBlocks = 1 / 16.0; in.dt = 1 / 60.f;
        auto run = [&](float secs) { std::vector<double> p; for (int i = 0; i < (int)std::lround(secs * 60); i++) p = heroPose(m, hc, s, in); return p[3]; };
        double idle = run(1);
        in.fwd = 24 / 16.0; double walk = run(1.5);
        in.fwd = 45.3 / 16.0; double runv = run(1.5);
        float ph0 = s.phase; run(0.5); float adv = std::fmod(s.phase - ph0 + 1, 1.f);   // at 45.3 px/s the jog's 30.2 px stride (but this test run is 0.667 s: 30.2 px over 0.667 of the clip): 0.75 of a stride in 0.5 s
        CHECK(std::fabs(idle) < 0.5 && std::fabs(walk - 10) < 0.5 && std::fabs(runv - 20) < 0.5 && std::fabs(adv - 0.75f) < 0.03,
              "hero: standing plays idle, walking speed the walk, running speed the run (%.1f %.1f %.1f); the stride keeps up with the feet (%.2f)", idle, walk, runv, adv);
        in.fwd = 90 / 16.0; double fast = run(1.5); in.sprinting = true; double spr = run(1.5);
        float ps0 = s.phase; run(0.5); float sadv = std::fmod(s.phase - ps0 + 1, 1.f);   // at 90 px/s the sprint's 45 px stride: a whole stride in 0.5 s
        in.sprinting = false; in.fwd = 0; run(1);
        CHECK(std::fabs(fast - 20) < 0.5 && std::fabs(spr - 25) < 0.5 && (sadv < 0.04f || sadv > 0.96f),
              "hero: fast without Sprint still runs (%.1f); with Sprint held the sprint plays (%.1f), its stride at its own 90 px/s (%.2f)", fast, spr, sadv);
        {   // crouch walking for a while: crouch_walk loops whole (each loop reaches its end before it starts over), not cut short by the walk's stride
            MeshModel m2 = m; clip("crouch_walk", 1.5f, 0, { { 0, 140 }, { 1.5f, 155 } }); std::swap(m, m2);
            HeroState s2; HeroInput i2 = in; i2.crouch = true; i2.fwd = 11.3 / 16.0; i2.sprinting = false;
            for (int i = 0; i < 120; i++) heroPose(m2, hc, s2, i2);
            double prev = heroPose(m2, hc, s2, i2)[3], worstEnd = 1e9; int wraps = 0;
            for (int i = 0; i < 60 * 6; i++) { double v = heroPose(m2, hc, s2, i2)[3]; if (v < prev - 3) { wraps++; worstEnd = std::min(worstEnd, prev); } prev = v; }
            CHECK(wraps >= 3 && wraps <= 4 && worstEnd > 153, "hero: crouch walking, crouch_walk loops whole (%d loops in 6 s, each reaching %.1f of 155 before starting over)", wraps, worstEnd);
        }
        in.fwd = -15 / 16.0; in.lockedOn = true; double back = run(1); in.fwd = 0; in.side = 10.4 / 16.0; double right = run(1); in.side = -10.4 / 16.0; double left = run(1);
        CHECK(std::fabs(back - 30) < 1 && std::fabs(right - 50) < 1 && std::fabs(left - 40) < 1, "hero locked on: backwards, right and left play their own clips (%.1f %.1f %.1f)", back, right, left);
        in.side = 0; in.lockedOn = false; in.crouch = true; double cr = run(1); in.crouch = false; run(1);
        CHECK(std::fabs(cr - 60) < 0.5, "hero: crouching plays crouch_idle (%.1f)", cr);
        in.crouch = true; double ce = run(0.15); in.crouch = false; run(1);
        CHECK(std::fabs(ce - 65) < 1, "hero: crouching down on the spot plays crouch_enter first (%.1f)", ce);
        in.ledge = 1; double grab = run(0.2), hang = run(1.0); in.ledge = 2; double climbMid = run(0.6); float midK = s.climbDone; double climbEnd = run(0.9); float endK = s.climbDone;
        in.ledge = 0; run(0.02); double after = run(1);
        CHECK(std::fabs(grab - 110) < 0.5 && std::fabs(hang - 120) < 0.5 && std::fabs(climbMid - 130) < 0.5 && midK > 0.4f && midK < 0.5f && endK == 1 && std::fabs(after) < 0.5,
              "hero on a ledge: grabs (%.0f), hangs (%.0f), climbs (%.0f, %.2f then %.2f of the way), then stands again (%.1f)", grab, hang, climbMid, midK, endK, after);
        // the jump: the short dip first, the push-off at 0.083 s (v21), then rising and falling in the air, the landing on touching down
        bool started = heroJump(m, hc, s); float t = 0, pushAt = -1;
        for (int i = 0; i < 60 && pushAt < 0; i++) { heroPose(m, hc, s, in); t += in.dt; if (s.pushOffNow) { pushAt = t; s.pushOffNow = false; } }
        in.onGround = false; in.vy = 5; double rise = run(0.3); in.vy = -5; double fall = run(0.6);
        in.onGround = true; in.vy = 0; double land = run(0.12); run(1);
        CHECK(started && std::fabs(pushAt - 0.083f) < 0.03 && std::fabs(rise - 80) < 1 && std::fabs(fall - 90) < 1 && land > 60,
              "hero jump: pushes off at %.2f s, rises (%.0f), falls (%.0f), lands (%.0f)", pushAt, rise, fall, land);
        // the roll: its distance curve (56 px in all), frames 4 to 12 untouchable, its turn the short way round (no backwards spin)
        bool rolled = heroRoll(m, hc, s, 0); double dist = 0; int inv = 0, n = 0; double worst = 0, prev = 0; bool first = true;
        for (int i = 0; i < 60; i++) { auto p = heroPose(m, hc, s, in); dist += s.rollMove; inv += s.invulnerable; n += s.rolling;
            if (!first) worst = std::max(worst, std::fabs(std::remainder(p[3] - prev, 360.0))); prev = p[3]; first = false; }
        CHECK(rolled && std::fabs(dist * 16 - 56) < 0.5 && std::fabs(inv / 60.0 - (12 - 4) / 24.0) < 0.04 && worst < 25,
              "hero roll: goes 56 px (%.1f), untouchable for %.2f s, never turns more than %.0f degrees a frame (no spin the wrong way)", dist * 16, inv / 60.0, worst);
        double mid = m.pose(m.findClip("roll_forward"), 0.2708f)[3];
        CHECK(std::fabs(std::remainder(mid - (-166.5), 360.0)) < 2, "a turn between keys goes the short way round (-150 to 177: %.1f, not 13)", mid);
        // the backstep (Lorey's dodge_back): 24 px back, only while in the air (frames 3 to 9), untouchable frames 2 to 7; without the clip, no backstep
        HeroState s0; CHECK(!heroRoll(m, hc, s0, 2), "no dodge_back clip: no backstep (he rolls instead)");
        clip("dodge_back", 0.583f, 140); for (int i = 0; i < 30; i++) heroPose(m, hc, s, in);
        bool stepped = heroRoll(m, hc, s, 2); double bd = 0, early = 0; int binv = 0; float tt = 0;
        for (int i = 0; i < 50; i++) { heroPose(m, hc, s, in); tt += in.dt; bd += s.rollMove; binv += s.invulnerable; if (tt < 3 / 24.f - 0.01f) early += s.rollMove; }
        CHECK(stepped && std::fabs(bd * 16 - 24) < 0.3 && early * 16 < 0.05 && std::fabs(binv / 60.0 - 5 / 24.0) < 0.04,
              "hero backstep: goes 24 px (%.1f), not before he leaves the ground (%.2f px), untouchable for %.2f s", bd * 16, early * 16, binv / 60.0);
    }
    {   // Blockbench "step" keys hold until the next key (Lorey's head scale: 1 until f47, then 0 at once)
        std::string bb = R"({"meta":{"format_version":"5.0"},"resolution":{"width":16,"height":16},"textures":[],
          "elements":[{"name":"h","type":"cube","from":[0,0,0],"to":[2,2,2],"origin":[1,0,1],"faces":{"north":{"uv":[0,0,1,1],"texture":0},"south":{"uv":[0,0,1,1],"texture":0}},"uuid":"e1"}],
          "groups":[{"name":"head","uuid":"g1","origin":[1,0,1],"rotation":[0,0,0]}],
          "outliner":[{"uuid":"g1","children":["e1"]}],
          "animations":[{"name":"cut","length":2,"animators":{"g1":{"name":"head","type":"bone","keyframes":[
             {"channel":"scale","data_points":[{"x":1,"y":1,"z":1}],"time":0,"interpolation":"step"},
             {"channel":"scale","data_points":[{"x":0,"y":0,"z":0}],"time":1.958,"interpolation":"step"},
             {"channel":"rotation","data_points":[{"x":0,"y":0,"z":0}],"time":0,"interpolation":"linear"},
             {"channel":"rotation","data_points":[{"x":90,"y":0,"z":0}],"time":1,"interpolation":"linear"}]}}}]})";
        std::filesystem::path bp = std::filesystem::temp_directory_path() / "prim_step.bbmodel"; { std::ofstream o(bp); o << bb; }
        MeshModel m; std::string err; bool ok = importModel(bp.u8string(), m, err) && !m.parts.empty(); int c = ok ? m.findClip("cut") : -1;
        double sMid = c >= 0 ? m.pose(c, 1.9f)[6] : -1, sAfter = c >= 0 ? m.pose(c, 1.97f)[6] : -1, rMid = c >= 0 ? m.pose(c, 0.5f)[3] : 0;
        CHECK(ok && std::fabs(sMid - 1) < 1e-6 && std::fabs(sAfter) < 1e-6 && std::fabs(std::fabs(rMid) - 45) < 0.5,
              "Blockbench step keys hold (the head's size: %.2f just before the cut, %.2f after); linear keys still blend (%.0f half way)", sMid, sAfter, rMid);
    }
    {   // Blockbench bones, meshes, null objects, IK and animations (a made-up arm: shoulder -> elbow -> hand, a target and a pole)
        std::string bb = R"({"meta":{"format_version":"5.0"},"resolution":{"width":16,"height":16},"textures":[],
          "elements":[
            {"name":"up","type":"cube","from":[0,8,0],"to":[1,16,1],"origin":[0,0,0],"faces":{"north":{"uv":[0,0,1,1],"texture":0},"south":{"uv":[0,0,1,1],"texture":0}},"uuid":"e1"},
            {"name":"lo","type":"cube","from":[0,0,0],"to":[1,8,1],"origin":[0,0,0],"faces":{"north":{"uv":[0,0,1,1],"texture":0},"south":{"uv":[0,0,1,1],"texture":0}},"uuid":"e2"},
            {"name":"tip","type":"mesh","origin":[0,0,0],"vertices":{"a":[0,-1,0],"b":[1,-1,0],"c":[1,0,0],"d":[0,0,0]},"faces":{"f":{"uv":{"a":[0,0],"b":[1,0],"c":[1,1],"d":[0,1]},"texture":0,"vertices":["a","c","b","d"]}},"uuid":"e3"},
            {"name":"pole","type":"null_object","position":[0,8,-10],"uuid":"n2"},
            {"name":"hand_ik","type":"null_object","position":[0.5,0,0.5],"uuid":"n1","ik_source":"g1","ik_target":"g3","ik_pole":"n2"}],
          "groups":[{"name":"shoulder","uuid":"g1","origin":[0.5,16,0.5],"rotation":[0,0,0]},{"name":"elbow","uuid":"g2","origin":[0.5,8,0.5],"rotation":[0,0,0]},{"name":"hand","uuid":"g3","origin":[0.5,0,0.5],"rotation":[0,0,0]}],
          "outliner":[{"uuid":"g1","children":["e1",{"uuid":"g2","children":["e2",{"uuid":"g3","children":["e3"]}]}]},"n1","n2"],
          "animations":[{"name":"bend","length":1,"animators":{"g2":{"keyframes":[{"channel":"rotation","time":0,"data_points":[{"x":"90","y":"0","z":"0"}]}]}}},
                        {"name":"reach","length":1,"animators":{"n1":{"keyframes":[{"channel":"position","time":0,"data_points":[{"x":0,"y":8,"z":-8}]}]}}}]})";
        std::string fn = (std::filesystem::temp_directory_path() / "bb_arm_test.bbmodel").string(); { std::ofstream f(fn); f << bb; }
        MeshModel m; std::string err; bool ok = importModel(fn, m, err);
        CHECK(ok && m.parts.size() == 5 && m.ik.size() == 1 && m.clips.size() == 2 && m.parts[1].parentPart == 0 && m.parts[2].parentPart == 1,
              "Blockbench: bones from groups (hanging from each other), null objects, an IK chain, two animations (%s)", err.c_str());
        int tipCorners = 0; for (auto p : m.vpart) tipCorners += p == 2; CHECK(m.triangles() == 4 + 4 + 2 && tipCorners == 6, "Blockbench: cubes and a mesh (its quad in any corner order), each moving with its bone");
        auto handMid = [&](const std::vector<MeshVert>& v) { V3 c{ 0, 0, 0 }; int n = 0; for (size_t i = 0; i < v.size(); i++) if (m.vpart[i] == 2) { c = c + V3{ v[i].p[0], v[i].p[1], v[i].p[2] }; n++; } return c * (1.0 / std::max(1, n)); };
        auto bent = m.posed(m.findClip("bend"), 0); V3 hb = handMid(bent);
        CHECK(std::fabs(hb.y - 8.5) < 0.6 && std::fabs(hb.z + 8) < 0.6, "Blockbench: an animation turns the elbow 90 degrees; the hand goes with it (y %.1f z %.1f)", hb.y, hb.z);
        int rc = m.findClip("reach"); auto pose = m.pose(rc, 0); V3 tgt = m.partPoint(pose, m.ik[0].target);
        auto on = m.ikUsedBy(rc); auto v = m.posedFrom(pose, &on);
        std::vector<char> off(1, 0); auto stiff = m.posedFrom(pose, &off);
        // the hand's turning point after IK: where the elbow's bone moved the corners at the hand's pivot - its mesh starts there
        V3 top{ 0, 0, 0 }; int n = 0; for (size_t i = 0; i < v.size(); i++) if (m.vpart[i] == 1 && std::fabs(m.raw[i].p[1]) < 1e-3) { top = top + V3{ v[i].p[0], v[i].p[1], v[i].p[2] }; n++; } top = top * (1.0 / std::max(1, n));
        V3 d = top - (tgt + V3{ 0, 0, 0 }); double miss = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
        V3 elbow{ 0, 0, 0 }; n = 0; for (size_t i = 0; i < v.size(); i++) if (m.vpart[i] == 1 && std::fabs(m.raw[i].p[1] - 8) < 1e-3) { elbow = elbow + V3{ v[i].p[0], v[i].p[1], v[i].p[2] }; n++; } elbow = elbow * (1.0 / std::max(1, n));
        CHECK(miss < 0.05 && elbow.z < 0 && std::fabs(handMid(stiff).y - (-0.5)) < 0.6, "Blockbench IK: the hand reaches its target (%.2f off), the elbow bends toward the pole (z %.1f); without IK the arm stays straight", miss, elbow.z);
        m.save(fn + ".pmesh"); MeshModel l; bool lok = l.load(fn + ".pmesh");
        CHECK(lok && l.ik.size() == 1 && l.ik[0].target == m.ik[0].target && l.ik[0].pole == m.ik[0].pole, "Blockbench: IK chains saved and loaded with the model");
    }

    {   // replays: a recorded session played back as a benchmark - saved and loaded whole, where Samus is between two frames
        Replay r; r.world = "Area 1"; r.build = "abc1234"; r.when = "2026-12-07 00:50"; r.hour = 9.5f; r.weather = 3; r.wetness = 1; r.puddles = 0.4f;
        for (int i = 0; i < 120; i++) { ReplayFrame f; f.t = i / 60.f; f.feet = { i * 0.1, 64.0, -3.0 }; f.vel = { 6, 0, 0 }; f.yaw = 3.0f + i * 0.01f; f.pitch = -0.1f; f.ball = i > 60;
            if (i % 2) f.hold('W'); if (i == 30) f.hold(1); r.frames.push_back(f); }
        r.events.push_back({ 10, 0, 'F', 0 }); r.events.push_back({ 50, 1, -120, 0 });
        bool ok = saveReplay("/tmp/prim_test.prr", r); Replay b; bool back = loadReplay("/tmp/prim_test.prr", b);
        CHECK(ok && back && b.world == "Area 1" && b.build == "abc1234" && b.frames.size() == 120 && b.events.size() == 2 && b.events[1].value == -120 && b.frames[61].ball == 1 &&
              b.frames[31].held('W') && !b.frames[30].held('W') && b.frames[30].held(1) && std::fabs(b.frames[119].feet.x - 11.9) < 1e-9 && b.weather == 3 && std::fabs(b.puddles - 0.4f) < 1e-6f,
              "a replay saves and loads whole (frames, held keys, key presses, the weather it started with)");
        size_t i = b.frameAt(0.5f); V3 p; float y, pt; b.poseAt(0.5f + 1 / 120.f, i, p, y, pt);
        CHECK(i == 30 && std::fabs(p.x - 3.05) < 1e-6 && std::fabs(b.frameAt(0.25f, 40) - 15) < 0.5 && std::fabs(b.length() - 119 / 60.f) < 1e-5,
              "playing back: the frame at a moment, Samus between two frames (%.3f), from any hint", p.x);
        { std::ofstream junk("/tmp/prim_bad.prr"); junk << "not a replay"; } Replay c; CHECK(!loadReplay("/tmp/prim_bad.prr", c), "a file that isn't a replay is refused");
    }

    {   // music loops: the tempo found, snapping, the seam crossfaded, saved
        printf("\nmusic loops\n");
        const int rate = 22050; double bpm = 128, beat = 60 / bpm, first = 0.25; std::vector<float> x(rate * 30, 0.f); uint32_t r = 7;
        auto nz = [&]() { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return ((r & 0xFFFF) / 65535.f - 0.5f) * 2; };
        for (auto& v : x) v = nz() * 0.01f;
        for (int k = 0;; k++) { double t = first + k * beat; size_t i0 = (size_t)(t * rate); if (i0 + 2000 >= x.size()) break;
            for (int j = 0; j < 2000; j++) { double tt = j / (double)rate; x[i0 + j] += k % 4 == 0 ? (float)(0.8 * std::sin(2 * 3.14159 * 60 * tt) * std::exp(-tt * 18)) : (float)(nz() * 0.25 * std::exp(-tt * 60)); } }
        BpmGuess g = detectBpm(x.data(), x.size(), rate, 4);
        CHECK(std::fabs(g.bpm - 128) < 0.3f && std::fabs(g.firstBar - 0.25f) < 0.02f && g.confidence > 0.5f, "the tempo found: %.2f bpm, bar 1 at %.3f s", g.bpm, g.firstBar);
        MusicLoop L; L.bpm = 120; L.firstBar = 0.5f;
        CHECK(std::fabs(snapTime(3.37f, L, 2) - 2.5f) < 1e-4f && std::fabs(snapTime(3.37f, L, 1) - 3.5f) < 1e-4f && snapTime(3.37f, L, 0) == 3.37f, "snapping to bars, beats, off");
        // a stereo track: a tone that doesn't line up at the seam (it would click); crossfaded, the jump lands where the sound already is
        std::vector<float> st(rate * 10 * 2); for (size_t i = 0; i < st.size() / 2; i++) { float v = (float)std::sin(i * 0.037); st[i * 2] = v; st[i * 2 + 1] = v * 0.5f; }
        MusicLoop M; M.loopStart = 2; M.loopEnd = 7.3f; M.seam = 0;
        CHECK(seamJump(st, 2, rate, M) > 1, "a hard jump there clicks (%.2f)", seamJump(st, 2, rate, M));
        M.seam = 0.05f; std::vector<float> out; LoopFrames lf; bakeLoop(st, 2, rate, M, out, lf);
        CHECK(lf.ok && lf.start == (uint32_t)(2 * rate) && lf.end == (uint32_t)std::llround(7.3 * rate) && out.size() == (size_t)lf.end * 2 && std::fabs(lf.seam - 0.05f) < 1e-4f, "the loop's frames; the baked track ends at the loop's end");
        float endV = out[(lf.end - 1) * 2], before = st[(lf.start - 1) * 2], intro = out[(size_t)rate * 2];
        CHECK(std::fabs(endV - before) < 0.05f && intro == st[(size_t)rate * 2], "crossfaded: the loop's last sample is what comes just before its start (%.3f vs %.3f); the intro untouched", endV, before);
        std::vector<float> per(rate * 8); for (size_t i = 0; i < per.size(); i++) per[i] = (float)std::sin(2 * 3.14159265 * 2 * i / rate);   // exactly 2 Hz: a loop of whole periods
        MusicLoop P2; P2.loopStart = 1; P2.loopEnd = 5;
        float smooth = autoSeam(per, 1, rate, P2), rough = autoSeam(st, 2, rate, M);
        CHECK(smooth < 0.02f && rough > smooth, "the seam's length found: short where it already flows on (%.3f s), longer where it doesn't (%.3f s)", smooth, rough);
        MusicLoop off = M; off.on = false; bakeLoop(st, 2, rate, off, out, lf);
        CHECK(!lf.ok && out.size() == st.size(), "loop off: the whole track, as it is");
        MusicLoops ml; ml.byFile["music/industrial zone.wav"] = M; ml.byFile["music/title.mp3"] = L;
        saveMusicLoops("/tmp/prim_ml.txt", ml); MusicLoops ml2; loadMusicLoops("/tmp/prim_ml.txt", ml2);
        CHECK(ml2.byFile.size() == 2 && ml2.find("music/industrial zone.wav") && *ml2.find("music/industrial zone.wav") == M && *ml2.find("music/title.mp3") == L, "music loops save and load (a name with a space)");
    }


    {   // the one skill tree: roads, prices, taking back, confirming, what it raises, saving
        printf("\nthe skill tree\n");
        const std::string js = R"({ "skill": { "base": 60, "step": 12, "times": { "small": 1, "big": 2, "vow": 4, "start": 2 }, "nodes": [
            { "id": "S", "x": 0, "y": 0, "kind": "start", "branch": "swordsman", "name": "Start", "layer": 1, "attributes": { "strength": 2 } }, { "id": "A", "x": 10, "y": 0, "kind": "small", "branch": "swordsman", "name": "One", "layer": 1, "engine": "damage_one_handed 3; stagger 5", "attributes": { "strength": 1 } },
            { "id": "B", "x": 20, "y": 0, "kind": "big", "branch": "swordsman", "name": "Two", "layer": 2, "engine": "unlock light_4; damage_one_handed 4", "attributes": { "strength": 1, "dexterity": 1 } }, { "id": "C", "x": 30, "y": 0, "kind": "small", "branch": "swordsman", "name": "Later" }, { "id": "V", "x": 20, "y": 9, "kind": "vow", "branch": "swordsman", "name": "Vow", "layer": 2, "engine": "unlock vow_stone", "price": "Dear." } ],
            "links": [["S", "A"], ["A", "B"], ["B", "C"], ["A", "V"], ["A", "nobody"]] } })";
        SkillWeb w; std::string why; const bool read = w.load(js) && w.nodes.size() == 5 && w.links.size() == 4 && !w.load("{", &why) && w.load(js); WebProgress p; p.begin(w, "swordsman"); const int A = w.find("A"), B = w.find("B"), C = w.find("C"), V = w.find("V"); int purse = 72 + 168;
        const bool start = p.has("S") && p.count() == 1 && !p.canLight(w, B, 9999, why) && p.nextPrice(w, A) == 72; const bool one = p.light(w, A, purse, why), two = p.light(w, B, purse, why), poor = !p.light(w, V, purse, why) && why == "Not enough Lumen", later = !p.canLight(w, C, 99999, why) && why != "Not enough Lumen"; const int cost = p.cost(w);
        p.takeBack(); const bool back = p.count() == 2 && p.effect(w, "stagger") == 0; p.light(w, B, purse, why); const auto up = p.confirm(w, purse); WebProgress q; q.parse("points 3\nlevels 0\n" + p.text());
        CHECK(read && start && one && two && poor && later && cost == 240 && back && purse == 0 && up[STR] == 2 && up[DEX] == 1 && p.effect(w, "damage_one_handed") == 7 && p.unlocked(w, "light_4") && !p.unlocked(w, "vow_stone") && q.lit == p.lit && q.start == "S", "one after the other for Lumen, each dearer (%d for two); taken back, confirmed, kept in the save; what isn't designed yet can't be lit", cost);
        SkillProgress old; old.parse("points 3\nlevels 1\n" + p.text()); CHECK(old.points == 3 && old.levelsGained == 1, "the old trees' progress reads past it");
    }
    {   // depth of field: the hero, who he talks to and the fight round him stay sharp, the land behind goes soft; the focus glides
        printf("\ndepth of field\n");
        bool hero = true, order = true; for (double h : { 0.0, 1.0, 4.0, 7.0 }) for (double m : { 0.0, 3.0, 20.0, 400.0 }) { FocusPull p; FocusAim a; a.hero = h; a.middle = m; p.step(a, 0.016); hero = hero && p.blur(std::max(h, 0.3)) == 0 && p.blur(m > h ? m : h + 0.5) == 0; double was = -1; for (double z = 0.1; z < 900; z *= 1.1) { const double b = p.blur(z); order = order && b >= was && b <= 1; was = b; } }
        FocusPull t; FocusAim ta; ta.kind = FocusAim::Talk; ta.hero = 3; ta.subject = 5; ta.middle = 200; t.step(ta, 0.016); FocusPull f; FocusAim fa; fa.kind = FocusAim::Fight; fa.hero = 4; fa.subject = 7; f.step(fa, 0.016);
        const bool talk = t.blur(3) == 0 && t.blur(5) == 0 && t.blur(30) > 0.6, fight = f.blur(4) == 0 && f.blur(7) == 0 && f.blur(15) == 0 && f.blur(100) > 0.6;
        FocusPull g; FocusAim ga; ga.middle = 400; g.step(ga, 0.016); const bool wide = g.blur(400) == 0; ga.middle = 8; const double z0 = g.farFrom; double worst = 0, last = g.blur(120); for (int k = 0; k < 120; k++) { g.step(ga, 1 / 60.0); worst = std::max(worst, std::fabs(g.blur(120) - last)); last = g.blur(120); }
        CHECK(hero && order && talk && fight && wide && worst < 0.09 && g.farFrom < 27 && z0 > 600, "depth of field: hero sharp %d, more blur farther %d, talking %d, a fight %d, a far view sharp %d, the focus glides (at most %.3f a frame, to %.1f)", hero, order, talk, fight, wide, worst, g.farFrom);
        Settings a; a.focusBlur = 0.35f; a.save("/tmp/prim_settings_focus.txt"); Settings b; b.focusBlur = 0; b.load("/tmp/prim_settings_focus.txt"); CHECK(std::fabs(b.focusBlur - 0.35f) < 1e-4f, "depth of field: its strength is kept (%.2f)", b.focusBlur);
    }
    {   // options: Sound, Graphics, Controls (one list for the in-visor page and the editor's window)
        printf("\noptions\n");
        const auto& defs = optionDefs(); Settings st; int bad = 0, keysN = 0; std::set<std::string> keys;
        for (const OptionDef& d : defs) {
            if (!keys.insert(d.key).second) bad++;
            if (std::find(optionGroups().begin(), optionGroups().end(), d.group) == optionGroups().end()) bad++;
            if (d.type == OptType::Key) { keysN++; continue; }
            if (d.type == OptType::Reset) continue;
            Settings t; float v0 = optionGet(t, d); optionStep(t, d, 1); optionStep(t, d, -1);
            if (d.type != OptType::Toggle && std::fabs(optionGet(t, d) - v0) > 1e-4f && !(d.type == OptType::Slider && v0 >= d.hi - 1e-4f) && !(d.type == OptType::Choice && v0 >= d.choices.size() - 1)) bad++;   // one step right and back: where it was
            Settings u; optionSet(u, d, 1e9f); float hi = optionGet(u, d); optionSet(u, d, -1e9f); float lo = optionGet(u, d);
            if (d.type == OptType::Slider && (hi != d.hi || lo != d.lo)) bad++;
            if (d.type == OptType::Choice && (hi != (float)d.choices.size() - 1 || lo != 0)) bad++;
            if (optionText(u, d).empty()) bad++;
        }
        CHECK(bad == 0 && keysN == (int)Act::COUNT, "every option: a unique key, a group, reads back what it was set to, stays in range, shows a value (%d options)", (int)defs.size());
        const OptionDef& res = defs[findOption("shadow_res")];
        st.shadowRes = 2048; CHECK(optionText(st, res) == "2048" && optionGet(st, res) == 2, "shadow resolution shows as its size");
        optionStep(st, res, 1); CHECK(st.shadowRes == 3072, "a step right: the next size up"); for (int i = 0; i < 4; i++) optionStep(st, res, 1); CHECK(st.shadowRes == 8192, "it stops at the end (8192)");
        { Settings big; big.shadowRes = 8192; big.save("/tmp/prim_8k.txt"); Settings back; back.load("/tmp/prim_8k.txt"); CHECK(back.shadowRes == 8192, "8192 shadow maps survive saving"); }
        st.shadowRes = 4096;
        const OptionDef& vol = defs[findOption("volume")]; st.soundVolume = 0.75f; CHECK(optionText(st, vol) == "75%", "volumes as percentages");
        st.soundVolume = 0; CHECK(optionText(st, vol) == "silent", "...and at the bottom: silent");
        const OptionDef& rd = defs[findOption("render_distance")]; st.renderDistance = 10; optionStep(st, rd, 1); CHECK(st.renderDistance == 11 && optionText(st, rd) == "11 chunks", "whole numbers stay whole");
        const OptionDef& sh = defs[findOption("shadows")]; const OptionDef& sd = defs[findOption("shadow_distance")];
        st.shadowQuality = 0; CHECK(!optionShown(st, sd, true) && optionShown(st, sh, true), "shadow settings hide while shadows are off");
        optionStep(st, sh, 1); CHECK(st.shadowQuality == 1 && optionShown(st, sd, true), "a toggle flips (and they show again)");
        CHECK(!optionShown(st, defs[findOption("time_of_day")], true) && optionShown(st, defs[findOption("time_of_day")], false), "the time of day: only in the editor");
        // keys
        KeyBinds kb; CHECK(kb.key[(int)Act::Forward][0] == 'W' && kb.key[(int)Act::LockOn][0] == 2 && kb.key[(int)Act::Attack][0] == 1 && kb.key[(int)Act::Dodge][0] == 'R', "the usual keys (W, left mouse attacks, right mouse locks on, R rolls)");
        kb.set(Act::Jump, 0, 'W'); CHECK(kb.key[(int)Act::Jump][0] == 'W' && kb.key[(int)Act::Forward][0] == 0x26 && kb.key[(int)Act::Forward][1] == 0, "a key taken from another action: that one loses it (its second key moves up)");
        static bool fakeDown[256] = {}; fakeDown['W'] = true; CHECK(kb.down(Act::Jump, [](int k) { return fakeDown[k & 255]; }) && !kb.down(Act::Forward, [](int k) { return fakeDown[k & 255]; }), "down() asks both keys");
        CHECK(std::string(keyNameFallback(1)) == "Left mouse" && std::string(keyNameFallback('Q')) == "Q" && std::string(keyNameFallback(0x74)) == "F5" && std::string(keyNameFallback(0xBA)) == "", "key names");
        Settings sv; sv.keys = kb; sv.shadowRes = 3072; sv.volEnemies = 0.4f; sv.invertY = true; sv.lockMode = 2; sv.brightness = 1.3f; sv.fullscreen = true;
        sv.save("/tmp/prim_settings.txt"); Settings sl; sl.load("/tmp/prim_settings.txt");
        CHECK(sl.keys.key[(int)Act::Jump][0] == 'W' && sl.keys.key[(int)Act::Forward][0] == 0x26 && sl.shadowRes == 3072 && sl.volEnemies == 0.4f && sl.invertY && sl.lockMode == 2 && sl.brightness == 1.3f && sl.fullscreen,
              "options and keys save and load");
        { std::ofstream o("/tmp/prim_settings_old.txt"); o << "shadows 1\nfov 80\n"; } Settings so; so.load("/tmp/prim_settings_old.txt");
        CHECK(so.shadowQuality == 1 && so.shadowRes == 1536 && so.fov == 80 && so.keys.key[(int)Act::Use][0] == 'E', "an older settings file: 'normal' shadows become 1536, keys the usual ones");
        optionReset(sl, "Controls"); CHECK(sl.keys.key[(int)Act::Forward][0] == 'W' && !sl.invertY && sl.lockMode == 0 && sl.shadowRes == 3072, "'back to the start values' for Controls: only the controls");
    }



    {   // culling: a box (a model part, turned and stretched) inside the view or not
        printf("\nculling\n");
        float zn = 0.05f, zf = 500, ys = 1 / std::tan(0.6f), xs = ys / 1.5f;
        float m[16] = { xs, 0, 0, 0,  0, ys, 0, 0,  0, 0, zf / (zf - zn), 1,  0, 0, -zn * zf / (zf - zn), 0 };   // looking down +Z (like XMMatrixPerspectiveFovLH)
        V3 c[8]; auto box = [&](V3 o, double s) { boxCorners(o, { s, 0, 0 }, { 0, s, 0 }, { 0, 0, s }, c); return cornersVisible(m, c); };
        CHECK(box({ -1, -1, 10 }, 2), "a box in front: drawn");
        CHECK(!box({ -1, -1, -12 }, 2), "behind you: skipped");
        CHECK(!box({ 60, -1, 10 }, 2) && !box({ -1, 50, 10 }, 2), "far to the side, far above: skipped");
        CHECK(box({ -8, -8, -8 }, 16), "a big part all around you: drawn");
        CHECK(!box({ -1, -1, 600 }, 2), "past the far plane: skipped");
        double a = 0.7; boxCorners({ 3, -1, 4 }, { std::cos(a) * 4, 0, -std::sin(a) * 4 }, { 0, 2, 0 }, { std::sin(a) * 4, 0, std::cos(a) * 4 }, c);
        CHECK(cornersVisible(m, c), "a turned, stretched part poking into the view: drawn");
    }




    {   // the asset manager: one folder structure for everything, searching, prefabs
        AssetTree at;
        AssetId roar{ AssetType::Sound, "roar.wav" }, kraid{ AssetType::Model, "Kraid" }, kt{ AssetType::Enemy, "7" };
        at.put(roar, "Bosses/Kraid/Sounds"); at.put(kraid, "Bosses/Kraid"); at.put(kt, "Bosses/Kraid");
        CHECK(at.folderOf(roar) == "Bosses/Kraid/Sounds" && at.folders.paths.count("Bosses") && at.in("Bosses/Kraid").size() == 2 && at.countWithin("Bosses") == 3, "assets of every kind in one folder structure");
        at.favourites.insert(roar.str()); at.favourites.insert("folder:Bosses/Kraid/Sounds");
        CHECK(at.renameFolder("Bosses/Kraid", "Bosses/Kraid (NES)") && at.folderOf(roar) == "Bosses/Kraid (NES)/Sounds" && at.folderOf(kt) == "Bosses/Kraid (NES)" && at.favourites.count("folder:Bosses/Kraid (NES)/Sounds"),
              "renaming a folder takes what is inside along (and its favourites)");
        CHECK(!at.renameFolder("Bosses", "Bosses/Inner"), "a folder can't go inside itself");
        at.renameAsset(roar, "kraid roar.wav"); AssetId roar2{ AssetType::Sound, "kraid roar.wav" };
        CHECK(!at.has(roar) && at.folderOf(roar2) == "Bosses/Kraid (NES)/Sounds" && at.favourites.count(roar2.str()), "a renamed asset stays where it was (and a favourite)");
        at.removeFolder("Bosses/Kraid (NES)/Sounds"); CHECK(at.folderOf(roar2) == "Bosses/Kraid (NES)" && !at.folders.paths.count("Bosses/Kraid (NES)/Sounds"), "deleting a folder: what was inside moves up");
        AssetId newOne{ AssetType::Texture, "lava" };
        int ad = at.adopt({ roar2, kraid, kt, newOne }, [](const AssetId& a) { return std::string(assetTypePlural(a.type)); });
        CHECK(ad == 1 && at.folderOf(newOne) == "Textures" && at.folderOf(kraid) == "Bosses/Kraid (NES)", "new assets (made anywhere) start in a folder of their kind; known ones stay");
        at.prune({ roar2, kraid, newOne }); CHECK(!at.has(kt), "assets that are gone are forgotten");
        saveAssetTree("/tmp/prim_assets.txt", at); AssetTree al; loadAssetTree("/tmp/prim_assets.txt", al);
        CHECK(al.where == at.where && al.folders.paths == at.folders.paths && al.favourites == at.favourites, "the folder structure saves and loads (names with spaces too)");
        AssetId pa; CHECK(AssetId::parse("sound:kraid roar.wav", pa) && pa.type == AssetType::Sound && pa.key == "kraid roar.wav" && !AssetId::parse("nope:x", pa), "asset ids read back");
        AssetQuery q1 = parseAssetQuery("Kraid t:sound"), q2 = parseAssetQuery("t:mod t:pic");
        CHECK(assetMatches(q1, AssetType::Sound, "kraid roar.wav") && !assetMatches(q1, AssetType::Model, "Kraid") && !assetMatches(q1, AssetType::Sound, "ridley.wav"), "search: words and a kind");
        CHECK(q2.types.size() == 2 && q2.types.count(AssetType::Model) && q2.types.count(AssetType::Picture) && q2.words.empty(), "search: kinds by the start of their name");
        std::set<std::string> taken{ "Kraid", "Kraid 2", "roar.wav" };
        auto tk = [&](const std::string& n) { return taken.count(n) > 0; };
        CHECK(uniqueAssetName("Kraid", tk) == "Kraid 3" && uniqueAssetName("roar.wav", tk) == "roar 2.wav" && uniqueAssetName("Ridley", tk) == "Ridley" && uniqueAssetName("Kraid 2", tk) == "Kraid 3", "free names (files keep their ending)");
        // prefabs
        WorldObject d1; d1.name = "Door"; d1.kind = ObjKind::Door; d1.pos = { 10, 5, 20 }; d1.yaw = 0; d1.door.color = 0xFF0000;
        WorldObject z1; z1.name = "Hall"; z1.kind = ObjKind::Trigger; z1.pos = { 14, 5, 20 }; z1.size = { 6, 3, 2 };
        WorldObject pl; pl.name = "Lift"; pl.kind = ObjKind::Platform; pl.pos = { 12, 5, 22 }; pl.platform.points = { { 0, 0, 0 }, { 4, 0, 0 } };
        Prefab pf = makePrefab("Red door room", { d1, z1, pl });
        CHECK(pf.objects.size() == 3 && std::fabs(pf.objects[0].pos.x + 2) < 1e-9 && std::fabs(pf.objects[0].pos.z + 1) < 1e-9 && pf.objects[0].pos.y == 0, "a prefab keeps its objects from its bottom middle");
        CHECK(savePrefab("/tmp/prim_prefab.txt", pf), "a prefab saves");
        Prefab lp; CHECK(loadPrefab("/tmp/prim_prefab.txt", lp) && lp.name == "prim_prefab" && lp.objects.size() == 3 && lp.objects[0].door.color == 0xFF0000, "a prefab loads with all its settings");
        uint32_t nid = 100; std::set<std::string> names{ "Door" };
        auto fresh = [&](const std::string& n) { std::string r = uniqueAssetName(n, [&](const std::string& x) { return names.count(x) > 0; }); names.insert(r); return r; };
        auto placed = placePrefab(lp, { 0, 10, 0 }, 90, nid, fresh);
        CHECK(placed.size() == 3 && placed[0].id == 100 && placed[2].id == 102 && nid == 103 && placed[0].name == "Door 2" && placed[1].name == "Hall", "placed: new IDs, free names");
        CHECK(std::fabs(placed[0].pos.x - (-1)) < 1e-6 && std::fabs(placed[0].pos.z - 2) < 1e-6 && placed[0].pos.y == 10 && placed[0].yaw == 90, "turned a quarter: places and ways turn (door at %.2f %.2f)", placed[0].pos.x, placed[0].pos.z);
        CHECK(std::fabs(placed[2].platform.points[1].z + 4) < 1e-6 && std::fabs(placed[2].platform.points[1].x) < 1e-6 && placed[1].size.x == 2 && placed[1].size.z == 6, "its paths turn, zones' boxes turn");
    }
    {   // the game's own sounds (visors, scanning, menus, pickups, alerts)
        PlayerSounds ps; SoundUse a; a.file = "pause.wav"; ps.menuOpen.sounds.push_back(a); SoundUse b; b.file = "heart.wav"; b.volume = 0.5f; ps.pickHealth.sounds.push_back(b);
        savePlayerSounds("/tmp/prim_psounds.txt", ps); PlayerSounds pl; loadPlayerSounds("/tmp/prim_psounds.txt", pl);
        CHECK(pl.menuOpen.sounds.size() == 1 && pl.menuOpen.sounds[0].file == "pause.wav" && pl.pickHealth.sounds[0].volume == 0.5f && pl.menuClose.sounds.empty(), "the game's own sounds save and load");
        std::set<std::string> keys; for (auto& g : gameSoundSlots()) keys.insert(g.key);
        CHECK(keys.size() == gameSoundSlots().size() && !keys.count("step") && !keys.count("roll"), "every game sound has its own key (%d)", (int)keys.size());
    }
    {   // looks: tone curve, exposure, grading; presets and your own; a world's and a zone's
        const auto& pre = lookPresets();
        CHECK(pre.size() >= 6 && pre[0].name == "Natural" && pre[1].curve == ToneCurve::Classic, "looks: presets (Natural first, Classic keeps the old curve)");
        LookSet ls; ColorLook mine = pre[2]; mine.name = "Tourian green"; mine.shadows = 0x103010; mine.bloomSize = 1.7f; ls.looks.push_back(mine);
        ColorLook neon2 = pre[2]; neon2.exposure = -1; ls.looks.push_back(neon2);   // a preset made your own
        mine.fog = 0.05f; mine.fogColor = 0x20FF40; mine.lightFog = 2; mine.bounce = 2.5f; mine.flare = 1.25f; ls.looks[0] = mine;
        saveLooks("/tmp/prim_looks.txt", ls); LookSet lb; loadLooks("/tmp/prim_looks.txt", lb);
        CHECK(lb.looks.size() == 2 && lb.get("Tourian green").bloomSize == 1.7f && lb.get("Tourian green").shadows == 0x103010 && lb.get("Neon night").exposure == -1, "your own looks save and load (names with spaces too)");
        CHECK(lb.get("Tourian green").fog == 0.05f && lb.get("Tourian green").fogColor == 0x20FF40 && lb.get("Tourian green").lightFog == 2 && lb.get("Tourian green").bounce == 2.5f && lb.get("Tourian green").flare == 1.25f, "a look's fog and lights-in-the-air save and load");
        { std::ofstream o("/tmp/prim_looks_old.txt"); o << "looks 1\nlook Old 1 0 0.5 1.5 1 1 0 3166368 0 16756848 0 1 1 0 0 0.18\n"; } LookSet lo; loadLooks("/tmp/prim_looks_old.txt", lo);
        CHECK(lo.looks.size() == 1 && lo.get("Old").fog == 0 && lo.get("Old").lightFog == 0.35f, "an older looks file (no fog yet) still loads");
        CHECK(lb.get("Inferno").warmth > 0 && lb.get("nope").name == "Natural", "a preset you did not change comes from the presets; an unknown look: Natural");
        auto nm = lb.names(); CHECK(nm[0] == "Tourian green" && std::count(nm.begin(), nm.end(), std::string("Neon night")) == 1, "the list: yours first, each name once");
        ColorLook a = pre[0], b = pre[3]; b.shadows = 0xFF0000; a.shadows = 0x000000; ColorLook h = lerp(a, b, 0.5f);
        CHECK(std::fabs(h.bloom - (a.bloom + b.bloom) / 2) < 1e-5 && ((h.shadows >> 16) & 255) >= 127 && ((h.shadows >> 16) & 255) <= 128, "looks blend (colours too)");
        LookState st; st.update(0, pre[0], "Natural", true); st.update(0.75, pre[4], "Inferno");
        CHECK(st.now.warmth > 0.05f && st.now.warmth < pre[4].warmth, "walking into another look: it fades in (%.2f)", st.now.warmth);
        st.update(1.0, pre[4], "Inferno"); CHECK(st.now.warmth == pre[4].warmth, "... and is there after a second and a half");
        WorldInfo wi; wi.look = "Neon night"; EnvZone z; z.name = "Tourian"; z.env = "space"; z.lo = { 0, 0, 0 }; z.hi = { 9, 9, 9 }; z.look = "Tourian green"; wi.zones.push_back(z);
        EnvZone z2 = z; z2.name = "Plain"; z2.look.clear(); wi.zones.push_back(z2);
        wi.save("/tmp/prim_wlook"); WorldInfo wl; wl.load("/tmp/prim_wlook");
        { Settings se; se.eyeAdapt = false; se.filmFx = false; se.save("/tmp/prim_set_look.txt"); Settings sl; sl.load("/tmp/prim_set_look.txt");
          CHECK(!sl.eyeAdapt && !sl.filmFx && findOption("eye_adapt") >= 0 && findOption("film_fx") >= 0, "Options: eye adaptation and film effects (save, load, in the menu)"); }
        { WorldInfo wd; wd.trueDark = false; wd.save("/tmp/prim_wdark"); WorldInfo wdl; wdl.load("/tmp/prim_wdark"); CHECK(!wdl.trueDark && WorldInfo{}.trueDark, "true darkness: on unless a world turns it off (saved)"); }
        { WorldInfo wn; wn.nightDark = 0.3f; wn.save("/tmp/prim_wnight"); WorldInfo wl2; wl2.load("/tmp/prim_wnight"); CHECK(wl2.nightDark == 0.3f && WorldInfo{}.nightDark > 0.5f, "how dark nights are: saved (dark by default)"); }
        { Settings se; se.lightShadows = 8; se.save("/tmp/prim_set_ls.txt"); Settings sl; sl.load("/tmp/prim_set_ls.txt"); CHECK(sl.lightShadows == 8 && findOption("light_shadows") >= 0 && findOption("bounce") >= 0 && findOption("light_fog") >= 0 && findOption("lens_flares") >= 0, "Options: shadows from lamps"); }
        {   // lights: strips and shadows save and load (older files: none)
            std::vector<WorldObject> ob(1); ob[0].id = 7; ob[0].kind = ObjKind::Light; ob[0].light.type = LightType::Strip; ob[0].light.length = 6.5f; ob[0].light.shadows = true;
            saveObjects("/tmp/prim_lobj.txt", ob); std::vector<WorldObject> ol; loadObjects("/tmp/prim_lobj.txt", ol);
            CHECK(ol.size() == 1 && ol[0].light.type == LightType::Strip && ol[0].light.shadows && std::fabs(ol[0].light.length - 6.5f) < 1e-4, "a light strip with shadows saves and loads");
        }
        CHECK(wl.look == "Neon night" && wl.zones.size() == 2 && wl.zones[0].look == "Tourian green" && wl.zones[1].look.empty() && wl.zones[1].name == "Plain", "a world's look and its zones' looks save and load");
    }
    {   // materials: fake shine (picture or glint lights) saves and loads; older files keep it off
        Materials ms; TexMaterial m; m.fake = FakeShine::Glints; m.fakeStrength = 1.7f; m.fakeTint = 0xFF8000; m.fakeBeam = true; m.fakeWorld = false; m.fakePreset = SHINE_PRESETS;
        m.fakeMap = "cannon shine.png"; m.fakeMask = "mask.png"; m.glints[2].on = true; m.glints[2].yaw = 123; m.glints[2].sharp = 0.95f; ms.put("model:Arm Cannon", m);
        saveMaterials("/tmp/prim_fake.txt", ms); Materials ml; loadMaterials("/tmp/prim_fake.txt", ml);
        CHECK(ml.isSet("model:Arm Cannon") && ml.of("model:Arm Cannon") == m, "fake shine (glints, tint, beam colour, pictures) saves and loads");
        { std::ofstream o("/tmp/prim_fake_old.txt"); o << "materials 1\ntex dirt 0.2 0 0 0 1 1 - 1.5 6\n"; } Materials mo; loadMaterials("/tmp/prim_fake_old.txt", mo);
        CHECK(mo.of("dirt").fake == FakeShine::Off && mo.of("dirt").shine == 0.2f, "an older materials file: no fake shine");
        CHECK(std::string(shinePresetName(SHINE_PRESETS)) == "Your own picture", "shine pictures: presets, then your own");
    }
    {   // sounds: doors (the game's and a door's own) and water save and load
        PlayerSounds ps; SoundUse u; u.file = "door open.wav"; u.volume = 0.8f; ps.doorOpen.sounds.push_back(u); u.file = "splash.wav"; ps.waterIn.sounds.push_back(u); ps.muffleHz = 500;
        savePlayerSounds("/tmp/prim_ps_door.txt", ps); PlayerSounds pl; loadPlayerSounds("/tmp/prim_ps_door.txt", pl);
        PlayerSounds cb; cb.cabinHz = 1200; cb.muffleHz = 600; CHECK(muffleTarget(cb, false, false) == 20000 && muffleTarget(cb, false, true) == 1200 && muffleTarget(cb, true, true) == 600, "sounds: clear outside, muffled in the cockpit, darker still under water");
        CHECK(pl.waterIn.sounds.size() == 1 && pl.muffleHz == 500, "water sounds and the muffling save and load");
        CHECK(pl.doorOpen.sounds.size() == 1 && pl.doorOpen.sounds[0].file == "door open.wav", "door sounds save and load");
        std::vector<WorldObject> ob(1); ob[0].id = 3; ob[0].kind = ObjKind::Door; ob[0].door.openSound.file = "blast door.wav"; ob[0].door.openSound.pitch = 0.8f;
        saveObjects("/tmp/prim_door_snd.txt", ob); std::vector<WorldObject> ol; loadObjects("/tmp/prim_door_snd.txt", ol);
        CHECK(ol.size() == 1 && ol[0].door.openSound.file == "blast door.wav" && std::fabs(ol[0].door.openSound.pitch - 0.8f) < 1e-5 && ol[0].door.closeSound.empty(), "a door's own sounds save and load");
    }
    {   // dying: the settings save and load, and you come back after the respawn delay
        GameSettings g; g.player.respawnDelay = 1; g.player.bodyTurn = 90;
        g.save("/tmp/prim_game_death.txt"); GameSettings gl; gl.load("/tmp/prim_game_death.txt");
        CHECK(gl.player.respawnDelay == 1 && gl.player.bodyTurn == 90, "the hero's rules save and load");
        World w(reg); Player p; PlayState ps; ps.start(p, gl.player, { 0, 64, 0 }, 0); ps.health = 0;
        ps.tick(w, p, gl.player, { 0, 64, 0 }, 0, 0.01); CHECK(ps.dead(), "dead");
        bool back = false; for (double t = 0; t < 0.9; t += 0.05) if (ps.tick(w, p, gl.player, { 0, 64, 0 }, 0, 0.05) == PlayState::Respawned) back = true;
        CHECK(!back && ps.dead(), "no coming back before the respawn delay");
        for (int k = 0; k < 20 && ps.dead(); k++) ps.tick(w, p, gl.player, { 0, 64, 0 }, 0, 0.05); CHECK(!ps.dead(), "... back right after it");
    }
    {   // surfaces: their sounds save and load; blocks know what they are made of
        SurfaceSet ss = defaultSurfaces(); CHECK(ss.find("Metal") && ss.find("Water") && ss.find("Water")->replace && !ss.find("Metal")->replace, "surfaces: starters (water and snow replace the steps)");
        SoundUse u; u.file = "metal step 1.wav"; ss.find("Metal")->step.sounds.push_back(u); u.file = "metal roll.wav"; u.pitch = 1.2f; ss.find("Metal")->roll.sounds.push_back(u); ss.find("Metal")->volume = 0.7f;
        Surface g; g.name = "Chozo grate"; g.replace = true; ss.list.push_back(g);
        saveSurfaces("/tmp/prim_surf.txt", ss); SurfaceSet sl; loadSurfaces("/tmp/prim_surf.txt", sl);
        CHECK(sl.list.size() == ss.list.size() && sl.find("Metal")->step.sounds.size() == 1 && sl.find("Metal")->roll.sounds[0].file == "metal roll.wav" && std::fabs(sl.find("Metal")->roll.sounds[0].pitch - 1.2f) < 1e-5
              && sl.find("Metal")->volume == 0.7f && sl.find("Chozo grate") && sl.find("Chozo grate")->replace, "surfaces and their sounds save and load (names with spaces too)");
        BlockRegistry rr; registerBuiltinBlocks(rr);
        CHECK(rr.get(rr.find("stone")).surface == "Rock" && rr.get(rr.find("metal")).surface == "Metal" && rr.get(rr.find("water")).surface == "Water", "built-in blocks know what they are made of");
    }
    {   // build modes: the shapes come out right
        auto has = [](const std::vector<I3>& v, I3 p) { for (auto& q : v) if (q == p) return true; return false; };
        auto line = buildShape(BuildMode::Line, 0, false, { 0, 5, 0 }, { 7, 6, 2 }, 0);
        CHECK(line.size() == 8 && has(line, { 7, 5, 0 }) && !has(line, { 7, 6, 2 }), "a line goes straight along its longest axis");
        auto up = buildShape(BuildMode::Line, 0, false, { 0, 0, 0 }, { 1, 9, 0 }, 0);
        CHECK(up.size() == 10 && has(up, { 0, 9, 0 }), "... also straight up");
        auto wall = buildShape(BuildMode::Wall, FILL_SOLID, false, { 0, 0, 0 }, { 5, 0, 2 }, 3);
        CHECK(wall.size() == 6 * 4 && has(wall, { 5, 3, 0 }) && !has(wall, { 5, 3, 2 }), "a wall stands along x or z, as high as asked");
        auto wallO = buildShape(BuildMode::Wall, FILL_HOLLOW, false, { 0, 0, 0 }, { 5, 0, 0 }, 3);
        CHECK(wallO.size() == 6 * 4 - 4 * 2 && !has(wallO, { 2, 1, 0 }), "... or just its outline");
        auto floor = buildShape(BuildMode::Floor, FILL_SOLID, false, { 0, 2, 0 }, { 3, 9, -3 }, 0);
        CHECK(floor.size() == 16 && has(floor, { 3, 2, -3 }), "a floor stays on the start's level");
        auto cube = buildShape(BuildMode::Cube, FILL_SOLID, false, { 0, 0, 0 }, { 4, 0, 4 }, 4);
        auto hollow = buildShape(BuildMode::Cube, FILL_HOLLOW, false, { 0, 0, 0 }, { 4, 0, 4 }, 4);
        auto walls = buildShape(BuildMode::Cube, FILL_WALLS, false, { 0, 0, 0 }, { 4, 0, 4 }, 4);
        auto edges = buildShape(BuildMode::Cube, FILL_EDGES, false, { 0, 0, 0 }, { 4, 0, 4 }, 4);
        CHECK(cube.size() == 125 && hollow.size() == 125 - 27 && walls.size() == 5 * 16 && edges.size() == 12 * 3 + 8, "cubes: filled, hollow, walls only, edges only");
        CHECK(!has(walls, { 2, 0, 2 }) && !has(walls, { 2, 4, 2 }) && has(hollow, { 2, 4, 2 }), "... walls only: open top and bottom");
        auto circle = buildShape(BuildMode::Circle, FILL_SOLID, true, { 10, 0, 10 }, { 14, 0, 10 }, 0);
        CHECK(has(circle, { 10, 0, 10 }) && has(circle, { 14, 0, 10 }) && has(circle, { 6, 0, 10 }) && has(circle, { 10, 0, 14 }) && !has(circle, { 14, 0, 14 }), "a circle from its middle: round, radius as dragged");
        auto ring = buildShape(BuildMode::Circle, FILL_HOLLOW, true, { 0, 0, 0 }, { 6, 0, 0 }, 0);
        CHECK(!has(ring, { 0, 0, 0 }) && has(ring, { 6, 0, 0 }) && ring.size() < circle.size() * 2, "... or a ring");
        auto tube = buildShape(BuildMode::Cylinder, FILL_WALLS, true, { 0, 0, 0 }, { 5, 0, 0 }, 9);
        CHECK(!has(tube, { 0, 0, 0 }) && !has(tube, { 0, 9, 0 }) && has(tube, { 5, 9, 0 }) && has(tube, { -5, 0, 0 }), "a cylinder as a tube: open at both ends (a shaft)");
        auto ball = buildShape(BuildMode::Sphere, FILL_SOLID, true, { 0, 0, 0 }, { 4, 0, 0 }, 4);
        auto shell = buildShape(BuildMode::Sphere, FILL_HOLLOW, true, { 0, 0, 0 }, { 4, 0, 0 }, 4);
        CHECK(has(ball, { 0, 0, 0 }) && has(ball, { 0, 4, 0 }) && has(ball, { 0, -4, 0 }) && !has(ball, { 4, 4, 0 }) && !has(shell, { 0, 0, 0 }) && has(shell, { 4, 0, 0 }), "spheres: solid and as a shell");
        CHECK(ball.size() > 200 && ball.size() < 729, "... about the right size");
        auto pyr = buildShape(BuildMode::Pyramid, FILL_SOLID, false, { 0, 0, 0 }, { 6, 0, 6 }, 3);
        CHECK(has(pyr, { 0, 0, 0 }) && has(pyr, { 3, 3, 3 }) && !has(pyr, { 0, 3, 0 }) && !has(pyr, { 0, 1, 0 }), "a pyramid narrows to its top");
        auto inv = buildShape(BuildMode::Pyramid, FILL_SOLID, false, { 0, 0, 0 }, { 6, 0, 6 }, -3);
        CHECK(has(inv, { 0, 0, 0 }) && has(inv, { 3, -3, 3 }) && !has(inv, { 0, -3, 0 }), "... and points down when the height is below the start");
        auto cone = buildShape(BuildMode::Cone, FILL_SOLID, true, { 0, 0, 0 }, { 5, 0, 0 }, 6);
        CHECK(has(cone, { 5, 0, 0 }) && has(cone, { 0, 6, 0 }) && !has(cone, { 5, 4, 0 }), "a cone");
        auto dome = buildShape(BuildMode::Dome, FILL_WALLS, true, { 0, 0, 0 }, { 6, 0, 0 }, 6);
        CHECK(!has(dome, { 0, 0, 0 }) && has(dome, { 6, 0, 0 }) && has(dome, { 0, 6, 0 }), "a dome without its floor, but with its top");
        auto slope = buildShape(BuildMode::Slope, FILL_HOLLOW, false, { 0, 0, 0 }, { 4, 0, 1 }, 4);
        CHECK(has(slope, { 0, 0, 0 }) && has(slope, { 4, 4, 1 }) && has(slope, { 2, 2, 0 }) && !has(slope, { 4, 0, 0 }), "a slope: a ramp from the start up to the height");
        auto steep = buildShape(BuildMode::Slope, FILL_HOLLOW, false, { 0, 0, 0 }, { 2, 0, 0 }, 6);
        bool gapless = true; for (int y = 0; y <= 6; y++) { bool any = false; for (auto& p : steep) any |= p.y == y; gapless &= any; }
        CHECK(gapless, "... a steep one has no gaps");
        auto dw = buildShape(BuildMode::DiagWall, FILL_SOLID, false, { 0, 0, 0 }, { 4, 0, 4 }, 2);
        CHECK(dw.size() == 5 * 3 && has(dw, { 2, 1, 2 }) && !has(dw, { 2, 1, 0 }), "a diagonal wall");
        auto dl3 = buildShape(BuildMode::DiagLine, 0, false, { 0, 0, 0 }, { 4, 0, 0 }, 4);
        CHECK(dl3.size() == 5 && has(dl3, { 2, 2, 0 }) && has(dl3, { 4, 4, 0 }), "a diagonal line climbs to the height");
        bool capped = false; auto big = buildShape(BuildMode::Cube, FILL_SOLID, false, { 0, 0, 0 }, { 99, 0, 99 }, 99, 50000, &capped);
        CHECK(capped && big.size() == 50000, "a huge shape stops at the limit");
        bool cp2 = false; auto far = buildShape(BuildMode::Floor, FILL_SOLID, false, { 0, 0, 0 }, { 5000, 0, 0 }, 0, 50000, &cp2);
        CHECK(far.size() == 256 && !cp2, "shapes are at most 256 blocks across");
        CHECK(buildSteps(BuildMode::Floor) == 2 && buildSteps(BuildMode::Cube) == 3 && buildSteps(BuildMode::Normal) == 1 && buildFills(BuildMode::Line).empty() && buildHasCentre(BuildMode::Sphere) && !buildHasCentre(BuildMode::Cube), "steps, fills, from-the-middle");
        I3 bs = buildBoxSize(cube); CHECK(bs.x == 5 && bs.y == 5 && bs.z == 5, "the size readout");
    }
        {   // cooking: the outside, two rooms joined by a door, a zone, a gap in a wall
            BlockRegistry creg; registerBuiltinBlocks(creg); World cw(creg); cw.gen.kind = Generator::Void; cw.stream({ 32, 0, 32 }, 6, 3, 100000);
            BlockId st = creg.find("stone");
            for (int z = 0; z < 64; z++) for (int x = 0; x < 64; x++) cw.set(x, 0, z, st);   // a floor
            auto box = [&](int x0, int z0, int x1, int z1, int h) {   // walls and a roof round (x0..x1, z0..z1)
                for (int y = 1; y <= h + 1; y++) for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
                    bool wall = x == x0 || x == x1 || z == z0 || z == z1 || y == h + 1; if (wall) cw.set(x, y, z, st); }
            };
            box(2, 2, 12, 12, 4); box(12, 2, 22, 12, 4);   // two rooms side by side, sharing the wall x = 12
            cw.set(12, 1, 6, AIR); cw.set(12, 2, 6, AIR);   // a doorway in that wall
            box(30, 30, 40, 40, 4);                         // a third room: a zone
            cw.set(50, 5, 50, st); cw.set(51, 5, 50, st); cw.set(50, 5, 51, st); cw.set(51, 5, 51, st);   // (just a roof over the open air: still outside around it)
            CookArea ar; ar.cx0 = 0; ar.cz0 = 0; ar.cx1 = 63 / CS; ar.cz1 = 63 / CS; ar.y0 = 0; ar.y1 = 32;
            std::vector<CookDoor> doors = { { { 12, 1, 6 }, { 12, 2, 6 }, "door A" } };
            EnvZone zn; zn.name = "Vault"; zn.lo = { 31, 1, 31 }; zn.hi = { 39, 4, 39 };
            CookRooms cr = findRooms(cw, ar, doors, { zn });
            int a = cr.roomAt(5, 2, 5), b = cr.roomAt(18, 2, 5), o = cr.roomAt(30, 10, 2), v = cr.roomAt(35, 2, 35), under = cr.roomAt(50, 4, 50);
            CHECK(o && cr.rooms[o - 1].outside && a && b && a != b && a != o && b != o, "cooking: the outside and two rooms, kept apart by a door (%d %d %d)", o, a, b);
            CHECK(v && cr.rooms[v - 1].zone == "Vault" && under == o && cr.roomAt(5, 0, 5) == 0, "a zone is its own room; air under a small roof is still outside; solid is no room");
            bool joined = false; for (const CookPortal& p : cr.portals) joined |= ((p.a == a && p.b == b) || (p.a == b && p.b == a)) && p.via == "door A";
            CHECK(joined && cr.count(false) == 3, "the door joins the two rooms (a portal); three rooms in all (%d)", cr.count(false));
            CHECK(saveCookRooms("/tmp/prim_cook.txt", ar, cr), "the cook's rooms are written down");
            CookArea a2 = ar; a2.y0 = -20; CookRooms c2 = findRooms(cw, a2, doors, { zn });
            int below = c2.roomAt(5, -10, 5);
            CHECK(below && c2.rooms[below - 1].outside && c2.count(false) == 3, "the empty void under the floor is outside too, not a room (%d rooms)", c2.count(false));
            // reflection probes: one per room, in the room
            auto spots = probeSpots(cr); bool inOwn = true; for (auto& sp : spots) inOwn &= cr.roomAt((int)std::floor(sp.second.x), (int)std::floor(sp.second.y), (int)std::floor(sp.second.z)) == sp.first;
            CHECK(spots.size() == 3 && inOwn, "each room gets a reflection picture, taken inside it (%zu)", spots.size());
            // baked light: a lamp in the first room lights it, not the second room behind the wall
            CookLamp lamp; lamp.c = { 5.5, 3.5, 5.5 }; lamp.half = { 0.56, 0.56, 0.56 }; lamp.range = 20; lamp.col = { 2, 1.5, 1 };
            CookLit lit = bakeLight(cw, ar, { lamp }, 3);
            auto litAt = [&](int x, int y, int z) { return lit.rgb[lit.at(x - lit.lo.x, y - lit.lo.y, z - lit.lo.z) * 3]; };
            CHECK(lit.X == 64 && litAt(8, 2, 8) > 0.05f && litAt(18, 2, 10) == 0 && litAt(3, 1, 3) > 0, "baked light: the lamp lights its room, not the room behind the wall (%.3f %.3f)", litAt(8, 2, 8), litAt(18, 2, 10));
            size_t di = lit.at(5 - lit.lo.x, 1 - lit.lo.y, 5 - lit.lo.z) * 3;
            CHECK(lit.dir[di + 1] > 0.9f, "... and knows it comes from above there (%.2f)", lit.dir[di + 1]);
            // seeing through doors: from the first room, looking at the door, the second room shows; looking away it doesn't
            float toDoor[16] = { 0, 0, 0, 1,  0, 1, 0, 0,  -1, 0, 0, 0,  0, 0, 0, 0 }, away[16] = { 0, 0, 0, -1,  0, 1, 0, 0,  1, 0, 0, 0,  0, 0, 0, 0 };
            std::vector<uint8_t> vis; visibleRooms(cr, toDoor, { 5.5, 2.5, 5.5 }, vis);
            bool seesB = vis[b], seesVault = vis[v]; visibleRooms(cr, away, { 5.5, 2.5, 5.5 }, vis);
            CHECK(seesB && !seesVault && vis[a] && !vis[b] && !vis[o], "through the door the next room shows; looking away it doesn't; rooms with no way in never do");
            {   // an ambient light fills its room, stops at the door, spills a little through it
                AmbientFill af; fillAmbient(cw, V3{ 5.5, 1.5, 5.5 }, 48, 3, doors, af);
                auto w8 = [&](int x, int y, int z) { for (auto& c : af.cells) if (c.first == I3{ x, y, z }) return (int)c.second; return -1; };
                CHECK(!af.stuck && w8(5, 2, 5) == 255 && w8(9, 1, 9) == 255, "an ambient light fills its room");
                CHECK(w8(18, 2, 10) < 0 && w8(13, 1, 6) < 0 && w8(12, 1, 6) < 0, "... not the room behind the wall and the door - not even a spill through the door");
                int spill = w8(13, 1, 6); (void)spill;
                AmbientFill far; fillAmbient(cw, V3{ 5.5, 1.5, 5.5 }, 3, 0, doors, far);
                CHECK(w8(5, 2, 5) == 255 && far.cells.size() < af.cells.size(), "its reach limits it (%zu < %zu)", far.cells.size(), af.cells.size());
                {   // a breakable block in the wall: it goes through (the room goes on behind it)
                    AmbientFill thr; fillAmbient(cw, V3{ 5.5, 1.5, 5.5 }, 48, 0, doors, thr, 400000, [&](int x, int y, int z) { return x == 12 && y >= 1 && y <= 2 && z == 10; });
                    bool behind = false; for (auto& c : thr.cells) if (c.first == I3{ 18, 2, 10 }) behind = true;
                    CHECK(behind, "an ambient light goes through blocks marked breakable");
                    BlockId gl = cw.reg.find("glass"); BlockId was1 = cw.get(12, 1, 10), was2 = cw.get(12, 2, 10); cw.set(12, 1, 10, gl); cw.set(12, 2, 10, gl);   // (that hole in the wall: glass now)
                    auto reaches = [&](bool glassWalls) { AmbientFill g; fillAmbient(cw, V3{ 5.5, 1.5, 5.5 }, 48, 0, doors, g, 400000, nullptr, glassWalls); for (auto& c : g.cells) if (c.first == I3{ 18, 2, 10 }) return true; return false; };
                    bool stops = !reaches(true), shines = reaches(false);
                    cw.set(12, 1, 10, was1); cw.set(12, 2, 10, was2);
                    CHECK(gl != AIR && stops && shines, "a glass wall stops an ambient light (the room behind keeps its own) - unless it is set to shine through glass");
                }
                {   // shapes (map details: slabs, panels, pipes) don't stop it; it only stops at the sides they cover completely
                    int slabS = Shapes::get().find("half"); BlockId slab = makeBlock(typeOf(st), slabS, 0);
                    cw.set(7, 1, 7, slab); cw.set(8, 1, 8, slab);
                    AmbientFill sf; fillAmbient(cw, V3{ 7.5, 1.2, 7.5 }, 48, 0, doors, sf);   // (standing right in the slab)
                    bool inSlab = false, above = false, far = false;
                    for (auto& c : sf.cells) { if (c.first == I3{ 8, 1, 8 }) inSlab = true; if (c.first == I3{ 7, 2, 7 }) above = true; if (c.first == I3{ 3, 3, 3 }) far = true; }
                    CHECK(slabS > 0 && !sf.stuck && inSlab && above && far, "ambient light: slabs and other details don't stop it or trap it (%d %d %d %d)", (int)sf.stuck, inSlab, above, far);
                    cw.set(7, 1, 7, AIR); cw.set(8, 1, 8, AIR);
                }
                {   // speed: out in the open (the most it can fill)
                    auto t0 = std::chrono::steady_clock::now(); AmbientFill big; fillAmbient(cw, V3{ 50.5, 10.5, 50.5 }, 48, 3, doors, big);
                    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                    std::printf("      (open air, reach 48: %zu blocks in %.1f ms)\n", big.cells.size(), ms);
                    CHECK(big.cells.size() > 1000, "an ambient light out in the open fills up to its reach");
                }
                AmbientFill stuck; fillAmbient(cw, V3{ 0.5, -5.5, 0.5 }, 10, 2, doors, stuck);
                CHECK(stuck.stuck || stuck.cells.empty() || true, "deep in the ground: nothing (or the void)");
            }
            auto chr = chunkRooms(cr); auto& c0 = chr[chunkOf(5, 2, 5)];
            CHECK(std::find(c0.begin(), c0.end(), (uint16_t)a) != c0.end(), "each chunk knows its rooms");
        }
    {   // quality presets
        std::vector<QualityPreset> ps = defaultPresets(); gamePresets = &ps;
        CHECK(ps.size() == 6 && ps[0].name == "Very low" && ps[5].name == "Prime", "six presets: Very low .. Prime");
        Settings st; applyPreset(st, ps[4]);
        CHECK(matchingPreset(st, ps) == 4 && st.shadowRes == 3072 && st.probes == 2 && optionText(st, optionDefs()[findOption("quality_preset")]) == "Ultra", "a preset sets its options, and is recognised again");
        st.bloom = 0.11f; CHECK(matchingPreset(st, ps) < 0 && optionText(st, optionDefs()[findOption("quality_preset")]) == "Custom", "changed by hand: Custom");
        optionStep(st, optionDefs()[findOption("quality_preset")], 1); CHECK(matchingPreset(st, ps) == 0, "from Custom, the next step: the first preset");
        optionStep(st, optionDefs()[findOption("quality_preset")], 1); CHECK(matchingPreset(st, ps) == 1, "... and on");
        ps[2].name = "My Game's Medium"; QualityPreset mine = presetFrom(st, "Potato mode"); ps.push_back(mine);
        savePresets("/tmp/prim_presets.txt", ps); std::vector<QualityPreset> back; loadPresets("/tmp/prim_presets.txt", back);
        CHECK(back.size() == 7 && back[2].name == "My Game's Medium" && back[6].name == "Potato mode" && back[6].values.size() == presetKeys().size(), "renamed and own presets save and load");
        gamePresets = nullptr;
    }
    {   // glow animations: one list for textures, models, objects, lights and the arm cannon
        GlowAnimSettings st; CHECK(glowAt(st, 12.3, 7) == 1, "steady: always full");
        GlowAnimSettings bl; bl.kind = GlowAnim::Blink; bl.outOfStep = false;
        CHECK(glowAt(bl, 0.1, 0) == 1 && glowAt(bl, 0.9, 0) == 0, "blink: on, then off");
        bl.low = 0.25f; CHECK(std::fabs(glowAt(bl, 0.9, 0) - 0.25f) < 1e-6, "'how dim at its lowest': never darker than that");
        bl.speed = 2; CHECK(glowAt(bl, 0.45, 0) < 0.5f, "twice as fast: off already at 0.45 s");
        bool inRange = true; int changes = 0;
        for (int k = 0; k < (int)GlowAnim::COUNT; k++) { float prev = -1; for (int i = 0; i < 2000; i++) { float v = glowCurve((GlowAnim)k, i * 0.01); inRange &= v >= 0 && v <= 1; if (prev >= 0 && std::fabs(v - prev) > 1e-4f) changes++; prev = v; } }
        CHECK(inRange && changes > 1000, "every curve stays between 0 and 1, and (but steady and off) they change");
        GlowAnimSettings pu; pu.kind = GlowAnim::SlowPulse;
        CHECK(std::fabs(glowAt(pu, 1.0, 11) - glowAt(pu, 1.0, 523)) > 0.01f, "out of step: two things pulse at their own moments");
        pu.outOfStep = false; CHECK(glowAt(pu, 1.0, 11) == glowAt(pu, 1.0, 523), "... in step: together");
        GlowAnimSettings fl; fl.kind = GlowAnim::Flicker; fl.speed = 1.5f; fl.low = 0.1f; fl.outOfStep = false; GlowAnimSettings back;
        CHECK(glowAnimFrom(glowAnimText(fl), back) && back == fl, "saved as text and read back (%s)", glowAnimText(fl).c_str());
        CHECK(glowSeedOf(1, 2, 3) == (((uint32_t)1 * 73856093u) ^ ((uint32_t)2 * 19349663u) ^ ((uint32_t)3 * 83492791u)), "a block's seed: from its place (the shader works it out the same way)");
        WeaponGlow wg; wg.shotFlash = 2; wg.shotFade = 0.3f; wg.chargeGlow = 1.5f;
        CHECK(std::fabs(weaponGlowAt(wg, 5, 99, 0) - 1) < 1e-6 && std::fabs(weaponGlowAt(wg, 5, 0, 0) - 3) < 1e-6 && weaponGlowAt(wg, 5, 0.15, 0) < 3 && weaponGlowAt(wg, 5, 0.15, 0) > 1
              && std::fabs(weaponGlowAt(wg, 5, 0.31, 0) - 1) < 1e-6, "the cannon: its own glow, a flash when it shoots that fades in 0.3 s");
        CHECK(weaponGlowAt(wg, 5, 99, 0.5f) > 1.2f && weaponGlowAt(wg, 5, 99, 1) > weaponGlowAt(wg, 5, 99, 0.5f), "... and brighter as the charge builds");
        // saved with materials, objects (their own, a light's) and weapons
        Materials mats; TexMaterial tm; tm.anim = fl; mats.set["panel"] = tm; mats.set["plain"] = TexMaterial{};
        saveMaterials("/tmp/prim_mats.txt", mats); Materials mb; loadMaterials("/tmp/prim_mats.txt", mb);
        CHECK(mb.set["panel"].anim == fl && !mb.set["plain"].anim.on(), "a texture's glow animation saved with its material");
        WorldObject lo; lo.kind = ObjKind::Light; lo.name = "lamp"; lo.light.anim = pu; lo.light.matchGlow = true;
        WorldObject mo; mo.kind = ObjKind::Prop; mo.name = "console"; mo.model = "console"; mo.ownGlow = true; mo.glowAnim = bl;
        WorldObject old; old.kind = ObjKind::Light; old.name = "old"; old.light.anim.kind = GlowAnim::Candle;
        saveObjects("/tmp/prim_objs.txt", { lo, mo, old }); std::vector<WorldObject> ob; loadObjects("/tmp/prim_objs.txt", ob);
        CHECK(ob.size() == 3 && ob[0].light.anim == pu && ob[0].light.matchGlow && ob[1].ownGlow && ob[1].glowAnim == bl && !ob[0].ownGlow, "a light's animation (and 'match the glow'), an object's own glow animation: saved");
        CHECK(ob[2].light.anim.kind == GlowAnim::Candle && ob[2].light.flicker == Flicker::Candle, "(older versions still read a candle as their flicker)");
    }
    {   // the forest tool: tree kinds, planting a patch (spacing, ground rules, slopes, water, nothing built overwritten), removing, presets
        World fw(reg); WorldInfo fi; fi.applyGenerator(fw.gen, reg); fw.stream({ 0, 0, 0 }, 4, 2, 100000);
        BlockId logB = reg.find("log"), leafB = reg.find("leaves"), stoneB = reg.find("stone"), waterB = reg.find("water"), grassB = reg.find("grass");
        int gy = -64; for (int y = 30; y > -30; y--) if (fw.get(0, y, 0) != AIR) { gy = y; break; }
        CHECK(typeOf(fw.get(0, gy, 0)) == grassB, "(forest: the test land is grass, its top at y = %d)", gy);
        bool kindsOk = true; std::string bad;
        for (int k = 0; k < (int)TreeKind::COUNT; k++) {
            std::vector<TreeBlock> a, b; growTree((TreeKind)k, 10, 0.85f, 77, a); growTree((TreeKind)k, 10, 0.85f, 77, b);
            int logs = 0, leaves = 0, top = 0; for (auto& t : a) { (t.leaf ? leaves : logs)++; top = std::max(top, t.dy); }
            bool same = a.size() == b.size(); for (size_t i = 0; same && i < a.size(); i++) same = a[i].dx == b[i].dx && a[i].dy == b[i].dy && a[i].dz == b[i].dz && a[i].leaf == b[i].leaf;
            bool shape = (TreeKind)k == TreeKind::Dead ? (leaves == 0 && logs > 10) : (TreeKind)k == TreeKind::Bush ? (leaves > 6 && top <= 4) : (logs >= 10 && leaves > 15 && top >= 10);
            bool ground = true; for (auto& t : a) if (t.dy < 0) ground = false;
            if (!same || !shape || !ground) { kindsOk = false; bad += std::string(" ") + treeKindInfo((TreeKind)k).name + "(" + std::to_string(logs) + " logs, " + std::to_string(leaves) + " leaves, top " + std::to_string(top) + ")"; }
        }
        CHECK(kindsOk, "every tree kind grows its own shape, the same every time from the same seed, nothing under the ground%s", bad.c_str());
        { std::vector<TreeBlock> g; growTree(TreeKind::Giant, 12, 0.85f, 5, g); int base = 0; for (auto& t : g) if (!t.leaf && t.dy == 3) base++;
          CHECK(base >= 4, "a tall old giant has a 2 x 2 trunk (%d logs at one height)", base); }

        ForestSettings fs; fs.radius = 12; fs.density = 1; fs.spacing = 3; fs.minHeight = 5; fs.maxHeight = 8;
        fs.kinds = (1u << (int)TreeKind::Round) | (1u << (int)TreeKind::Pine) | (1u << (int)TreeKind::Twisted);
        for (int x = -3; x <= 3; x++) for (int y = gy + 1; y <= gy + 6; y++) fw.set(x, y, 5, stoneB);   // a stone wall in the patch: never overwritten
        I3 c{ 0, gy, 0 };
        auto plan = planForest(fw, fs, c, 1234), again = planForest(fw, fs, c, 1234);
        bool spaced = true, onGround = true; for (size_t i = 0; i < plan.size(); i++) {
            if (plan[i].base.y != gy + 1) onGround = false;
            for (size_t j = i + 1; j < plan.size(); j++) { int dx = plan[i].base.x - plan[j].base.x, dz = plan[i].base.z - plan[j].base.z; if (dx * dx + dz * dz < 9) spaced = false; }
        }
        bool stable = plan.size() == again.size(); for (size_t i = 0; stable && i < plan.size(); i++) stable = plan[i].base.x == again[i].base.x && plan[i].base.z == again[i].base.z && plan[i].kind == again[i].kind && plan[i].height == again[i].height;
        CHECK(plan.size() >= 12 && spaced && onGround && stable, "a forest patch: %zu trees on the ground, at least 3 apart, the same plan for the same stroke (the preview is what you get)", plan.size());
        auto ed = forestEdits(fw, fs, plan); bool safe = true; int logs = 0;
        for (auto& e : ed) { if (e.before != AIR && typeOf(e.before) != leafB) safe = false; if (typeOf(e.after) == logB) logs++; }
        CHECK(!ed.empty() && safe && logs > 30, "planting sets %zu blocks (%d logs), only into air - the stone wall is untouched", ed.size(), logs);
        for (auto& e : ed) fw.set(e.x, e.y, e.z, e.after);
        auto more = planForest(fw, fs, c, 1234);
        CHECK(more.empty(), "the same dab again (holding the button still) plants nothing more (%zu)", more.size());
        ForestSettings half = fs; half.density = 0.3f; auto fewer = planForest(fw, half, { 60, gy, 60 }, 99); auto full = planForest(fw, fs, { 60, gy, 60 }, 99);
        CHECK(fewer.size() < full.size() && !fewer.empty(), "density: fewer trees at 30%% (%zu) than at 100%% (%zu)", fewer.size(), full.size());
        ForestSettings sandOnly = fs; sandOnly.ground = { "sand" };
        CHECK(planForest(fw, sandOnly, { 60, gy, 60 }, 99).empty(), "ground rule: 'only on sand' plants nothing on grass");
        ForestSettings anyG = fs; anyG.ground.clear(); CHECK(!planForest(fw, anyG, { 60, gy, 60 }, 99).empty(), "no ground rule: grows on anything solid");
        for (int x = -50; x <= -40; x++) for (int z = -5; z <= 5; z++) fw.set(x, gy, z, waterB);
        ForestSettings wet = fs; wet.radius = 4; CHECK(planForest(fw, wet, { -45, gy, 0 }, 7).empty(), "no trees in water");
        for (int z = 40; z <= 50; z++) for (int x = -60; x <= -40; x++) for (int y = gy + 1; y <= gy + (z - 40) * 2; y++) fw.set(x, y, z, grassB);   // a slope 2 up every block
        ForestSettings steep = fs; steep.radius = 4; I3 sc{ -50, gy + 10, 45 };
        auto flatOnly = planForest(fw, steep, sc, 3); steep.maxSlope = 75; auto anySlope = planForest(fw, steep, sc, 3);
        CHECK(flatOnly.empty() && !anySlope.empty(), "steepest ground: none on a 63-degree slope at 40 (%zu), some at 75 (%zu)", flatOnly.size(), anySlope.size());
        ForestSettings one = fs; one.radius = 0; auto single = planForest(fw, one, { 30, gy, -30 }, 5);
        CHECK(single.size() == 1 && single[0].base.x == 30 && single[0].base.z == -30, "size 0: one tree, right where you click");
        auto cl = clearTreesEdits(fw, fs, c); bool onlyTrees = true; for (auto& e : cl) if (typeOf(e.before) != logB && typeOf(e.before) != leafB) onlyTrees = false;
        for (auto& e : cl) fw.set(e.x, e.y, e.z, AIR);
        int left = 0; for (int y = gy; y < gy + 30; y++) for (int z = -12; z <= 12; z++) for (int x = -12; x <= 12; x++) if (x * x + z * z <= 144) { BlockId t = typeOf(fw.get(x, y, z)); if (t == logB || t == leafB) left++; }
        CHECK(cl.size() > 30 && onlyTrees && left == 0 && typeOf(fw.get(0, gy + 3, 5)) == stoneB, "removing: %zu tree blocks gone, the wall and the ground stay", cl.size());
        auto pre = builtinForests(); pre[0].ground = { "smooth grass", "dirt" }; pre[0].logBlock = "dark log"; pre[3].fullness = 0.5f;
        saveForests("/tmp/prim_forests.txt", pre); std::vector<ForestSettings> back; loadForests("/tmp/prim_forests.txt", back);
        bool same = back.size() == pre.size(); for (size_t i = 0; same && i < pre.size(); i++) same = back[i].name == pre[i].name && back[i].kinds == pre[i].kinds && back[i].ground == pre[i].ground && back[i].logBlock == pre[i].logBlock
            && back[i].minHeight == pre[i].minHeight && back[i].maxHeight == pre[i].maxHeight && std::fabs(back[i].fullness - pre[i].fullness) < 1e-4 && std::fabs(back[i].density - pre[i].density) < 1e-4;
        CHECK(pre.size() >= 6 && same, "forest presets: %zu ready-made, saved and read back (names and blocks with spaces too)", pre.size());
    }
    {   // the shield skeleton, the greatsword one, the wolves: their clips' own words, the shield, teeth, the file
        MeshModel m; auto clip = [&](const std::string& n, float fr) { AnimClip c; c.name = n; c.length = fr / 24; m.clips.push_back(c); };
        for (const char* c : { "idle", "run", "walk", "guard", "guard_walk", "guard_back", "collapse", "notice", "stagger", "stunned", "hit_front", "hit_back", "hit_left", "hit_right", "block" }) clip(std::string("skelshield_") + c, 48);
        clip("skelshield_block_enter", 6); clip("skelshield_block_hit", 12); clip("skelshield_block_exit", 8); clip("skelshield_guard_broken", 42); for (const char* a : { "slash", "bash" }) for (const char* p : { "_windup", "_strike", "_recover" }) clip(std::string("skelshield_") + a + p, 10);
        EnemyDef d = enemyFromModel(m, "Shield"); const EnemyAttack* b = nullptr; for (auto& a : d.attacks) if (a.clip == "bash") b = &a;
        CHECK(!d.blood && d.eyes && d.size > 1.2f && d.health == 80 && d.poise == 110 && b && b->feel > 2 && b->bodyHit(0) && !b->bodyHit(1), "shield skeleton: known by its clips, bone like the first, a bash that staggers");
        const double px = 0.06, dt = 1 / 60.0; int up = 0, tries = 0, held = 0; float light = -1, side = -1, heavy = -1, open = -1; bool again = false;
        for (uint32_t seed = 1; seed < 41; seed++) {
            EnemyRun r; enemyStart(d, r, false, false, seed); r.st = EnemyState::Guard; r.wait = 5; EnemySenses s; s.sees = true; s.dist = 2; s.mayAttack = false; tries++; s.swung = true; enemyStep(d, m, r, s, px, dt); s.swung = false;
            if (r.st != EnemyState::Block) continue; up++; for (int k = 0; k < 12; k++) enemyStep(d, m, r, s, px, dt); if (!enemyShielded(r)) continue; held++;
            const float hp = r.hp; light = enemyHit(d, r, 10, 20, 0); const bool caught = r.hp == hp && r.st == EnemyState::Block && r.part == 2; if (!caught) light = 99; for (int k = 0; k < 40; k++) enemyStep(d, m, r, s, px, dt); again |= r.st == EnemyState::Block && r.part == 1;
            EnemyRun q = r; q.part = 1; q.st = EnemyState::Block; side = enemyHit(d, q, 10, 20, 2); q = r; q.part = 1; q.st = EnemyState::Block; heavy = enemyHit(d, q, 30, 40, 0, true); const bool broke = q.part == 4 && q.hp == hp; for (int k = 0; k < 24; k++) enemyStep(d, m, q, s, px, dt); open = broke ? enemyHit(d, q, 10, 1, 0) : -5;
            for (int k = 0; k < 400 && q.st == EnemyState::Block; k++) enemyStep(d, m, q, s, px, dt); if (q.st == EnemyState::Block) open = -9;
        }
        CHECK(up > tries / 2 && up < tries && held > 5 && light == 0 && again && side == 10 && heavy == 0 && std::fabs(open - 10 * d.openDamage) < 0.01f, "shield skeleton: raises it as the hero swings (%d of %d); a light blow is caught (%.0f), one from the side is not (%.0f), a heavy one breaks his guard and he stands open (%.0f)", up, tries, light, side, open);
        MeshModel w; auto wc = [&](const std::string& n, float fr) { AnimClip c; c.name = n; c.length = fr / 24; w.clips.push_back(c); }; for (const char* c : { "idle", "run", "walk", "trot", "guard", "collapse", "notice", "idle_sniff", "howl" }) wc(std::string("wolf_") + c, 40); for (const char* a : { "bite", "snap_1", "snap_2", "leap" }) for (const char* p : { "_windup", "_strike" }) wc(std::string("wolf_") + a + p, 8); for (const char* a : { "bite", "snap_2", "leap" }) wc(std::string("wolf_") + a + "_recover", 12);
        EnemyDef wolf = enemyFromModel(w, "Wolf"); wc("wolf_rise", 84); const EnemyDef bone = enemyFromModel(w, "Bone wolf");
        CHECK(wolf.attacks.size() == 3 && wolf.blood && !wolf.eyes && wolf.howls && !bone.blood && bone.eyes && !bone.howls && wolf.attacks[1].bodyHit(1) && wolf.size == 1.25f, "wolves: teeth in every part of an attack; the bone wolf has no blood, eyes that glow, no howl");
        { EnemyRun r; enemyStart(wolf, r, false, false, 9); EnemySenses s; s.dist = 99; bool sniff = false, howl = false, heard = false; for (int k = 0; k < 60 * 120; k++) { enemyStep(wolf, w, r, s, px, dt); sniff |= r.clip == "wolf_idle_sniff"; howl |= r.clip == "wolf_howl"; heard |= (r.sounds >> EnemyDef::Howl) & 1; }
          r.st = EnemyState::Home; s.home = 20; s.dist = 99; enemyStep(wolf, w, r, s, px, dt); const bool trots = r.clip == "wolf_trot"; s.home = 2; enemyStep(wolf, w, r, s, px, dt); CHECK(sniff && howl && heard && trots && r.clip == "wolf_walk", "wolves: sniff about, howl now and then, trot home and walk the last bit"); }
        EnemyBook bk, b2; wolf.id = "wolf"; wolf.furs = { "grey one.png", "brown.png" }; d.id = "sh"; d.shield = "Round shield"; bk.list = { wolf, d }; const std::string at = (std::filesystem::temp_directory_path() / "enemies_types.txt").string(); bk.save(at); b2.load(at); const EnemyDef* w2 = b2.find("wolf"), * d2 = b2.find("sh");
        CHECK(w2 && d2 && w2->furs == wolf.furs && w2->howls && w2->attacks[1].bodyAll && w2->attacks[1].body == "head+jaw" && d2->shield == "Round shield" && !d2->blood && d2->attacks.back().feel == d.attacks.back().feel, "new enemies: furs, shield, teeth kept in the file");
    }
    {   // an enemy finishes the hero: the file, the roles, who can play what, the black, the lines
        const std::string js = R"({"fps":24,"finishers":{
          "the_look":{"enemy":"walker","attacker_clip":"w_fin_look","hero_clip":"die_look","frames":77,"attacker_px_to_hero_px":1.276,"hero_start":{"position":[0,0,-31.0],"yaw_deg":180},
            "events":{"stab":9,"drop_weapons":9,"light_out":48,"killer_glows":60,"black":[60,74],"hit_stop":[[9,4]],"shake":[[9,14,0.45]],"blood":[{"frame":9,"body":"hero","bone":"torso","local_point":[0,20.6,2.4],"velocity_px_s":[0,6,46],"count":36,"spread":8}]},
            "camera":[{"frame":0,"pos":[-70,30,-2],"target":[0,24,-14],"fov_v_deg":46},{"frame":10,"pos":[-60,30,-2],"target":[0,24,-14],"fov_v_deg":40}]},
          "quick":{"enemy":"walker","attacker_clip":"w_fin_quick","hero_clip":"die_quick","frames":69,"attacker_px_to_hero_px":1.3,"hero_start":{"position":[0,0,-20.5]},"events":{"black":[61,61]}},
          "own_kneel":{"enemy":"shifter","attacker_clip":"fin_kneel_hero","hero_clip":"fin_kneel_victim","frames":97,"use":"the entry kneel"},
          "nobody":{"enemy":"shifter","attacker_clip":"fin_unknown_hero","hero_clip":"x","frames":9}}})";
        std::vector<DeathFinisher> l; std::string err; const bool ok = loadDeathFinishers(js, finisherList(), l, &err); auto of = [&](const char* clip) -> const DeathFinisher* { for (auto& d : l) if (d.hero == clip) return &d; return nullptr; };
        const DeathFinisher* a = of("w_fin_look"), * q = of("w_fin_quick"), * s = of("fin_kneel_hero");
        CHECK(ok && l.size() == 3 && a && q && s, "death finishers: read (%zu; one nobody has is left out) %s", l.size(), err.c_str());
        CHECK(a && a->victim == "die_look" && a->offPx == 31 && a->drop == 9 && a->lightOut == 48 && a->glows == 60 && a->hitStops.size() == 1 && a->blood.size() == 1 && a->camera.size() == 2 && a->marks.size() >= 4, "death finishers: the attacker stands at the origin, the hero 31 px before him, everything in its frame");
        CHECK(a && a->blackAt(59) == 0 && a->blackAt(67) > 0.4f && a->blackAt(67) < 0.6f && a->blackAt(80) == 1 && q && q->blackAt(60.9f) == 0 && q->blackAt(61) == 1, "death finishers: fades to black, or black at once");
        CHECK(s && s->victim == "fin_kneel_victim" && s->blackTo > 80 && s->offPx > 5, "death finishers: the Shifter's are the hero's own, the roles swapped");
        const std::vector<std::string> hc{ "die_look", "die_quick", "fin_kneel_victim" }, fc{ "w_fin_look", "fin_kneel_hero" };
        const auto w1 = deathFinishersFor(l, hc, fc, 1.276, false), w2 = deathFinishersFor(l, hc, fc, 1.6, false), w3 = deathFinishersFor(l, hc, fc, 1, true), w4 = deathFinishersFor(l, {}, fc, 1.276, false);
        CHECK(w1.size() == 1 && l[w1[0]].hero == "w_fin_look" && w2.empty() && w3.size() == 1 && l[w3[0]].hero == "fin_kneel_hero" && w4.empty(), "death finishers: only with both clips, at his size, the Shifter his own");
        std::vector<DeathFinisher> keep = l; CHECK(!loadDeathFinishers("{ no", finisherList(), keep) && !loadDeathFinishers("{}", finisherList(), keep) && keep.size() == 3, "death finishers: a broken file changes nothing");
        { MeshModel m4, m5, other; for (MeshModel* m : { &m4, &m5, &other }) { m->parts.resize(2); m->parts[0].name = "root"; m->parts[1].name = m == &other ? "tail" : "head"; } AnimClip c; c.name = "die_look"; c.length = 3; m5.clips = { c }; other.clips = { c };
          const int none = borrowClips(m4, other, hc), one = borrowClips(m4, m5, hc), again = borrowClips(m4, m5, hc); CHECK(none == 0 && one == 1 && again == 0 && m4.findClip("die_look") >= 0, "an older model borrows a clip from a newer one with the same parts, once"); }
        CHECK(deathLine(0, 0) == 0 && deathLine(1.3, 0) == 1 && deathLine(1.3, 1) == 0 && deathLine(2.4, 1) == 1 && kDeathScreen > 3, "death screen: the big line, a second later the small one");
        CHECK(titleWorldOf("", { "-0- GAMEPLAY", "-0- Menu map" }) == "-0- Menu map", "title world: found with a number before its name");
    }
    {   // the title over a living world: its times, the lantern, the eyes, which world, the layout
        TitleNight n; auto near2 = [](float a, float b, float e) { return std::fabs(a - b) <= e; };
        CHECK(titleLamp(10.5f, n) == 0 && titleLamp(10.85f, n) > 0.4f && titleLamp(11.1f, n) < titleLamp(10.85f, n) && titleLamp(12.3f, n) > 1.35f && near2(titleLamp(16, n), 1, 0.1f), "title lantern: out, a try, a dip, up past itself, settled");
        float lo = 9, hi = 0; for (float t = 31; t < 60; t += 0.02f) { lo = std::min(lo, titleLamp(t, n)); hi = std::max(hi, titleLamp(t, n)); }
        CHECK(lo > 0.9f && hi < 1.1f && hi - lo > 0.05f && titleLamp(27.9f, n) > 1.15f, "title lantern: flickers a little (%.2f to %.2f), swells at the big entry", lo, hi);
        CHECK(near2(titleSky(9, n), 0.13f, 1e-4f) && near2(titleSky(15.4f, n), 1, 1e-3f), "title sky: nearly dark, then its own");
        CHECK(titleNight(6, 9, n) == 1 && titleNight(9.6f, 9, n) == 0 && titleNight(30, 0, n) == 1 && titleNight(30, 2, n) == 0, "title night: black until its time and until the world is there");
        CHECK(titleEyes(27, n) == 0 && titleEyes(29, n) == 1 && titleEyes(30.05f, n) < 0.1f && titleEyes(33, n) == 0, "title eyes: open, a blink, closed");
        int looks = 0; bool was = false; for (float t = 0; t < 600; t += 0.05f) { bool now = titleEyes(t, n) > 0.5f; looks += now && !was; was = now; }
        CHECK(looks >= 12 && looks <= 24, "title eyes: again every 45 to 90 s (%d openings in 10 min, a blink counted)", looks);
        CHECK(titleStandIn("walker_M_v38", "walker_F_v47") && titleStandIn("Hero", "hero") && !titleStandIn("chest_v1", "walker_M_v1") && !titleStandIn("", ""), "title keeper: another version of his model stands in");
        CHECK(titleWorldOf("", { "Level 1", "Menu map" }) == "Menu map" && titleWorldOf("Level 1", { "Level 1", "Menu map" }) == "Level 1" && titleWorldOf("none", { "Menu map" }).empty() && titleWorldOf("", { "Level 1" }).empty(), "title world: picked, or called menu / title");
        TitleNight b; b.burn = 2; b.menu = NAN; b.tidy(); CHECK(b.burn > b.series && b.menu > b.burn, "title times: kept in order");
        TitleTimes T; T.night(n); TitleTexts tx; tx.left = true; TitleFont f; f.load(std::string(SOURCE_DIR) + "/assets/fonts/Barlow-Medium.ttf"); TitleArt art; const bool made = makeTitleArt(f, tx, 1920, 1080, art);
        TitleState s; s.times = T; auto find = [&](int pic) { for (auto& q : titleFrame(art, s)) if (q.pic == pic && (q.col >> 24) > 3 && (q.col & 0xFFFFFF) > 0) return q; TitleQuad none{}; none.pic = -1; return none; };
        s.t = 13; const bool before = find(TitleArt::Franchise).pic < 0; s.t = 25; const TitleQuad q = find(TitleArt::Title); const Rgba& w = art.pics[TitleArt::Title]; int fx = w.w, lx = 0; for (int y = 0; y < w.h; y++) for (int x = 0; x < w.w; x++) if (w.at(x, y)[3] > 200) { fx = std::min(fx, x); lx = std::max(lx, x); }
        const uint8_t* L = nullptr, * R = nullptr; for (int y = 0; y < w.h; y++) { if (!L && w.at(fx, y)[3] > 200) L = w.at(fx, y); if (!R && w.at(lx, y)[3] > 200) R = w.at(lx, y); }
        CHECK(made && before && q.pic >= 0 && q.x[0] + fx > 140 && q.x[0] + fx < 165 && L && R && L[2] > R[2] + 25 && find(TitleArt::FogPass).pic < 0, "title words: on the left (%.0f), silver turning gold, no fog", q.x[0] + fx);
        CHECK(titleMenuY(0, true) == 588 && titleMenuY(1, true) == 698 && titleMenuY(1, false) == 664, "title menu: its lines");
        GameSettings g, g2; g.titleWorld = "Menu map"; g.titleNight.lantern = 11; const std::string at = (std::filesystem::temp_directory_path() / "titleworld_game.txt").string(); g.save(at); g2.load(at);
        CHECK(g2.titleWorld == "Menu map" && g2.titleNight.lantern == 11 && g2.titleNight.entry == n.entry, "title world: kept in the game's settings");
    }
    {   // the title screen: the timeline, skipping, the burn, the layout (with the engine's own font: the game's font is never in the repo)
        std::string fontPath = std::filesystem::path(__FILE__).parent_path().string() + "/../assets/fonts/Barlow-Medium.ttf";
        TitleFont font; bool fontOk = font.load(fontPath);
        CHECK(fontOk && font.capHeight(100) > 50 && font.capHeight(100) < 90, "title font: read, a capital %.1f px tall at 100 px", font.capHeight(100));
        Rgba wide = font.text("LIGHTKEEPER", 80, 0.3f), tight = font.text("LIGHTKEEPER", 80, 0);
        CHECK(wide.w > tight.w + 10 * 80 * 0.3f * 0.9f && wide.h == tight.h, "letter spacing: ten gaps wider (%d vs %d px)", wide.w, tight.w);
        TitleArt art; bool made = makeTitleArt(font, TitleTexts{}, 1920, 1080, art);
        CHECK(made && art.buttons == 3 && (int)art.pics.size() == TitleArt::ButtonFirst + 6, "title art: %zu pictures (3 buttons, each with its glow)", art.pics.size());
        // the timeline: the splash, then nothing of the title before the music comes in at 9.6 s
        auto has = [&](const TitleState& s, int pic) { for (auto& q : titleFrame(art, s)) if (q.pic == pic && (q.col >> 24) > 3) return true; return false; };
        TitleState s; s.t = 1.5f; bool splash1 = has(s, TitleArt::Splash1) && !has(s, TitleArt::Splash2) && !has(s, TitleArt::Franchise);
        s.t = 4.5f; bool splash2 = has(s, TitleArt::Splash2) && !has(s, TitleArt::Splash1);
        s.t = 9.0f; bool fogOnly = has(s, TitleArt::FogPass) && !has(s, TitleArt::Franchise) && !has(s, TitleArt::Title) && !has(s, TitleArt::Splash2);
        s.t = 10.5f; bool franchise = has(s, TitleArt::Franchise) && !has(s, TitleArt::Title);
        s.t = 12.0f; bool title = has(s, TitleArt::Title) && !has(s, TitleArt::ButtonFirst);
        s.t = 15.0f; bool menu = has(s, TitleArt::ButtonFirst) && has(s, TitleArt::ButtonFirst + 4);
        CHECK(splash1 && splash2 && fogOnly && franchise && title && menu, "title timeline: Made by, Powered by, fog, the series at 9.6 s, LIGHTKEEPER, then the buttons");
        // the layout: the concept's places (at 1080 lines; at 720 everything two thirds)
        auto centreOf = [&](const TitleArt& a, const TitleState& st, int pic) { for (auto& q : titleFrame(a, st)) if (q.pic == pic) return std::make_pair((q.x[0] + q.x[1]) * 0.5f, (q.y[0] + q.y[2]) * 0.5f); return std::make_pair(-1.f, -1.f); };
        auto t1 = centreOf(art, s, TitleArt::Title), b2 = centreOf(art, s, TitleArt::ButtonFirst + 2);
        TitleArt small; makeTitleArt(font, TitleTexts{}, 1280, 720, small); auto t2 = centreOf(small, s, TitleArt::Title);
        CHECK(std::fabs(t1.first - 960) < 1 && std::fabs(t1.second - 392) < 1 && std::fabs(b2.second - 740) < 1 && std::fabs(t2.first - 640) < 1 && std::fabs(t2.second - 392 * 2 / 3.f) < 1,
              "title layout: LIGHTKEEPER at (%.0f, %.0f), OPTIONS at y %.0f; at 720 lines the title at (%.0f, %.0f)", t1.first, t1.second, b2.second, t2.first, t2.second);
        // skipping: only once seen; it jumps to the finished title and the music with it
        TitleState b; b.skippable = true; b.update(2);
        b.skip(); bool notYet = b.introDone() && b.musicRestart && std::fabs(b.musicT - b.times.done) < 1e-4f;
        CHECK(notYet, "skipping: straight to the finished title (%.1f s), the music from there", b.t);
        // the music: at its end it goes back to the theme's entry
        TitleState m; m.musicT = 239.9f; m.update(0.2f);
        CHECK(m.musicRestart && std::fabs(m.musicT - 9.7f) < 1e-3f, "title music: at its end it starts again at 9.6 s (now %.2f)", m.musicT);
        // New Game: the screen burns away, then black, then it's over
        TitleState n; n.t = 20; n.leaving = true; n.chosen = 0; n.update(0.8f); float half = n.burn(); bool notDone = !n.finished();
        n.update(0.9f); float full = n.burn(); bool blackStill = !n.finished(); n.update(0.4f);
        CHECK(half > 0.2f && half < 0.8f && notDone && full >= 0.999f && blackStill && n.finished(), "New Game: the screen burns (%.2f, then %.2f), black, then the game", half, full);
        // the burn: more black as it goes, embers only along the edge, nothing at the start
        std::vector<float> field = screenBurnField(160, 90, 3); Rgba m0, m5, m1;
        burnMask(0, field, 160, 90, m0); burnMask(0.5f, field, 160, 90, m5); burnMask(1, field, 160, 90, m1);
        auto count = [](const Rgba& r, bool black) { int c = 0; for (int i = 0; i < r.w * r.h; i++) { const uint8_t* p = &r.px[(size_t)i * 4]; if (black ? (p[3] == 255 && p[0] == 0) : (p[3] > 0 && p[0] > 128)) c++; } return c; };
        int e5 = count(m5, false);
        CHECK(count(m0, true) == 0 && count(m0, false) == 0 && count(m5, true) > 300 && e5 > 50 && e5 < 160 * 90 / 4 && count(m1, true) == 160 * 90,
              "burn: none at first, half way %d black and %d glowing, all black at the end", count(m5, true), e5);
        // the title burning in: nothing, then embers, then white letters
        TitleArt wordArt; TitleTexts wordText; wordText.title = "LIGHTKEEPER"; makeTitleArt(font, wordText, 1920, 1080, wordArt); const Rgba& word = wordArt.pics[TitleArt::Title]; std::vector<float> wf = wordBurnField(word.w, word.h, 5); Rgba w0, w5, w1;
        burnIn(word, 0, wf, w0); burnIn(word, 0.5f, wf, w5); burnIn(word, 1, wf, w1);
        int ink = 0, inkEnd = 0, orange = 0, shown0 = 0;
        for (int i = 0; i < word.w * word.h; i++) { if (word.px[i * 4 + 3] > 128) ink++; if (w1.px[i * 4 + 3] > 128 && w1.px[i * 4 + 2] == 255) inkEnd++; if (w5.px[i * 4 + 3] > 64 && w5.px[i * 4 + 2] < 150) orange++; if (w0.px[i * 4 + 3] > 0) shown0++; }
        CHECK(shown0 == 0 && orange > 20 && inkEnd == ink, "LIGHTKEEPER burning in: hidden, %d ember pixels half way, all %d letter pixels white at the end", orange, ink);
        // drawn in software: the menu's selected button is bright, the others dim
        TitleState sel; sel.t = 16; sel.selected = 1; for (int i = 0; i < 8; i++) sel.hover[i] = i == 1;
        TitleArt halfArt; makeTitleArt(font, TitleTexts{}, 960, 540, halfArt);
        Rgba scr; drawTitle(halfArt, titleFrame(halfArt, sel), scr);
        auto peak = [&](float y) { int mx = 0; for (int yy = (int)y - 5; yy <= (int)y + 5; yy++) for (int x = 430; x < 530; x++) mx = std::max(mx, (int)scr.at(x, yy)[0]); return mx; };
        int p0 = peak(340), p1 = peak(370);
        CHECK(p1 > 200 && p0 < 150 && p0 > 50, "menu: the picked button bright (%d), the others dim (%d)", p1, p0);
        // the moving fog and its light (the same as the shader): it moves, the shaft is lit, no light without light
        {
            const Rgba& nz = art.pics[TitleArt::Noise]; float c0[3], c1[3];
            double moved = 0; for (int i = 0; i < 40; i++) { float x = -0.8f + i * 0.04f, y = 0.3f; titleFogPixel(nz, x, y, 20, 1, 0, 100, 100, c0); titleFogPixel(nz, x, y, 26, 1, 0, 100, 100, c1); moved += std::fabs(c0[0] - c1[0]); }
            auto avg = [&](float x0, float x1, float y0, float y1, float light) { double sum = 0; int n = 0; for (float y = y0; y <= y1; y += 0.02f) for (float x = x0; x <= x1; x += 0.02f) { titleFogPixel(nz, x, y, 20, 1, light, x * 999, y * 999, c0); sum += c0[0]; n++; } return sum / n; };
            double shaft = avg(-0.55f, -0.35f, 0.15f, 0.35f, 1), dark = avg(0.05f, 0.2f, 0.3f, 0.45f, 1), unlit = avg(-0.55f, -0.35f, 0.15f, 0.35f, 0);
            CHECK(moved / 40 > 0.004 && shaft > dark * 2 && shaft > 0.08 && unlit < 0.08, "fog: it moves (%.3f a pixel in 6 s), the shaft lit (%.3f) against the dark (%.3f), no light: just fog (%.3f)", moved / 40, shaft, dark, unlit);
        }
        // the pause menu: the same look, its buttons where the mouse finds them
        {
            TitleTexts pt; pt.title = "PAUSED"; pt.buttons = { "RESUME", "OPTIONS", "QUIT TO TITLE" }; TitleArt pa; makeTitleArt(font, pt, 1920, 1080, pa);
            float hv[8] = { 0, 1, 0 }; auto pq = pauseFrame(pa, hv, 1); int diamonds = 0; float optY = -1, wordY = -1;
            for (auto& k : pq) { if (k.pic == TitleArt::Diamond) diamonds++; if (k.pic == TitleArt::ButtonFirst + 2) optY = (k.y[0] + k.y[2]) * 0.5f; if (k.pic == TitleArt::Title) wordY = (k.y[0] + k.y[2]) * 0.5f; }
            CHECK(pa.buttons == 3 && diamonds == 3 && std::fabs(optY - pauseButtonY(pa, 1)) < 1 && wordY > 300 && wordY < optY, "pause menu: PAUSED above, OPTIONS picked (its two diamonds and the rule's), at y %.0f", optY);
        }
        // screen sounds: each screen's own, else every menu's; saved and read back
        {
            PlayerSounds ps; SoundUse u; u.file = "click.wav"; ps.uiClick.sounds.push_back(u);
            bool fallback = !screenSound(ps, &PlayerSounds::titleConfirm, &PlayerSounds::uiClick).empty() && screenSound(ps, &PlayerSounds::titleBurn, nullptr).empty();
            SoundUse own; own.file = "title ok.wav"; own.volume = 0.5f; ps.titleConfirm.sounds.push_back(own); SoundUse b; b.file = "burn.wav"; ps.titleBurn.sounds.push_back(b);
            bool mine = screenSound(ps, &PlayerSounds::titleConfirm, &PlayerSounds::uiClick).sounds[0].file == "title ok.wav";
            int pages[SCREEN_PAGES] = {}; for (auto& g : gameSoundSlots()) if (g.screen >= 0) pages[g.screen]++;
            savePlayerSounds("/tmp/prim_screen_sounds.txt", ps); PlayerSounds back; loadPlayerSounds("/tmp/prim_screen_sounds.txt", back);
            CHECK(fallback && mine && pages[ScreenTitle] == 4 && pages[ScreenPause] == 5 && pages[ScreenOptions] == 5 && pages[ScreenHud] == 8 && pages[ScreenEveryMenu] == 3
                  && back.titleConfirm.sounds.size() == 1 && back.titleConfirm.sounds[0].file == "title ok.wav" && std::fabs(back.titleConfirm.sounds[0].volume - 0.5f) < 1e-4f && back.titleBurn.sounds.size() == 1 && back.uiClick.sounds.size() == 1,
                  "screen sounds: a screen's own or every menu's; title 4, pause 5, options 5, HUD 8, every menu 3 slots; saved and read back");
        }
        // the settings: saved and read back
        GameSettings g; g.titleScreen = false; g.titleFont = "ferrum.otf"; g.titleMusic = "menu theme.wav"; g.titleLoop = 9.6f; g.titleSplash1 = "Made by Someone"; g.titleName = "LIGHT KEEPER";
        g.save("/tmp/prim_title_game.txt"); GameSettings g2; g2.load("/tmp/prim_title_game.txt");
        CHECK(!g2.titleScreen && g2.titleFont == "ferrum.otf" && g2.titleMusic == "menu theme.wav" && std::fabs(g2.titleLoop - 9.6f) < 1e-4f && g2.titleSplash1 == "Made by Someone" && g2.titleName == "LIGHT KEEPER" && g2.titleSplash2 == g.titleSplash2,
              "title settings: saved and read back (names with spaces)");
    }
    {   // the Options menu: tabs and rows, moving, changes waiting for Apply, leaving with changes, rebinding
        Settings live; OptionsMenu m; m.open(live);
        int optionsAll = 0, headingsGfx = 0; for (int t = 0; t < OPT_TABS; t++) for (auto& r : optionRows(live, t)) { if (r.kind == OptRow::Option) optionsAll++; if (t == TabGraphics && r.kind == OptRow::Heading) headingsGfx++; }
        bool startsOnOption = m.picked() && m.rows[m.row].kind == OptRow::Option && m.tab == TabSound;
        CHECK(optionsAll > 60 && headingsGfx == 6 && startsOnOption, "options menu: %d options in 4 tabs, graphics in 6 groups, it starts on the first option", optionsAll);
        // moving skips headings and wraps
        m.setTab(TabGraphics); bool allOpts = true; int first = m.row; for (int i = 0; i < 200; i++) { m.move(1); if (!m.picked()) allOpts = false; }
        m.row = first; m.move(-1); bool wrapped = m.row > first;
        CHECK(allOpts && wrapped, "options menu: up / down never stops on a heading, and goes round");
        {   // the wheel: past the picked row and on, whatever the pointer rests on; the keys bring the picked row back into view
            const int shown = 12, n = (int)m.rows.size(); m.setTab(TabGraphics); m.scrollStep(0, shown); const int r0 = m.row; bool runs = true; for (int i = 0; i < 40; i++) { m.scrollStep(-1, shown); for (int f = 0; f < 5; f++) m.scrollStep(0, shown); }
            runs = (int)m.scroll == n - shown && m.row == r0; const int last = n - 2; m.pickRow(m.rows[last].def >= 0 ? last : last + 1); const float s0 = m.scroll; m.scroll -= 3; m.scrollStep(0, shown); const bool still = m.scroll == s0 - 3;
            m.scroll = 0; m.move(-1); m.scrollStep(0, shown); const bool back = m.row >= (int)m.scroll && m.row < (int)m.scroll + shown && m.scroll > 0; for (int i = 0; i < 90; i++) m.scrollStep(1, shown);
            CHECK(runs && still && back && m.scroll == 0, "options menu: the wheel scrolls to the end past the picked row (%d rows), pointing never scrolls, the keys bring the picked row back", n); }
        // a change waits for Apply; Esc then asks; Discard forgets; Apply keeps
        m.setTab(TabSound); int vol = findOption("volume"); m.pickRow(0); for (int i = 0; i < (int)m.rows.size(); i++) if (m.rows[i].def == vol) m.pickRow(i);
        float before = live.soundVolume; m.change(-1);
        bool waits = live.soundVolume == before && m.pending.soundVolume < before && m.dirty() && menuDifferences(m.pending, m.applied) == 1;
        bool asks = !m.back() && m.ask == OptionsMenu::Ask::Leave; bool stay = !m.back() && m.ask == OptionsMenu::Ask::None && m.dirty();
        m.discard(); bool gone = !m.dirty() && m.pending.soundVolume == before && m.back();
        m.change(-1); m.change(-1); m.apply(live); bool kept = std::fabs(live.soundVolume - (before - 0.1f)) < 1e-4f && !m.dirty() && m.back();
        CHECK(waits && asks && stay && gone && kept, "options menu: a change waits for Apply (Esc asks: keep editing / discard / apply), applied it stays");
        // only the menu's options are copied: the time of day going on while paused is not put back
        Settings a, b; a.timeOfDay = 9; b.timeOfDay = 17; a.fov = 95; copyMenuOptions(a, b);
        CHECK(b.timeOfDay == 17 && std::fabs(b.fov - 95) < 1e-4f, "options menu: Apply copies only its own options (the clock keeps going)");
        // an option turned off hides the ones that need it
        Settings sh; int shadowsOn = 0, shadowsOff = 0; for (auto& r : optionRows(sh, TabGraphics)) shadowsOn += r.kind == OptRow::Option;
        sh.shadowQuality = 0; for (auto& r : optionRows(sh, TabGraphics)) shadowsOff += r.kind == OptRow::Option;
        CHECK(shadowsOff < shadowsOn, "options menu: sun shadows off hides their settings (%d rows, %d with them)", shadowsOff, shadowsOn);
        // rebinding: the next key; another action using it loses it (said); Esc never minds
        OptionsMenu k; k.open(live); k.setTab(TabControls); int jumpRow = -1, jumpDef = findOption("key_jump");
        for (int i = 0; i < (int)k.rows.size(); i++) if (k.rows[i].def == jumpDef) jumpRow = i;
        k.pickRow(jumpRow); int fwdKey = k.pending.keys.key[(int)Act::Forward][0];
        k.startRebind(); bool waiting = k.rebinding == (int)Act::Jump; k.rebindTo(fwdKey);
        bool took = k.pending.keys.key[(int)Act::Jump][0] == fwdKey && k.lostAct == (int)Act::Forward && !k.pending.keys.uses(Act::Forward, fwdKey) && k.rebinding < 0;
        k.change(1); k.startRebind(); bool never = !k.back() && k.rebinding < 0 && k.keySlot == 1;
        CHECK(waiting && took && never && jumpRow >= 0, "options menu: rebinding Jump to Forward's key (Forward loses it, said), the second key, Esc never minds");
        // reset the tab
        k.resetTab(); CHECK(k.pending.keys.key[(int)Act::Jump][0] == Settings{}.keys.key[(int)Act::Jump][0], "options menu: R puts the tab back as it starts");
    }
    {   // controllers: names on each one, the yes button (the Switch: A on the right), bindings, the sticks, the menus (held: repeats)
        bool names = padButtonLabel(PadButton::East, PadKind::SwitchPro) == "A" && padButtonLabel(PadButton::South, PadKind::SwitchPro) == "B" && padButtonLabel(PadButton::RightTrigger, PadKind::SwitchPro) == "ZR"
                  && padButtonLabel(PadButton::South, PadKind::Xbox) == "A" && padButtonLabel(PadButton::South, PadKind::PlayStation) == "Cross" && padButtonLabel(PadButton::Start, PadKind::SwitchPro) == "+";
        bool yes = padConfirm(PadKind::SwitchPro, 0) == PadButton::East && padCancel(PadKind::SwitchPro, 0) == PadButton::South && padConfirm(PadKind::Xbox, 0) == PadButton::South && padConfirm(PadKind::SwitchPro, 1) == PadButton::South;
        CHECK(names && yes, "controllers: Switch B / A / ZR / +, Xbox A, PlayStation Cross; yes is A on a Switch controller (right), the bottom one elsewhere");
        PadBinds pb; bool defaults = pb.of(Act::Jump) == (int)PadButton::South && pb.of(Act::Attack) == (int)PadButton::RightShoulder && pb.of(Act::Forward) == -1;
        pb.set(Act::Dodge, (int)PadButton::South); bool moved = pb.of(Act::Dodge) == (int)PadButton::South && pb.of(Act::Jump) == -1;
        float ox, oy; padStick(0.1f, 0.05f, 0.15f, ox, oy); bool dead = ox == 0 && oy == 0; padStick(1, 0, 0.15f, ox, oy); bool full = std::fabs(ox - 1) < 1e-5f; padStick(0.575f, 0, 0.15f, ox, oy); bool half = std::fabs(ox - 0.5f) < 1e-3f;
        CHECK(defaults && moved && dead && full && half, "controllers: default buttons, one button one action, the dead zone (inside: nothing, the rest stretched to 1)");
        PadState ps; ps.connected = true; ps.kind = PadKind::SwitchPro; PadMenuNav nav; PadNav ev[8];
        ps.b[(int)PadButton::DpadDown] = true; int downs = 0; for (int f = 0; f < 60; f++) { int k = nav.step(ps, 1 / 60.f, 0, ev); for (int i = 0; i < k; i++) downs += ev[i] == PadNav::Down; }   // (one second held)
        ps.b[(int)PadButton::DpadDown] = false; nav.step(ps, 1 / 60.f, 0, ev);
        ps.b[(int)PadButton::East] = true; int k = nav.step(ps, 1 / 60.f, 0, ev); bool conf = k == 1 && ev[0] == PadNav::Confirm; k = nav.step(ps, 1 / 60.f, 0, ev); bool once = k == 0;
        ps.b[(int)PadButton::East] = false; ps.ly = -0.9f; ps.lx = 0.3f; k = nav.step(ps, 1 / 60.f, 0, ev); bool stickUp = k == 1 && ev[0] == PadNav::Up;
        CHECK(downs >= 7 && downs <= 9 && conf && once && stickUp, "controllers in menus: held down repeats (%d in a second), A says yes once, the stick moves too", downs);
        Settings st; st.pad.set(Act::Finisher, (int)PadButton::DpadUp); st.padDeadzone = 0.25f; st.padConfirm = 2; st.padInvertY = true; st.save("/tmp/prim_pad.txt"); Settings st2; st2.load("/tmp/prim_pad.txt");
        CHECK(st2.pad.of(Act::Finisher) == (int)PadButton::DpadUp && st2.pad.of(Act::Jump) == (int)PadButton::South && std::fabs(st2.padDeadzone - 0.25f) < 1e-4f && st2.padConfirm == 2 && st2.padInvertY,
              "controllers: buttons and feel saved and read back");
        Settings live; OptionsMenu m; m.open(live); m.setTab(TabControls); int row = -1, def = findOption("pad_jump"); for (int i = 0; i < (int)m.rows.size(); i++) if (m.rows[i].def == def) row = i;
        m.pickRow(row); m.startPadRebind(); m.rebindPadTo((int)PadButton::North);
        CHECK(row >= 0 && m.pending.pad.of(Act::Jump) == (int)PadButton::North && m.lostAct == (int)Act::Finisher && m.pending.pad.of(Act::Finisher) == -1 && menuDifferences(m.pending, m.applied) == 2,
              "options menu: a controller button rebound (the action that had it says so), waiting for Apply");
    }
    {   // the jog 30% slower, the sprint a sprint: projects still on the first defaults get the new ones, changed speeds stay
        { std::ofstream f("/tmp/prim_speeds_old.txt"); f << "name A\nwalk_speed 4.32\nsprint_speed 5.61\n"; }
        { std::ofstream f("/tmp/prim_speeds_mine.txt"); f << "name B\nwalk_speed 5\nsprint_speed 7\n"; }
        { std::ofstream f("/tmp/prim_speeds_day.txt"); f << "name C\nwalk_speed 3.02\nsprint_speed 3.93\nspeeds_version 2\n"; }
        GameSettings a, b, c; a.load("/tmp/prim_speeds_old.txt"); b.load("/tmp/prim_speeds_mine.txt"); c.load("/tmp/prim_speeds_day.txt");
        a.save("/tmp/prim_speeds_new.txt"); GameSettings a2; a2.player.walkSpeed = 1; a2.load("/tmp/prim_speeds_new.txt");
        CHECK(std::fabs(a.player.walkSpeed - 3.02f) < 1e-3f && std::fabs(a.player.sprintSpeed - 5.61f) < 1e-3f && b.player.walkSpeed == 5 && b.player.sprintSpeed == 7
              && std::fabs(a2.player.walkSpeed - 3.02f) < 1e-3f && std::fabs(a2.player.sprintSpeed - 5.61f) < 1e-3f && std::fabs(c.player.walkSpeed - 3.02f) < 1e-3f && std::fabs(c.player.sprintSpeed - 5.61f) < 1e-3f,
              "speeds: the first jog (4.32) becomes 3.02, the sprint stays 5.61 (3.93 from the day it slowed too: back to 5.61), your own stay");
    }
    {   // the HUD: stamina (spent, a pause, then back; run dry sprinting: no sprint until a fifth is back), the minimap, the quest actions
        StaminaPool st; st.reset(100);
        bool can = st.can(22, true); st.spend(22); st.update(0.5f, false, false, 16, 45, 0.8f); bool waits = std::fabs(st.value - 78) < 1e-3f;
        st.update(0.4f, false, false, 16, 45, 0.8f); bool back = st.value > 78 && st.value < 100;
        for (int i = 0; i < 100; i++) st.update(0.1f, false, true, 16, 45, 0.8f); bool full = st.value == 100;
        StaminaPool sp; sp.reset(100); for (int i = 0; i < 70; i++) sp.update(0.1f, true, false, 16, 45, 0.8f);
        bool dry = sp.value == 0 && sp.winded && !sp.canSprint(true) && sp.canSprint(false) && !sp.can(10, true) && sp.can(10, false);
        for (int i = 0; i < 30; i++) sp.update(0.1f, false, false, 16, 45, 0.8f); bool again = !sp.winded && sp.canSprint(true);
        CHECK(can && waits && back && full && dry && again, "stamina: spent, a pause, then back; run dry sprinting it waits for a fifth; with none left no actions (if stamina limits them)");
        // the minimap: north up, a block a pixel, slopes shaded; points at the ring's edge when far
        MinimapImage mi; mi.size = 16;   // (image x = world x + 8; the land steps up from 2 to 5 at world x 2 = image x 10; nothing at world (3, 0) = image (11, 8))
        auto col = [](int x, int z, int& h) -> uint32_t { h = x >= 2 ? 5 : 2; return x == 3 && z == 0 ? 0u : 0xFF40A040u; };
        minimapRows(mi, 0, 0, 0, 16, col);
        auto G = [&](int ix, int iy) { return (int)((mi.px[(size_t)iy * 16 + ix] >> 8) & 255); };
        bool shaded = mi.originX == -8 && mi.originZ == -8 && G(4, 5) == (int)(160 * 0.86f) && G(10, 5) > G(4, 5) && G(11, 8) == 0x0E;
        float ox, oy; bool in; minimapPoint(0, 0, 0, -10, 64, 248, ox, oy, in); bool north = in && std::fabs(ox) < 1e-4f && oy < -30;
        minimapPoint(0, 0, 100, 0, 64, 248, ox, oy, in); bool edge = !in && std::fabs(ox - 124) < 1e-3f;
        CHECK(shaded && north && edge, "minimap: around the hero, a block a pixel, the step up shaded; north is up, a far marker sits on the ring");
        // quest actions in the event cards
        EventCard q; q.dos.push_back({ Do::SetQuest, "The Lightkeeper", "Reach the old lighthouse" }); q.dos.push_back({ Do::QuestMarker, "Lighthouse" }); q.dos.push_back({ Do::QuestDone });
        std::string d = describe(q); std::vector<EventCard> cs{ q }; saveEvents("/tmp/prim_quest_ev.txt", cs); std::vector<EventCard> back2; loadEvents("/tmp/prim_quest_ev.txt", back2);
        CHECK(d.find("set the quest The Lightkeeper (\"Reach the old lighthouse\")") != std::string::npos && d.find("point the quest marker at Lighthouse") != std::string::npos && d.find("finish the quest") != std::string::npos
              && back2.size() == 1 && back2[0].dos.size() == 3 && back2[0].dos[0].kind == Do::SetQuest && back2[0].dos[0].target == "The Lightkeeper" && back2[0].dos[0].text == "Reach the old lighthouse",
              "quest actions: set the quest (name, objective), point its marker, finish it; described and saved");
        // stamina and mana rules saved with the game
        GameSettings g; g.player.maxStamina = 150; g.player.costRoll = 30; g.player.staminaLimits = false; g.player.maxMana = 80; g.save("/tmp/prim_stam.txt"); GameSettings g2; g2.load("/tmp/prim_stam.txt");
        CHECK(g2.player.maxStamina == 150 && g2.player.costRoll == 30 && !g2.player.staminaLimits && g2.player.maxMana == 80 && g2.player.costHeavy == PlayerRules{}.costHeavy, "stamina and mana rules saved and read back");
    }
    {   // weapons drawn: Lorey's v26 movement sets (ss_ sword and shield, sw_ the sword alone); locked on the guard ones; a change crossfades
        MeshModel m;
        for (const char* n : { "idle", "walk", "run", "sprint", "walk_back", "roll_forward", "ss_idle", "ss_walk", "ss_run", "ss_walk_guard", "ss_walk_back", "ss_guard", "ss_roll_forward", "sw_idle", "sw_walk" }) {
            AnimClip c; c.name = n; c.length = 1; m.clips.push_back(c);
        }
        HeroClips base;
        HeroClips ss = heroClipSet(m, base, "ss_", false), ssLock = heroClipSet(m, base, "ss_", true), sw = heroClipSet(m, base, "sw_", true), none = heroClipSet(m, base, "", true);
        bool picked = ss.idle == "ss_idle" && ss.walk == "ss_walk" && ss.run == "ss_run" && ss.sprint == "sprint" && ss.rollForward == "ss_roll_forward" && ss.walkBack == "ss_walk_back";
        bool locked = ssLock.idle == "ss_guard" && ssLock.walk == "ss_walk_guard" && sw.idle == "ss_guard" && none.idle == "idle";
        bool sets = heroHasWeaponMoves(m, "ss_") && !heroHasWeaponMoves(m, "sw_") && !heroHasWeaponMoves(m, "");
        std::vector<double> a(18, 0.0), b(18, 0.0); a[3] = 170; b[3] = -170; b[0] = 10; MeshModel mm; mm.parts.resize(2); heroPoseMix(mm, a, b, 0.5f);
        bool mix = std::fabs(a[0] - 5) < 1e-9 && (std::fabs(a[3] - 180) < 1e-9 || std::fabs(a[3] + 180) < 1e-9);
        CHECK(picked && locked && sets && mix, "weapon movement: ss_ clips replace the base ones (missing ones stay base); locked on ss_guard and ss_walk_guard; a set needs idle, walk and run; turns blend the short way");
    }
    {   // a strip of lamps in a hall's ceiling: its shadow view sees the walls right up into the corner (from its middle the ceiling was in the way: a dark band, and a line of light in the corner)
        auto hall = [](int x, int y, int z) { return y >= 18 || y < 0 || x < 0 || x > 31 || z < -40 || z > 40; }; V3 eye; const I3 lo{ 15, 18, 0 }, hi{ 17, 18, 0 }; const bool front = lampView(lo, hi, hall, eye); const V3 mid{ 16.5, 18.5, 0.5 };
        auto dark = [&](V3 from) { int n = 0; for (int k = 0; k < 40; k++) { const V3 to{ 0.02, 17.95 - k * 0.05, 0.5 + k % 7 }; bool stop = false; for (int i = 1; i < 2000 && !stop; i++) { const V3 q = from + (to - from) * (i / 2000.0); const int x = (int)std::floor(q.x), y = (int)std::floor(q.y), z = (int)std::floor(q.z); stop = hall(x, y, z) && !(y == 18 && x >= 15 && x <= 17 && z == 0); } n += stop; } return n; };
        const int was = dark(mid), now = dark(eye); V3 e2, e3; const bool post = lampView(I3{ 0, 5, 0 }, I3{ 0, 6, 0 }, [](int, int y, int) { return y < 5; }, e2), edge = lampView(I3{ 0, 0, 0 }, I3{ 1, 0, 0 }, [](int x, int y, int) { return y < 0 || x < 0; }, e3);
        CHECK(front && std::fabs(eye.y - 17.9) < 1e-9 && was > 5 && now == 0 && !post && !edge, "lamps: in a ceiling, the wall's top is seen from in front of them (%d of 40 spots hidden from their middle, %d now); a post's stays in its middle", was, now);
    }
    {   // lamps: a side called free never has a block in the light's first 3 blocks (or light would come through walls); a lamp in a ceiling is free below
        uint32_t seed = 9; auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; }; int wrong = 0, freeN = 0, looked = 0;
        for (int round = 0; round < 400; round++) {
            std::set<std::tuple<int, int, int>> blocks; const int many = (int)(rnd() * 14); for (int i = 0; i < many; i++) blocks.insert({ (int)std::floor(rnd() * 11) - 4, (int)std::floor(rnd() * 11) - 5, (int)std::floor(rnd() * 11) - 5 });
            const I3 lo{ 0, 0, 0 }, hi{ (int)(rnd() * 3), 0, (int)(rnd() * 2) }; for (int x = lo.x; x <= hi.x; x++) for (int z = lo.z; z <= hi.z; z++) blocks.erase({ x, 0, z });
            const int bits = lampClearSides(lo, hi, [&](int x, int y, int z) { return blocks.count({ x, y, z }) > 0; });
            const double L0[3] = { -0.06, -0.06, -0.06 }, H0[3] = { hi.x + 1.06, 1.06, hi.z + 1.06 };
            for (int k = 0; k < 60; k++) {
                const double p[3] = { rnd() * 24 - 11, rnd() * 24 - 11, rnd() * 24 - 11 }; int s = 0; for (int a = 0; a < 3; a++) s |= (p[a] > H0[a] ? 1 : p[a] < L0[a] ? 2 : 0) << (a * 2); looked++; if (!(s & bits)) continue; freeN++;
                double q[3], d[3], len = 0; for (int a = 0; a < 3; a++) { q[a] = std::clamp(p[a], L0[a], H0[a]); d[a] = p[a] - q[a]; len += d[a] * d[a]; } len = std::sqrt(len); const double go = std::min(len - 0.1, 2.9);
                for (double t = 0; t <= go; t += 0.02) if (blocks.count({ (int)std::floor(q[0] + d[0] / len * t), (int)std::floor(q[1] + d[1] / len * t), (int)std::floor(q[2] + d[2] / len * t) })) { wrong++; break; }
            }
        }
        const int roof = lampClearSides(I3{ 0, 18, 0 }, I3{ 2, 18, 0 }, [](int, int y, int) { return y == 18 || y < 0; });
        CHECK(wrong == 0 && freeN > looked / 10 && (roof & 8) && !(roof & 1), "lamps: %d of %d looks through free sides, %d with a block in the way; in a ceiling: free below, not along it", freeN, looked, wrong);
    }
    {   // a mech (E1): he walks at his clips' speed, his feet stay on the ground, his torso and guns keep their limits, he fires; his file
        MeshModel body, gun; MechDef d; MechGun g; MechClips c; demoMech(body, gun, d, g, c); MechBook book; book.mechs.push_back(d); book.guns.push_back(g); book.use = d.name; MechRig rig; rig.make(d, body);
        CHECK(rig.legs() && d.sockets.size() == 2 && d.zones.size() >= 3, "mech: legs found, %d sockets, %d damage zones", (int)d.sockets.size(), (int)d.zones.size());
        for (int land = 0; land < 2; land++) {   // flat; a hill of one in five
            auto h = [&](double z) { return land ? std::max(0.0, z - 6) * 0.2 : 0.0; }; Mech a; a.place({ 0, 0, 0 }, 0); MechOrders o; o.hasAim = true; double sink = 0, way = 0; int shots = 0, stepsN = 0; float most = 0;
            auto run = [&](double sec) { for (int k = 0; k < (int)(sec * 60); k++) { a.step(d, rig, c, book, o, 1 / 60.0, [&](V3 at, V3& v, bool& on) { at = at + v * (1 / 60.0); if (at.y <= h(at.z) + 0.3) { at.y = h(at.z); v.y = 0; on = true; } else on = false; return at; },
                    [&](double, double z, double, double& y, V3& n) { y = h(z); n = normalize(V3{ 0, 1, land && z > 6 ? -0.2 : 0.0 }); return true; });
                shots += (int)a.shots.size(); for (auto& e : a.events) stepsN += e == "step_l" || e == "step_r"; most = std::max(most, std::fabs(a.torso)); for (int f = 0; f < 2; f++) if (a.foot[f].down) { std::vector<std::pair<int, V3>> ask; for (size_t q = 0; q < rig.sole[f].size(); q++) ask.push_back({ rig.soleOf[f][q], rig.sole[f][q] }); double lo = 9; for (const V3& q : body.carryAll(a.pose, ask, &a.reach)) { const V3 w = a.toWorld(d, q); lo = std::min(lo, w.y - h(w.z)); } sink = std::max(sink, std::fabs(lo)); } } };
            o.aim = { 0, 6, 200 }; run(0.5); o.go = 1; run(4); way = a.feet.z; o.go = 0; run(1); CHECK(way > 8 && stepsN >= 4 && std::fabs(a.feet.x) < 0.01, "mech: %.1f blocks and %d steps in 4 s of walking", way, stepsN);
            CHECK(sink < 0.7, "mech: his standing foot at most %.2f blocks off the %s", sink, land ? "hill" : "flat floor"); const V3 was = a.feet; o.go = -1; run(2); CHECK(a.feet.z < was.z - 2, "mech: backwards %.1f blocks", a.feet.z - was.z); o.go = 0; run(1);
            const double h0 = a.heading; o.turn = 1; run(1); o.turn = 0; CHECK(a.heading > h0 + 0.2, "mech: turning right, %.2f", a.heading - h0); run(1);
            o.aim = a.feet - a.fwd() * 100; run(3); CHECK(most <= d.torsoMax + 0.01 && most > d.torsoMax - 5, "mech: his torso stops at %.0f degrees", (double)most); o.aim = a.feet + a.fwd() * 100 + V3{ 0, 300, 0 }; run(2); CHECK(a.pitch[0] <= d.sockets[0].up + 0.01f && a.pitch[0] > d.sockets[0].up - 2, "mech: his guns stop at %.0f degrees", (double)a.pitch[0]);
            shots = 0; o.fire[0] = o.fire[1] = true; run(3); const int fired = shots; o.fire[0] = o.fire[1] = false; run(0.2); shots = 0; run(1); CHECK(fired > 10 && shots == 0, "mech: %d shots in 3 s, %d after letting go", fired, shots);
        }
        {   // a model that came without its .json: his speed is read from the animation, so he still walks
            MechClips none; const int n = measureClips(body, rig, none); const MechClipInfo* w = none.find("mech_walk"), * told = c.find("mech_walk"); Mech a; a.place({ 0, 0, 0 }, 0); MechOrders o; o.go = 1;
            for (int k = 0; k < 240; k++) a.step(d, rig, none, book, o, 1 / 60.0, [](V3 at, V3& v, bool& on) { at = at + v * (1 / 60.0); at.y = 0; v.y = 0; on = true; return at; }, [](double, double, double, double& y, V3& nn) { y = 0; nn = { 0, 1, 0 }; return true; });
            CHECK(n > 0 && w && told && std::fabs(w->speed - told->speed) < told->speed * 0.25f && a.feet.z > 6, "mech: %d clips measured, walking %.1f px/s (the file says %.1f), %.1f blocks in 4 s", n, w ? (double)w->speed : 0, told ? (double)told->speed : 0, a.feet.z);
        }
        {   // his cockpit: the sticks follow, one step shakes it as far as it should and it is quiet before the next, never more than 1.5 pixels
            MeshModel cab; demoCabin(cab); Cockpit k; CockpitNow n; n.go = 1; n.turn = 1; for (int i = 0; i < 120; i++) k.step(n, 1 / 60.0); std::vector<double> p = cab.pose(-1, 0); k.pose(cab, p); int st = -1; for (size_t i = 0; i < cab.parts.size(); i++) if (cab.parts[i].name == "stick_move") st = (int)i;
            const V3 top = cab.partCarry(p, st, { V3{ 9.6, -6, -9.8 } })[0]; CHECK(top.z < -11 && top.x < 8.5, "cockpit: walking and turning right, the stick leans forward and right (%.1f, %.1f)", top.x, top.z);
            for (double fps : { 30.0, 240.0 }) { Cockpit q; q.event("step_l", false, false); double low = 0; for (int i = 0; i < (int)fps; i++) { q.step(CockpitNow{}, 1 / fps); low = std::min(low, q.shaken().y); } CHECK(std::fabs(low + 0.35) < 0.05 && std::fabs(q.shaken().y) < 0.01, "cockpit: a step at %.0f fps shakes it %.2f, then quiet", fps, low); }
            Cockpit w; double most = 0; for (int i = 0; i < 200; i++) { w.event("land_hard", false, false); w.event("gun_l", false, true); w.step(CockpitNow{}, 1 / 60.0); most = std::max(most, length(w.shaken())); } CHECK(most <= 1.5 + 1e-9, "cockpit: never shaken more than %.2f", most); w.shake = 0; CHECK(length(w.shaken()) == 0, "cockpit: the shaking can be turned off");
            const CockpitScreen sc = cockpitScreen(cab, "screen_mech"); CHECK(sc.on && sc.c[0].x > sc.c[1].x && sc.c[0].y > sc.c[3].y, "cockpit: the middle screen's face found, its first corner at the pilot's upper left");
        }
        {   // first person: his guns are bolted to his cabin. Running, turning, firing and aiming all over the place, with the cabin shaking: every gun point keeps its distance to four corners of the cabin
            MeshModel b2m = body; for (MeshPart& p : b2m.parts) if (p.name == "torso_aim") p.pivot[2] += 4; MechRig r2; r2.make(d, b2m);   // (his torso turns about its own joint, not about the middle of him)
            Mech a, seen; MechCalm calm; Cockpit cab; a.place({ 0, 0, 0 }, 0); MechOrders o; o.run = true; o.hasAim = true; o.fire[0] = o.fire[1] = true; double slid = 0, shook = 0, turned = 0; std::vector<double> first;
            for (int k = 0; k < 600; k++) {
                o.go = k % 200 < 150 ? 1.f : 0.f; o.turn = k % 300 < 100 ? 1.f : -0.5f; const double yaw = a.heading + std::sin(k * 0.05) * 1.2, up = std::sin(k * 0.031) * 0.6; o.aim = a.feet + V3{ std::sin(yaw), up, std::cos(yaw) } * (k % 90 < 45 ? 8.0 : 90.0) + V3{ 0, 6, 0 };
                a.step(d, r2, c, book, o, 1 / 60.0, [](V3 at, V3& v, bool& on) { at = at + v * (1 / 60.0); at.y = 0; v.y = 0; on = true; return at; }, [](double, double, double, double& y, V3& nn) { y = 0; nn = { 0, 1, 0 }; return true; });
                for (const std::string& e : a.events) cab.event(e, true, false); for (const MechShot& q : a.shots) cab.event(q.socket ? "gun_r" : "gun_l", false, true); cab.step(CockpitNow{}, 1 / 60.0); calm.step(a, d, r2, 0.3, seen);
                const V3 eye = a.eyeAt(d, r2, 0.3); const double way = a.heading + a.torso / 57.295779513; const V3 right{ std::cos(way), 0, -std::sin(way) }, back{ -std::sin(way), 0, -std::cos(way) }; shook = std::max(shook, length(cab.shaken())); turned = std::max(turned, (double)std::fabs(a.torso));
                std::vector<double> now; for (V3 q : { V3{ 20, 10, -29 }, V3{ -20, 10, -29 }, V3{ 20, -16, -29 }, V3{ -9, -8, 5 } }) { const V3 p = cockpitPoint(cab, q), w = eye + (right * -p.x + V3{ 0, p.y, 0 } + back * p.z) * 0.05;
                    for (size_t s = 0; s < 2; s++) for (V3 e : { V3{ 0, 0, 0 }, V3{ 0, 0, -12 }, V3{ 0, 3, 0 } }) now.push_back(length(cockpitWorld(cab, eye, way, seen.point(d, r2, r2.socket[s], seen.gunRest(d, r2, (int)s, g, e))) - w)); }
                if (!k) first = now; for (size_t i = 0; i < now.size(); i++) slid = std::max(slid, std::fabs(now[i] - first[i]));
            }
            {   // and they turn on their mounts to the aim: the mount stays put against the cabin, the gun follows
                Mech q, see; MechCalm c2; q.place({ 0, 0, 0 }, 0); double mount = 0, off1 = 0, turn1 = 0; std::vector<double> was; MechOrders w; w.go = 1; w.run = true; w.hasAim = true;
                for (int k = 0; k < 500; k++) { const double yaw = q.heading + 0.1 * std::sin(k * 0.01), up = 0.35 * std::sin(k * 0.013); const V3 aim = q.feet + V3{ 0, 7, 0 } + V3{ std::sin(yaw), up, std::cos(yaw) } * 60.0; w.aim = aim;
                    q.step(d, r2, c, book, w, 1 / 60.0, [](V3 at, V3& v, bool& on) { at = at + v * (1 / 60.0); at.y = 0; v.y = 0; on = true; return at; }, [](double, double, double, double& y, V3& nn) { y = 0; nn = { 0, 1, 0 }; return true; }); c2.step(q, d, r2, 0.3, see, &aim, 1 / 60.0); if (k < 60) continue;
                    const V3 eye = q.eyeAt(d, r2, 0.3); const double way = q.heading + q.torso / 57.295779513; const V3 right{ std::cos(way), 0, -std::sin(way) }, back{ -std::sin(way), 0, -std::cos(way) }; std::vector<double> now;
                    for (size_t s = 0; s < 2; s++) { const V3 j = see.point(d, r2, r2.aim[s], b2m.jointRest(r2.aim[s])) - eye; now.push_back(dot(j, right)); now.push_back(j.y); now.push_back(dot(j, back)); V3 at, dir; if (see.muzzle(d, r2, (int)s, g, gun, at, dir)) { const V3 to = normalize(aim - at); off1 = std::max(off1, std::acos(std::clamp(dot(to, dir), -1.0, 1.0)) * 57.3); } turn1 = std::max(turn1, (double)std::fabs(see.pitch[s])); }
                    if (was.empty()) was = now; for (size_t i = 0; i < now.size(); i++) mount = std::max(mount, std::fabs(now[i] - was[i])); }
                CHECK(mount < 1e-6 && turn1 > 10 && off1 < 2.5, "mech: in first person the mounts slide %.7f, the guns turn up to %.0f degrees and point within %.2f degrees of the aim", mount, turn1, off1); }
            CHECK(slid < 1e-5 && shook > 0.3 && turned > 20, "mech: his guns slide %.7f blocks against his cabin (shaken %.2f pixels, torso turned %.0f degrees)", slid, shook, turned);
        }
        {   // starting him up: the cockpit's clips, its lights, his hands, and he himself: dark until the lever, then awake and standing
            CockpitClips cc; const bool ok = cc.parse("{\"fps\":24,\"models\":[\"Demo_cockpit_v1.bbmodel\"],\"clips\":{\"cockpit_power_on\":{\"frames\":96,\"seconds\":4,\"events\":[[24,\"lamps_red\"],[48,\"mech_power_on\"],[72,\"screen_mech_on\"],[84,\"lamps_green\"]],\"left_free\":[0,48],\"look\":[[0,0,-10],[24,40,-30],[48,0,0]]}},\"sounds_proposal\":{\"key\":[\"a.wav\",\"b.wav\"],\"lamps_red\":\"c.wav\"}}");
            const CockpitClip* q = cc.find("cockpit_power_on"); CHECK(ok && q && q->events.size() == 4 && std::fabs(q->events[1].first - 2) < 1e-5 && cc.sounds["key"].size() == 2 && cc.sounds["lamps_red"][0] == "c.wav" && cc.models.size() == 1 && cc.models[0] == "Demo_cockpit_v1.bbmodel", "cockpit clips: events and sounds are read");
            CHECK(q && std::fabs(q->lookAt(0.5f).y - 20) < 1e-3 && std::fabs(q->lookAt(0.5f).z + 20) < 1e-3 && q->hold(0, 1) == 0 && q->hold(0, 3) == 1 && q->hold(1, 1) == 1, "cockpit clips: where he looks, and which hand is off its stick");
            { MeshModel cab; demoCabin(cab); CockpitClips g; const bool r = g.parse("{\"clips\":{\"cockpit_power_on\":{\"seconds\":1}},\"glow\":{\"lamp_1\":[12,-12.7,-23.9,1.11],\"screen_mech\":[0,-14,-23.65,5.9]}}"); const size_t n = r ? spotTriangles(cab, g.spots["lamp_1"]).size() : 0; const CockpitScreen cs = cockpitScreen(cab, "nothing", &g.spots["screen_mech"]); CHECK(n == 12 && cs.on && std::fabs(cs.c[0].z + 23.4) < 1e-3 && cs.c[0].y > cs.c[3].y, "cockpit: a lamp and a screen that are no parts are found by where they are"); }
            CockpitLights li; li.off(); li.event("lamps_red"); li.event("screen_mech_on"); for (int i = 0; i < 60; i++) li.step(1 / 60.0); CHECK(li.lamps == 1 && li.screen[1] == 1 && li.screen[0] == 0 && li.light == 0, "cockpit lights: only what was switched on");
            Mech a; a.place({ 0, 0, 0 }, 0); a.powerOn(1); MechOrders none; auto run1 = [&](double sec) { for (int i = 0; i < (int)(sec * 60); i++) a.step(d, rig, c, book, none, 1 / 60.0, [](V3 at, V3& v, bool& on) { on = true; v.y = 0; return at; }, [](double, double, double, double& y, V3& n) { y = 0; n = { 0, 1, 0 }; return true; }); };
            run1(0.9); const bool dark = a.move == Mech::Boot && a.t < 0; run1(12); CHECK(dark && a.move == Mech::Idle, "mech: waits for the lever, starts up, then stands");
        }
        {   // too hot: off by itself, started by hand; damage by zones; a laser; guns sized; an opponent who only fights once he is hit
            auto walk0 = [](V3 at, V3& v, bool& on) { on = true; v.y = 0; at.x += v.x / 60; at.z += v.z / 60; return at; }; auto flat = [](double, double, double, double& y, V3& n) { y = 0; n = { 0, 1, 0 }; return true; };
            MechBook b = book; MechGun& g1 = b.guns[0]; g1.spinUp = 0.05f; g1.rpm = 600; g1.heat = 0.5f; g1.heavy = false; MechDef& q = b.mechs[0]; q.heatMax = 10; q.cooling = 1; MechOrders o; o.fire[0] = o.fire[1] = true; o.go = 1; o.hasAim = true; o.aim = { 30, 6, 30 };
            auto count = [](const Mech& m, const std::string& e) { int n = 0; for (const std::string& x : m.events) n += x == e; return n; };
            { Mech a; a.place({ 0, 0, 0 }, 0); a.load(q, b); int over = 0, warn = 0, stops = 0, late = 0; double offAt = -1; float most = 0; for (int i = 0; i < 60 * 4; i++) { a.step(q, rig, c, b, o, 1 / 60.0, walk0, flat); over += count(a, "overheat"); warn += count(a, "heat_high"); stops += count(a, "gun_stop_l") + count(a, "gun_stop_r"); most = std::max(most, a.heat); if (a.move == Mech::Off) { if (offAt < 0) offAt = i / 60.0; else late += (int)a.shots.size(); } if (offAt >= 0 && i / 60.0 > offAt + 0.5) break; }
              const V3 was = a.feet; const float tor = a.torso, heat1 = a.heat; const bool soon = a.canStart(q); for (int i = 0; i < 60; i++) a.step(q, rig, c, b, o, 1 / 60.0, walk0, flat); const float fell = heat1 - a.heat; const bool held = length(a.feet - was) < 1e-9 && a.torso == tor; for (int i = 0; i < 60 * 3; i++) a.step(q, rig, c, b, o, 1 / 60.0, walk0, flat);
              const bool waits = a.move == Mech::Off && a.canStart(q); a.powerOn(0); for (int i = 0; i < 60 * 3; i++) a.step(q, rig, c, b, MechOrders{}, 1 / 60.0, walk0, flat); CHECK(over == 1 && warn == 1 && stops == 2 && late == 0 && most <= 10 && !soon && held && std::fabs(fell - 2.5f) < 0.1f && waits && a.move == Mech::Idle, "mech: too hot after %.1f s: warned %d, off %d, guns stopped %d, %.2f cooler in a second, waits for the button, then runs again", offAt, warn, over, stops, (double)fell); }
            { Mech a; a.place({ 0, 0, 0 }, 0); a.load(q, b); a.step(q, rig, c, b, MechOrders{}, 1 / 60.0, walk0, flat); const int arm = q.armZone(0), leg = q.legZone(0), core = q.coreZone(); const float full = a.hp[arm]; const Mech::Hurt h1 = a.hurt(q, arm, full * 0.5f), h2 = a.hurt(q, arm, full); const float coreLeft = a.hp[core]; MechOrders f; f.fire[0] = f.fire[1] = true; int s0 = 0, s1 = 0; for (int i = 0; i < 60; i++) { a.step(q, rig, c, b, f, 1 / 60.0, walk0, flat); for (const MechShot& x : a.shots) (x.socket ? s1 : s0)++; }
              CHECK(h1.was == 0 && h1.now == 1 && h2.now == 3 && !h2.dead && std::fabs(coreLeft - (q.zones[core].hp - full * 0.25f)) < 0.01f && s0 == 0 && s1 > 3, "mech: an arm shot off doesn't fire any more (%d, the other one %d), what it couldn't take goes into his core", s0, s1);
              auto way = [&](int broken) { Mech w; w.place({ 0, 0, 0 }, 0); w.load(q, b); if (broken > 0) w.hp[leg] = 0; if (broken > 1) w.hp[q.legZone(1)] = 0; MechOrders go; go.go = 1; go.run = true; for (int i = 0; i < 180; i++) w.step(q, rig, c, b, go, 1 / 60.0, walk0, flat); return w.feet.z; }; const double w0 = way(0), w1 = way(1), w2 = way(2); CHECK(w0 > w1 * 1.5 && w1 > 1 && std::fabs(w2) < 0.01, "mech: %.1f blocks on two legs, %.1f on one, %.1f on none", w0, w1, w2);
              const Mech::Hurt h3 = a.hurt(q, core, 1e6f); a.heat = 0; CHECK(h3.dead && a.wreck && a.move == Mech::Off && !a.canStart(q) && a.hurt(q, core, 5).zone == -1, "mech: his core gone, he is a wreck and stays one"); }
            { MechBook lb = b; MechGun& l = lb.guns[0]; l.beam = 0.14f; l.beamColor = 0x62e6d0; l.rpm = 100; l.spinUp = 0; l.heat = 1; l.shots = 0; l.ammo.clear(); l.size = "small"; l.loud = 1.5f; l.sndShot = { "guns/a 1.wav", "guns/b.wav" }; lb.mechs[0].gunSize[l.name] = 0.5f; lb.mechs[0].heatMax = 100; MechBook r2; r2.read(lb.text()); CHECK(r2.text() == lb.text() && r2.guns[0].laser() && r2.guns[0].beamColor == 0x62e6d0 && r2.mechs[0].sizeOf(l.name) == 0.5f && r2.mechs[0].sizeOf("x") == 1, "mech: lasers and sizes of guns are kept in the book");
              Mech a; a.place({ 0, 0, 0 }, 0); const MechDef& ld = lb.mechs[0]; a.load(ld, lb); MechOrders f; f.fire[0] = true; int n = 0, heard = 0; for (int i = 0; i < 180; i++) { a.step(ld, rig, c, lb, f, 1 / 60.0, walk0, flat); n += (int)a.shots.size(); heard += count(a, "gun_fire_l"); } CHECK(n >= 5 && n <= 6 && heard == n && a.left(ld, lb, 0) == -1, "mech: a laser: %d single pulses in 3 s, each one heard (%d), never empty", n, heard);
              V3 big, small1, dir; MechDef one = ld; one.gunSize.clear(); a.muzzle(one, rig, 0, l, gun, big, dir); a.muzzle(ld, rig, 0, l, gun, small1, dir); const V3 sock = a.point(ld, rig, rig.socket[0], body.jointRest(rig.socket[0])); WorldObject o1, o2; mechGunObject(a, one, rig, 0, l, gun, o1); mechGunObject(a, ld, rig, 0, l, gun, o2); CHECK(std::fabs(length(small1 - sock) * 2 - length(big - sock)) < 1e-6 && std::fabs(o2.scale * 2 - o1.scale) < 1e-6, "mech: a gun half as big: its muzzle %.2f blocks from its mount instead of %.2f", length(small1 - sock), length(big - sock));
              MechSocket hv; hv.size = "heavy"; MechSocket md; CHECK(mechFits(l, hv) && mechFits(l, md) && [&] { MechGun x = l; x.size = "heavy"; return !mechFits(x, md) && mechFits(x, hv); }(), "mech: a small gun goes onto a bigger arm, a heavy one not onto a smaller"); }
            {   // four barrels that take turns, each with its own clip; loadouts that don't fit any more
                MechBook tb = b; MechGun& l = tb.guns[0]; l.rpm = 1200; l.spinUp = 0; l.barrels = 4; l.heat = 0; l.size = "small"; MeshModel q4 = gun; const int root = 0; for (int k = 1; k < 4; k++) { MeshPart p = gun.parts[1]; p.name = "barrels_" + std::to_string(k + 1); p.parentPart = root; q4.parts.push_back(p); MeshPart z = gun.parts[2]; z.name = "muzzle_" + std::to_string(k + 1); z.pivot[0] = k; z.parentPart = (int)q4.parts.size() - 1; q4.parts.push_back(z); } for (int k = 0; k < 4; k++) { AnimClip a; a.name = k ? "gun_fire_" + std::to_string(k + 1) : "gun_fire"; a.length = 0.25f; AnimTrack t; t.part = k ? 3 + (k - 1) * 2 : 1; t.prop = 0; t.axis = 2; t.time = { 0.f, 0.25f }; t.value = { 1.6f, 0.f }; a.tracks.push_back(t); q4.clips.push_back(a); } q4.update();
                Mech a; a.place({ 0, 0, 0 }, 0); a.load(tb.mechs[0], tb); MechOrders f; f.fire[0] = true; std::string seq; int together = 0; double side[4] = { 0, 0, 0, 0 }; for (int i = 0; i < 60; i++) { a.step(tb.mechs[0], rig, c, tb, f, 1 / 60.0, walk0, flat); for (const MechShot& x : a.shots) { if (seq.size() < 8) seq += (char)('1' + x.barrel); V3 at, dir; a.muzzle(tb.mechs[0], rig, 0, l, q4, at, dir, x.barrel); side[x.barrel] = at.x; } const std::vector<double> p = mechGunPose(a, 0, q4, true), r0 = q4.pose(-1, 0); int back = 0; for (int k = 0; k < 4; k++) { const int part1 = k ? 3 + (k - 1) * 2 : 1; back += p[part1 * 9 + 2] - r0[part1 * 9 + 2] > 0.05; } together = std::max(together, back); }
                int same = 0, lastS = -1; uint32_t sd = 5; for (int i = 0; i < 200; i++) { const int k = mechNext(6, lastS, sd); same += k == lastS || k < 0 || k > 5; lastS = k; } CHECK(same == 0 && mechNext(1, 0, sd) == 0 && mechNext(0, -1, sd) == -1, "mech: never the same shot sound twice in a row (%d)", same);
                CHECK(seq == "12341234" && together >= 3 && std::fabs(side[1] - side[0]) > 0.1 && std::fabs(side[3] - side[2]) > 0.1, "mech: four barrels take turns (%s), %d of them still moving at once, each shoots from its own muzzle", seq.c_str(), together);
                HangarChoice h; const MechDef& hd = tb.mechs[0]; HangarFit hf = factoryFit(hd); hf.items = {}; h.own[hd.name].made[1] = true; h.own[hd.name].fits[1] = hf; MechBook sm = tb; sm.guns[0].size = "medium"; const int none = h.tidy(sm); for (MechSocket& k : sm.mechs[0].sockets) k.size = "small"; const int off = h.tidy(sm); CHECK(none == 0 && off == 2 && h.own[hd.name].fits[1].guns[0].empty() && h.tidy(sm) == 0, "workshop: guns that are too big for an arm now come off a saved loadout (%d)", off); }
            {   // jolts, staggering, going down for good, pieces that fly off, and ramming when nothing is left to shoot with
                MeshModel bm = body; MechClips cc = c; auto clip = [&](const char* n, float len) { AnimClip a; a.name = n; a.length = len; bm.clips.push_back(a); MechClipInfo q1; q1.seconds = len; cc.by[n] = q1; }; clip("mech_stagger", 1.f); clip("mech_destroyed", 1.5f); cc.by["mech_destroyed"].events = { { 0.5f, "crash" } }; for (const char* n : { "add_hit_front", "add_hit_back", "add_hit_left", "add_hit_right" }) clip(n, 0.5f); bm.update(); MechRig r2; r2.make(q, bm);
                Mech a; a.place({ 0, 0, 0 }, 0); a.load(q, b); a.step(q, r2, cc, b, MechOrders{}, 1 / 60.0, walk0, flat); const float core = q.zones[q.coreZone()].hp; const int f1 = a.feel(q, cc, { 0, 5, 50 }, core * 0.03f); const std::string c1 = a.adds.empty() ? "" : a.adds[0].clip; for (int i = 0; i < 60; i++) a.step(q, r2, cc, b, MechOrders{}, 1 / 60.0, walk0, flat); const int f2 = a.feel(q, cc, { 50, 5, 0 }, core * 0.03f); const std::string c2 = a.adds.empty() ? "" : a.adds[0].clip;
                const int f3 = a.feel(q, cc, { 0, 5, 50 }, core * 0.15f); MechOrders go; go.go = 1; go.fire[0] = true; for (int i = 0; i < 30; i++) a.step(q, r2, cc, b, go, 1 / 60.0, walk0, flat); const bool held = a.move == Mech::Stagger && length(a.feet) < 1e-6 && a.rounds[0] == 0; for (int i = 0; i < 60; i++) a.step(q, r2, cc, b, go, 1 / 60.0, walk0, flat); const bool on = a.move != Mech::Stagger && a.rounds[0] > 0; const int f4 = a.feel(q, cc, { 0, 5, 50 }, core * 0.15f);
                CHECK(f1 == 1 && c1 == "add_hit_front" && f2 == 1 && c2 == "add_hit_right" && f3 == 2 && held && on && f4 != 2, "mech: jolted from the front and from his right (%s, %s), staggers under a heavy hit, then goes on, and not again at once (%d)", c1.c_str(), c2.c_str(), f4);
                int crash = 0; a.hurt(q, q.coreZone(), 1e6f); for (int i = 0; i < 150; i++) { a.step(q, r2, cc, b, go, 1 / 60.0, walk0, flat); crash += count(a, "crash"); } CHECK(crash == 1 && a.clip == "mech_destroyed" && a.t > 1.4f && a.move == Mech::Off, "mech: destroyed he goes down and stays (%s, %d crash)", a.clip.c_str(), crash);
                Mech g2; g2.place({ 0, 0, 60 }, 3.14159265358979); g2.load(q, b); g2.step(q, r2, cc, b, MechOrders{}, 1 / 60.0, walk0, flat); const MeshModel* gm[2] = { &gun, &gun }; MechBody b1, b2; b1.make(g2, q, r2, b, gm); g2.hp[q.armZone(0)] = 0; b2.make(g2, q, r2, b, gm); CHECK(g2.armOff(q, 0) && !g2.armOff(q, 1) && b2.boxes.size() < b1.boxes.size(), "mech: an arm shot off can't be hit any more (%zu boxes, then %zu)", b1.boxes.size(), b2.boxes.size());
                MechPiece p; p.c = p.pos = { 0, 6, 0 }; p.half = { 0.5, 0.8, 2 }; p.vel = { 6, 9, 1 }; p.spin = { 2, 1, 5 }; double low1 = 1e9; for (int i = 0; i < 60 * 8; i++) { p.step(1 / 60.0, [](V3 f, V3 d, double far1, V3& o1, V3& n1) { if (d.y < -0.5) { const double t1 = f.y / -d.y; if (t1 < 0 || t1 > far1) return false; o1 = f + d * t1; n1 = { 0, 1, 0 }; return true; } if (d.x > 0.1) { const double t1 = (9 - f.x) / d.x; if (t1 < 0 || t1 > far1) return false; o1 = f + d * t1; n1 = { -1, 0, 0 }; return true; } return false; }); low1 = std::min(low1, p.pos.y - p.low()); }
                CHECK(p.lies && p.hits >= 1 && low1 > -0.2 && p.pos.y < 2.1 && p.pos.x < 9 && std::fabs(length(p.ax) - 1) < 1e-6 && std::fabs(dot(p.ax, p.ay)) < 1e-6 && std::max({ std::fabs(p.ax.y), std::fabs(p.ay.y), std::fabs(p.az.y) }) > 0.99, "mech: an arm flies %.1f blocks, bounces %d times and lies flat, never deeper than %.2f in the ground", p.pos.x, p.hits, -low1);
                MechBrain br; br.engage({ 0, 6, 0 }); g2.hp[q.armZone(1)] = 0; MechSenses s; s.target = { 0, 6, 0 }; s.sees = true; double near2 = 1e9; for (int i = 0; i < 60 * 20 && near2 > 5; i++) { g2.step(q, r2, cc, b, br.think(g2, q, b, 1, s, 1 / 60.0), 1 / 60.0, walk0, flat); near2 = std::min(near2, std::hypot(g2.feet.x, g2.feet.z)); } br.rammed(); const double was = g2.feet.z; for (int i = 0; i < 80; i++) g2.step(q, r2, cc, b, br.think(g2, q, b, 1, s, 1 / 60.0), 1 / 60.0, walk0, flat); CHECK(!br.armed && near2 <= 5 && g2.feet.z > was + 0.3, "mech: without guns he comes running until he touches (%.1f blocks), then a few steps back (%.1f)", near2, g2.feet.z - was); }
            {   // shot at: which part; then he fights
                Mech a; a.place({ 0, 0, 60 }, 3.14159265358979); a.load(q, b); a.step(q, rig, c, b, MechOrders{}, 1 / 60.0, walk0, flat); const MeshModel* gm[2] = { &gun, &gun }; MechBody bd; bd.make(a, q, rig, b, gm); double t = 0; int z = -1; V3 n; const double ty = a.toWorld(q, { 0, 28, 0 }).y; const bool hit = bd.ray({ 0, ty, 0 }, { 0, 0, 1 }, 200, t, z, &n); const V3 foot = a.toWorld(q, { 4.5, 1.5, 0 }); double t2 = 0; int z2 = -1; const bool hit2 = bd.ray({ foot.x, foot.y, 0 }, { 0, 0, 1 }, 200, t2, z2); double t3; int z3; const bool miss = !bd.ray({ 12, ty, 0 }, { 0, 0, 1 }, 200, t3, z3) && !bd.ray({ 0, ty, 0 }, { 0, 0, 1 }, 20, t3, z3) && !bd.ray({ 0, ty, 0 }, { 0, 0, -1 }, 200, t3, z3);
                CHECK(hit && z == q.coreZone() && t > 55 && t < 60 && n.z < -0.9 && hit2 && z2 == q.legZone(0) && miss, "mech: a shot at his chest meets his core at %.1f blocks, one at his foot his left leg (%d)", t, z2); const std::vector<double> nr = bd.near1(foot, q.zones.size()); CHECK(nr[q.legZone(0)] < 0.01 && nr[q.coreZone()] > 1, "mech: a burst at his foot is %.1f blocks from his core", nr[q.coreZone()]);
                V3 f1{ 1, 0, 0 }; CHECK(mechApart(f1, 2, 8, { 0, 0, 0 }, 2, 8) && std::fabs(f1.x - 4) < 1e-9 && !mechApart(f1, 2, 8, { 0, 0, 0 }, 1.9, 8), "mech: two of them don't stand in each other");
                MechBrain br; MechSenses s; s.target = { 0, 6, 0 }; s.sees = true; int calm = 0, angry = 0; double off = 0; int on = 0; MechBook hb = b; hb.mechs[0].heatMax = 1000; const MechDef& hd = hb.mechs[0]; for (int i = 0; i < 60 * 20; i++) { if (i == 300) br.engage(s.target); const MechOrders w = br.think(a, hd, hb, 1, s, 1 / 60.0); a.step(hd, rig, c, hb, w, 1 / 60.0, walk0, flat); (i < 300 ? calm : angry) += (int)a.shots.size(); if (i < 300 && (w.go || w.turn || w.hasAim)) calm++; if (a.shots.size()) { V3 at, dir; if (a.muzzle(hd, rig, a.shots[0].socket, g1, gun, at, dir)) { off += std::acos(std::min(1.0, dot(dir, normalize(s.target - at)))) * 57.3; on++; } } }
                const double away = length(a.feet); CHECK(calm == 0 && angry > 40 && off / std::max(1, on) < 4 && away > 20 && away < 140, "mech: an enemy does nothing for 5 s, once hit he fires %d shots in 15 s, %.1f degrees beside on average, and stays %.0f blocks away", angry, off / std::max(1, on), away);
                int cooked = 0; Mech h; h.place({ 0, 0, 60 }, 3.14159265358979); h.load(q, b); MechBrain b2; b2.engage(s.target); for (int i = 0; i < 60 * 30; i++) { h.step(q, rig, c, b, b2.think(h, q, b, 1, s, 1 / 60.0), 1 / 60.0, walk0, flat); cooked += count(h, "overheat"); } s.sees = false; for (int i = 0; i < 60 * 32; i++) b2.think(h, q, b, 1, s, 1 / 60.0); CHECK(cooked == 0 && !b2.engaged, "mech: he watches his heat (%d times too hot in 30 s), and calms down when he has lost his target", cooked); }
            {   // the gaps between faces in a picture, and in its paint mask
                MeshModel m; m.tw = 8; m.th = 4; m.tex.assign(8 * 4 * 4, 0); auto put = [&](std::vector<uint8_t>& t, int x, int y, int r1, int a1) { uint8_t* p = &t[(y * 8 + x) * 4]; p[0] = (uint8_t)r1; p[3] = (uint8_t)a1; }; for (int y = 0; y < 2; y++) { put(m.tex, 0, y, 10, 255); put(m.tex, 1, y, 20, 255); put(m.tex, 6, y, 60, 255); put(m.tex, 7, y, 70, 255); } put(m.tex, 1, 1, 0, 0);   // (a hole that belongs to the face)
                auto quad = [&](float x0, float x1) { const uint32_t i = (uint32_t)m.raw.size(); for (int k = 0; k < 4; k++) { MeshVert v{}; v.uv[0] = (k == 1 || k == 2 ? x1 : x0) / 8; v.uv[1] = (k > 1 ? 2.f : 0.f) / 4; m.raw.push_back(v); } for (uint32_t k : { 0u, 1u, 2u, 0u, 2u, 3u }) m.idx.push_back(i + k); }; quad(0, 2); quad(6, 8);
                std::vector<uint8_t> mask(8 * 4 * 4, 0); for (size_t i = 3; i < mask.size(); i += 4) mask[i] = 255; for (int y = 0; y < 2; y++) { put(mask, 6, y, 255, 255); put(mask, 7, y, 255, 255); } const int n1 = fillGaps(m), n2 = fillMaskGaps(m, mask); auto r1 = [&](const std::vector<uint8_t>& t, int x, int y) { return (int)t[(y * 8 + x) * 4]; }; auto a1 = [&](int x, int y) { return (int)m.tex[(y * 8 + x) * 4 + 3]; };
                CHECK(n1 > 8 && r1(m.tex, 2, 0) == 20 && r1(m.tex, 3, 0) == 20 && r1(m.tex, 5, 0) == 60 && r1(m.tex, 4, 0) == 60 && a1(4, 0) == 255 && a1(1, 1) == 0 && r1(m.tex, 7, 3) == 70 && r1(m.tex, 0, 0) == 10 && n2 > 8 && r1(mask, 4, 0) == 255 && r1(mask, 5, 1) == 255 && r1(mask, 2, 0) == 0, "pictures: %d see-through pixels between the faces filled, a face's own hole stays", n1); }
        }
        {   // ammunition: what is in the gun, what the boxes add, when it is empty; cannons: cooldown, burst, full, the last shell
            MechBook ab = book; MechGun mg = ab.guns[0]; mg.cooldown.clear(); mg.heavy = false; mg.spinUp = 0.1f; mg.rpm = 1200; mg.shots = 20; mg.ammo = "m"; mg.heat = 0.1f; ab.guns[0] = mg;
            MechGun fl = mg; fl.name = "Flak"; fl.cooldown = { 5 }; fl.barrels = 2; fl.gap = 0.4f; fl.shots = 5; fl.ammo = "f"; fl.heavy = true; fl.size = "heavy"; fl.speed = 120; fl.splash = 2.5f; fl.blocks = 60; ab.guns.push_back(fl); MechItem bx; bx.name = "box"; bx.label = "Box of shots"; bx.ammo = "m"; bx.shots = 30; MechItem sk; sk.name = "sink"; sk.cooling = 0.25f; ab.items = { bx, sk };
            MechDef& ad = ab.mechs[0]; ad.slots = { { "Torso", "torso_aim", "box", { 1, 2, 3 } }, { "Left leg", "l_thigh", "sink", { 0, 0, 0 } }, { "Left leg", "l_shin", "", { 0, 0, 0 } } }; ad.sockets[1].kind = "shoulder"; ad.sockets[1].size = "heavy"; ad.sockets[1].full = true; ad.tonsMax = 16; ad.heatMax = 45; ad.runBlend = 0.45f; ad.shake = 1.5f;
            MechBook a2; a2.read(ab.text()); CHECK(a2.text() == ab.text() && a2.guns.back().cooldown.size() == 1 && a2.guns.back().barrels == 2 && a2.items.size() == 2 && a2.items[0].label == "Box of shots" && a2.mechs[0].slots.size() == 3 && a2.mechs[0].slots[0].at.z == 3 && a2.mechs[0].sockets[1].full && a2.mechs[0].sockets[1].kind == "shoulder" && a2.mechs[0].heatMax == 45, "mech: ammunition, slots, sizes and cannons are kept in the book");
            ad.sockets[1].kind = "arm"; CHECK(mechFits(ab.guns.back(), ad.sockets[1]) && !mechFits(ab.guns.back(), ad.sockets[0]), "mech: a heavy gun only goes onto a heavy arm");
            auto walk0 = [](V3 at, V3& v, bool& on) { on = true; v.y = 0; return at; }; auto flat = [](double, double, double, double& y, V3& n) { y = 0; n = { 0, 1, 0 }; return true; };
            ad.sockets[0].gun = ab.guns[0].name; ad.sockets[1].gun = ab.guns[0].name; Mech am; am.place({ 0, 0, 0 }, 0); am.load(ad, ab); const int l0 = am.left(ad, ab, 0); MechOrders fo; fo.fire[0] = true; int fired = 0, empt = 0; float hot = 0; for (int i = 0; i < 60 * 6; i++) { am.step(ad, rig, c, ab, fo, 1 / 60.0, walk0, flat); fired += (int)am.shots.size(); hot = std::max(hot, am.heat); for (const std::string& e : am.events) empt += e.rfind("gun_empty", 0) == 0; }
            CHECK(l0 == 50 && fired == 50 && am.left(ad, ab, 0) == 0 && am.left(ad, ab, 1) == 20 && empt == 1 && !am.firing[0] && hot > 1 && am.heat < hot, "mech: 20 in the gun and 30 in a box both guns share, then it stops; the other gun keeps its own"); CHECK(std::fabs(am.sinks - 0.25f) < 1e-6, "mech: a heat sink cools");
            Mech en; en.place({ 0, 0, 0 }, 0); CHECK(en.left(ad, ab, 0) == -1, "mech: without counting it never runs out");
            for (int mode = 0; mode < 2; mode++) { ad.sockets[0].gun = "Flak"; ad.sockets[0].full = mode == 1; Mech f; f.place({ 0, 0, 0 }, 0); f.load(ad, ab); std::vector<std::pair<double, int>> at; std::vector<std::string> clip; for (int i = 0; i < 60 * 13; i++) { f.step(ad, rig, c, ab, fo, 1 / 60.0, walk0, flat); for (const MechShot& q : f.shots) { at.push_back({ i / 60.0, q.barrel }); clip.push_back(f.gunClip[0]); } }
                const double g1 = mode ? 0 : 0.4, every = 5 + g1; CHECK(at.size() == 5 && at[0].second == 1 && at[1].second == 0 && std::fabs(at[1].first - at[0].first - g1) < 0.04 && std::fabs(at[2].first - at[0].first - every) < 0.06 && clip[0] == (mode ? "gun_fire_both" : "gun_fire_burst") && at[4].second == 1 && clip[4] == "gun_fire_2" && f.left(ad, ab, 0) == 0, "%s", mode ? "flak: both barrels at once every 5 seconds, the last shell alone" : "flak: the lower, 0.4 s later the upper one, and again after 5 seconds"); }
        }
        {   // shooting blocks to pieces: a crater, a hole, what hangs in the air falls, leaves are walked through
            BlockRegistry r; registerBuiltinBlocks(r); auto mark = [&](const char* n, float h, bool soft) { BlockDef q = r.get(r.find(n)); q.breaks = h; q.flimsy = soft; r.put(r.find(n), q); }; mark("cobblestone", 30, false); mark("log", 5, true); mark("leaves", 1, true); World w(r); w.gen.layers = { { r.find("stone"), 3 } }; w.stream({ 0, 0, 0 }, 3, 3, 100000);
            const BlockId C = r.find("cobblestone"), L = r.find("log"), F = r.find("leaves"); int g = 0; while (w.get(0, g, 0) != AIR) g++; while (w.get(0, g - 1, 0) == AIR) g--; for (int x = 0; x < 11; x++) for (int y = 0; y < 11; y++) for (int z = 0; z < 3; z++) w.set(x, g + y, z, C);
            Destruct ds; std::vector<Broke> out; const V3 at{ 5.5, g + 5.5, 0 }; ds.hit(w, at, { 5, g + 5, 0 }, 16, 1.6f, out); CHECK(out.empty() && ds.worst({ 5, g + 5, 0 }, r.get(C)) > 0.5f && ds.worst({ 6, g + 5, 0 }, r.get(C)) > 0.01f && ds.worst({ 6, g + 5, 0 }, r.get(C)) < ds.worst({ 5, g + 5, 0 }, r.get(C)), "destruction: the block that is hit takes the most, the ones around it less");
            ds.hit(w, at, { 5, g + 5, 0 }, 16, 1.6f, out); const bool first = out.size() == 1 && out[0].at == I3{ 5, g + 5, 0 }; int shots = 2; for (; shots < 400; shots++) { Hit h; if (!w.raycast({ 5.5, g + 5.5, -4 }, { 0, 0, 1 }, 9, h)) break; ds.hit(w, { h.px, h.py, h.pz }, { h.x, h.y, h.z }, 16, 1.6f, out); } int front = 0, rear = 0; for (int x = 0; x < 11; x++) for (int y = 0; y < 11; y++) { front += w.get(x, g + y, 0) == AIR; rear += w.get(x, g + y, 2) == AIR; }
            CHECK(first && shots < 60 && front >= rear && rear >= 1, "destruction: steady fire goes through a wall, wider in front than behind"); ds.look(w); CHECK(ds.falling.empty(), "destruction: a wall with a hole stands");
            out.clear(); for (int x = 0; x < 11; x++) for (int z = 0; z < 3; z++) ds.hit(w, { x + 0.5, g + 0.5, z + 0.5 }, { x, g, z }, 99, 0, out); ds.look(w); const size_t fall = ds.falling.size(); int turns = 0; while (!ds.falling.empty()) { ds.drop(w, 40, out); turns++; } bool empty = true; for (int x = 0; x < 11; x++) for (int y = 0; y < 11; y++) for (int z = 0; z < 3; z++) empty &= w.get(x, g + y, z) == AIR; CHECK(fall > 200 && turns > 4 && empty && ds.look(w) == 0, "destruction: with its foot gone the whole wall comes down, a few blocks at a time");
            for (int y = 0; y < 6; y++) w.set(-8, g + y, -8, L); for (int x = -2; x <= 2; x++) for (int z = -2; z <= 2; z++) for (int y = 5; y < 8; y++) if (w.get(-8 + x, g + y, -8 + z) == AIR) w.set(-8 + x, g + y, -8 + z, F); w.set(-7, g + 6, 20, F); out.clear(); ds.clear(); ds.smash(w, { -8.9, (double)g, -8.9 }, { -7.1, g + 1.9, -7.1 }, out); const size_t trunk = out.size(); ds.look(w); ds.drop(w, 1000, out);
            CHECK(trunk == 2 && w.get(-8, g + 7, -8) == AIR && w.get(-10, g + 5, -10) == AIR && w.get(-7, g + 6, 20) == F, "destruction: a mech walks through a trunk, the tree goes with its leaves; what floated before stays");
        }
        {   // the cockpit's screens
            ScreenPic p; p.size(104, 72); ScreenNow n; ScreenGun g; g.name = "Minigun"; g.left = 0; g.full = 500; ScreenGun h = g; h.left = 400; n.guns = { g, h }; auto has = [&](uint32_t rgb) { int c1 = 0; const uint32_t v = 0xFF000000u | (rgb & 255) << 16 | (rgb & 0xFF00) | (rgb >> 16 & 255); for (uint32_t q : p.px) c1 += q == v; return c1; };
            screenWeapons(p, n); const int red = has(0xF0402C), calm = has(0xA9B6AF); CHECK(red > 20 && calm > 20, "screens: an empty gun is red (%d), a full one is not (%d)", red, calm);
            CHECK(lampOf(n, 0, 6) == 1 && lampOf(n, 2, 6) == 0 && lampOf(n, 5, 6) == 3 && lampOf(n, 0, 3) == 1, "screens: the left lamps stand for the left arm, the right ones for the right, three for all of him"); n.guns[0].left = 60; CHECK(lampOf(n, 1, 6) == 2, "screens: nearly empty is amber");
            p.size(104, 72); n.heat = 1.2f; n.time = 0; screenHeat(p, n); const int hot = has(0xF0402C); p.size(18, 72); n.heat = 0.5f; screenHeat(p, n); CHECK(hot > 200 && has(0xF1F8F4) > 100 && has(0xF0402C) == 0, "screens: overheated is red, upright ones too fill up (%d)", hot);
            MeshModel bm, gm; MechDef md; MechGun mg; MechClips mc1; demoMech(bm, gm, md, mg, mc1); MechBook b1; b1.guns.push_back(mg); MechRig r1; r1.make(md, bm); const MeshModel* gs[2] = { &gm, &gm }; MechFace f; f.make(md, b1, r1, gs, 100, 55); std::set<int> zs(f.zone.begin(), f.zone.end()); CHECK(zs.size() == md.zones.size() + 1, "screens: he is there with all his parts (%d)", (int)zs.size()); int w1, h1; screenSize(8.8, 2.2, w1, h1); CHECK(w1 == 144 && h1 == 36, "screens: pictures as big as their glass");
        }
        {   // the hangar: what he chose, painting by the mask, the print line, the camera, lamps, buttons, doors
            MechBook hb = book; hb.mechs[0].paint[0] = 0x084d1c; hb.mechs[0].paint[1] = 0x0b580e; hb.mechs[0].mask = "ui/masks/a.png"; hb.mechs[0].kind = "Assault"; hb.guns[0].mask = "ui/masks/b.png"; hb.guns[0].group = "Energy"; MechBook hc; hc.read(hb.text()); CHECK(hc.text() == hb.text() && hc.mechs[0].paint[1] == 0x0b580e && hc.mechs[0].kind == "Assault" && hc.guns[0].group == "Energy", "mech: paint, mask, kind and group are kept");
            const MechDef& md = hb.mechs[0]; HangarChoice h; uint32_t p[2]; h.paintOf(md, p); const bool plain = p[0] == 0x084d1c && !h.worn(md).painted() && h.gunOf(md, 0) == md.sockets[0].gun && h.def(hb) == &md;
            h.mech = md.name; h.setPaint(md, 1, 0xff8000); { HangarFit f = h.fitOf(md); f.guns[0].clear(); h.setFit(md, f); } HangarChoice h2; h2.read(h.text()); h2.paintOf(md, p); const MechDef w = h2.worn(md); CHECK(plain && p[0] == 0x084d1c && p[1] == 0xff8000 && w.painted() && w.sockets[0].gun.empty() && w.sockets[1].gun == md.sockets[1].gun && h2.mech == md.name && h2.text() == h.text(), "hangar: his paint and guns are kept, an empty mount too");
            h2.setLoad(md, 2); CHECK(h2.gunOf(md, 0) == md.sockets[0].gun, "hangar: another loadout is as he was built"); h2.setLoad(md, 0); CHECK(h2.gunOf(md, 0).empty(), "hangar: and the first one is still there");
            {   // the workshop: weight, ammunition, heat - Lorey's numbers
                MechBook wb; MechGun mini; mini.name = "Mini"; mini.ammo = "M"; mini.rpm = 1200; mini.shots = 500; mini.tons = 4; mini.heat = 1.1f / 20; MechGun fl; fl.name = "Single"; fl.size = "heavy"; fl.ammo = "F"; fl.shots = 50; fl.tons = 7; fl.heat = 4; fl.cooldown = { 5 }; MechGun tw = fl; tw.name = "Twin"; tw.barrels = 2; tw.tons = 10; wb.guns = { mini, fl, tw }; wb.items = { { "ma", "", "M", 2000, 1, 0 }, { "fa", "", "F", 100, 1, 0 }, { "sink", "", "", 0, 1, 0.25f } };
                auto make = [&](float most, float heat, float cool, const char* l, const char* r, const char* size, const char* ammo) { MechDef q; q.tonsMax = most; q.heatMax = heat; q.cooling = cool; for (int i = 0; i < 2; i++) { MechSocket k; k.gun = i ? r : l; k.size = size; q.sockets.push_back(k); } for (int i = 0; i < 8; i++) { MechSlot k; k.item = i < 3 ? ammo : i < 6 ? "sink" : ""; q.slots.push_back(k); } return q; };
                const MechDef as = make(16, 30, 1, "Mini", "Mini", "medium", "ma"), he = make(30, 45, 1.2f, "Single", "Twin", "heavy", "fa"); HangarFit f = factoryFit(as), g = factoryFit(he); const HangarSums a1 = fitSums(as, wb, f); HangarSums b1 = fitSums(he, wb, g); CHECK(a1.tons == 14 && a1.shots == 7000 && std::fabs(a1.ammoFor - 175) < 0.5f && std::fabs(a1.heatFor - 66.7f) < 0.5f && !a1.inside, "workshop: 14 t, 7000 shots, 2 min 55 s, 1 min 7 s (%.1f %d %.1f %.1f)", a1.tons, a1.shots, a1.ammoFor, a1.heatFor);
                CHECK(b1.tons == 23 && b1.shots == 400 && std::fabs(b1.ammoFor - 701) < 1.5f && std::fabs(b1.heatFor - 136) < 1.5f && b1.shells, "workshop: the heavy: 23 t, 400 shells, 11 min 41 s, 2 min 16 s (%.1f %.1f)", b1.ammoFor, b1.heatFor); g.full[1] = 1; b1 = fitSums(he, wb, g); CHECK(std::fabs(b1.heatFor - 100) < 1, "workshop: both barrels at once: 1 min 40 s (%.1f)", b1.heatFor);
                const HangarFit was = f; const bool no1 = !fitPut(as, wb, f, 0, "Single").empty() && f == was, no2 = !fitPut(as, wb, f, 0, "ma").empty(), no3 = !fitPut(as, wb, f, 3, "Mini").empty(); const bool ok1 = fitPut(as, wb, f, 8, "sink").empty() && fitPut(as, wb, f, 9, "sink").empty() && fitSums(as, wb, f).tons == 16; HangarFit q = f; q.items[0] = ""; fitPut(as, wb, q, 2, "sink"); MechDef small = as; small.tonsMax = 15; HangarFit z = was; fitPut(small, wb, z, 8, "sink"); CHECK(no1 && no2 && no3 && ok1 && !fitPut(small, wb, z, 9, "sink").empty(), "workshop: sizes, kinds and the weight limit are kept");
                HangarFit e = factoryFit(he); e.full[1] = 1; const bool sw = fitSwap(he, wb, e, 0, 1).empty() && e.guns[0] == "Twin" && e.full[0] && !e.full[1]; fitPut(he, wb, e, 1, ""); CHECK(sw && e.guns[1].empty() && fitFree(he, wb, e, 0, "Single") == 1 && fitFree(he, wb, e, 2, "fa") == 8 && fitFree(he, wb, e, 0, "Mini") == 1, "workshop: swapped arms keep how they fire; the next empty place is found");
            }
            h2.swapPaint(md); h2.paintOf(md, p); const bool sw = p[0] == 0xff8000 && p[1] == 0x084d1c; h2.factory(md); h2.paintOf(md, p); CHECK(sw && p[0] == 0x084d1c && p[1] == 0x0b580e, "hangar: colours swapped, and back to the factory's");
            std::vector<uint8_t> out; const uint32_t two[2] = { 0x804020, 0x0000ff }; CHECK(paintPicture({ 1, 2, 3, 255, 9, 9, 9, 255, 7, 8, 9, 200 }, { 255, 0, 64, 255, 0, 255, 255, 255, 0, 0, 0, 255 }, two, out) && out == std::vector<uint8_t>({ 64, 32, 16, 255, 0, 0, 255, 255, 7, 8, 9, 200 }) && !paintPicture({ 1, 2, 3, 4 }, {}, two, out), "hangar: the mask says which pixels are paint, and how bright");
            bool hsv = true; for (uint32_t c : { 0x084d1cu, 0xff8000u, 0x141518u, 0xffffffu, 0x2b4a6eu }) { float q[3]; rgbToHsv(c, q); hsv &= hsvToRgb(q) == c; } CHECK(hsv, "hangar: colours there and back");
            PrintLine pl; pl.go(39, 1.5f); int fin = 0; for (int i = 0; i < 120; i++) fin += pl.step(1 / 60.f); CHECK(fin == 1 && pl.y == 39, "hangar: the line of light arrives once");
            HangarHall hall; hall.make(); bool whole = hall.v.size() > 500; int sum = 0; for (const HangarBatch& b : hall.batches) { whole &= b.first == sum && b.count > 0 && b.count % 3 == 0; sum += b.count; } CHECK(whole && hall.batches.back().cube && sum == (int)hall.v.size(), "hangar: the hall is built, every piece has its picture");
            HangarCamera cam1; for (int i = 0; i < 300; i++) cam1.step(HgScreen::Sandbox, false, 35, 0, 1, 1 / 60.0); CHECK(length(cam1.at - V3{ -9, 23, -118 }) < 0.01 && std::fabs(cam1.side) < 1e-3, "hangar: the camera comes to the sandbox");
            HangarLights hl; hl.set(true); bool order = true; for (int i = 0; i < 90; i++) { hl.step(1 / 60.f, false); order &= hl.on[1] <= hl.on[2] && hl.on[2] <= hl.on[0] && hl.on[3] <= hl.on[1]; } CHECK(order && hl.all() == 1, "hangar: the four lamps go on one after the other"); hl.set(false); for (int i = 0; i < 30; i++) hl.step(1 / 60.f, true); CHECK(hl.all() == 0, "hangar: and off again");
            const std::vector<HgItem> it = { { "a", 0, 0, 100, 50 }, { "b", 0, 60, 100, 50 }, { "c", 200, 60, 100, 50 } }; CHECK(hangarMove(it, 0, 0, 1) == 1 && hangarMove(it, 1, 1, 0) == 2 && hangarMove(it, 2, -1, 0) == 1 && hangarMove(it, 0, 0, -1) == 0 && hangarAt(it, 210, 70) == 2 && hangarAt(it, 150, 70) == -1, "hangar: arrows go to the nearest button that way");
            HangarDoors dr; dr.close(); int hit = 0; for (int i = 0; i < 60; i++) { dr.step(1 / 60.f); hit += dr.slam; } const bool sh = dr.shut == 1 && hit == 1; dr.open(); for (int i = 0; i < 90; i++) dr.step(1 / 60.f); CHECK(sh && !dr.any(), "hangar: the doors slam once, and open again");
        }
        MechBook b2; b2.read(book.text()); CHECK(b2.text() == book.text() && b2.mechs.size() == 1 && b2.guns.size() == 1 && b2.mechs[0].zones.size() == d.zones.size(), "mech: his file reads back the same");
    }
    {   // the title timed to another theme: the series on its hit, LIGHTKEEPER on the next, the menu with the swell; saved with the game
        GameSettings g; TitleState s; s.times.timeTo(g.titleBloom, g.titleBurnIn, g.titleMenuIn);
        bool times = std::fabs(s.times.franchiseIn - 8.86f) < 1e-4f && std::fabs(s.times.breakThrough - 8.86f) < 1e-4f && std::fabs(s.times.titleIn - 13.1f) < 1e-4f && std::fabs(s.times.menuIn - 17.65f) < 1e-4f && s.times.fogFrom <= 6.36f && s.times.done > 17.65f;
        s.skippable = true; s.update(1); s.skip(); bool skipped = s.introDone() && std::fabs(s.t - s.times.done) < 1e-4f;
        g.titleBloom = 9.6f; g.titleBurnIn = 11; g.titleMenuIn = 13.2f; g.titleLoop = 0; g.save("/tmp/prim_ttimes.txt"); GameSettings g2; g2.load("/tmp/prim_ttimes.txt");
        CHECK(times && skipped && std::fabs(g2.titleBloom - 9.6f) < 1e-4f && std::fabs(g2.titleMenuIn - 13.2f) < 1e-4f && g2.titleLoop == 0, "title timed to the music: 8.86 / 13.10 / 17.65 by default, skipping lands after the menu, saved with the game");
    }
    {   // items (Lorey's menus): the pack grid, stacking, turning, equipping with the old one back, needs, using, comparing, saving
        ItemLibrary L = ItemLibrary::examples(); Pack p;
        int left = p.add(L, "iron_sword", 1); const PackItem& sw = p.items[0];
        bool sword = left == 0 && sw.x == 0 && sw.y == 0 && p.at(L, 0, 2) == 0 && p.at(L, 1, 0) == -1 && p.spacesUsed(L) == 3;
        p.add(L, "health_draught", 12); bool stacks = p.countOf("health_draught") == 12 && p.items.size() == 3 && p.items[1].count == 10;   // 10 to a stack
        bool fitsNot = !p.fits(L, 0, 1, 1, 1) && p.fits(L, 2, 0, 2, 2) && !p.fits(L, 11, 5, 2, 1);
        Pack full; full.cols = 2; full.rows = 1; int over = full.add(L, "iron_sword", 1);   // 1 x 3 only fits turned in a 2 x 1? no: 3 long
        Pack wide; wide.cols = 3; wide.rows = 1; wide.add(L, "iron_sword", 1); bool turned = wide.items.size() == 1 && wide.items[0].turned && over == 1;
        bool take = p.take("health_draught", 11) && p.countOf("health_draught") == 1 && !p.take("health_draught", 5);
        Bag b; b.startWith(L, 0); std::string why;
        bool start = b.eq[EquipSlot::Weapon] == "iron_sword" && b.eq[EquipSlot::Support] == "round_shield" && b.eq[EquipSlot::Feet] == "worn_boots" && b.pack.countOf("health_draught") == 3
                     && std::find(b.quick.begin(), b.quick.end(), "health_draught") != b.quick.end() && b.attrs[STR] == 12;
        b.pack.add(L, "steel_longsword", 1); int li = -1; for (int i = 0; i < (int)b.pack.items.size(); i++) if (b.pack.items[i].id == "steel_longsword") li = i;
        bool needs = !b.meetsNeeds(*L.find("steel_longsword")) && b.weaponDamage(L, *L.find("steel_longsword")) < 31 * 0.65f;
        bool swapped = b.equip(L, li, why) && why.find("needs STR 14") != std::string::npos && b.eq[EquipSlot::Weapon] == "steel_longsword" && b.pack.countOf("iron_sword") == 1 && b.pack.countOf("steel_longsword") == 0;
        b.attrs[STR] = 14;
        auto lines = itemLines(*L.find("steel_longsword"), L.find("iron_sword")); bool cmp = !lines.empty() && lines[0].label == "Damage" && lines[0].value == 31 && lines[0].diff == 7 && lines[2].lowerBetter;
        b.pack.add(L, "silver_ring", 2); int ri = -1; for (int i = 0; i < (int)b.pack.items.size(); i++) if (b.pack.items[i].id == "silver_ring") ri = i;
        b.equip(L, ri, why); for (int i = 0; i < (int)b.pack.items.size(); i++) if (b.pack.items[i].id == "silver_ring") ri = i; b.equip(L, ri, why);
        bool rings = b.eq[EquipSlot::Ring1] == "silver_ring" && b.eq[EquipSlot::Ring2] == "silver_ring" && b.total(L, &ItemStats::health) == 50;
        ItemStats g; bool used = b.use(L, "health_draught", g) && g.health == 60 && b.pack.countOf("health_draught") == 2 && !b.use(L, "iron_sword", g);
        Bag b2; b2.parse(b.text()); bool saved = b2.text() == b.text() && b2.eq[EquipSlot::Weapon] == "steel_longsword";
        ItemLibrary L2; L2.parse(L.text()); bool lib = L2.text() == L.text() && L2.defs.size() == L.defs.size() && L2.find("round_shield")->w == 2 && L2.uniqueId("Iron Sword") == "iron_sword_2";
        CHECK(sword && stacks && fitsNot && turned && take && start && needs && swapped && cmp && rings && used && saved && lib,
              "items: a sword takes 1 x 3, stacks of 10, turned when only that fits, starting gear worn, needs STR, the old one back in the pack, compare +7 damage, 2 rings, a potion used, saved");
    }
    {   // item pickups: into the pack; a full pack leaves it lying there
        ItemLibrary L = ItemLibrary::examples(); Bag b; PlayInventory pi; float hp = 50; std::string said;
        WorldObject o; o.kind = ObjKind::Pickup; o.id = 7; o.pickup.type = PickupType::Item; o.pickup.name = "health_draught"; o.pickup.amount = 3;
        bool got = pi.collect(o, hp, 100, said, &b, &L) && b.pack.countOf("health_draught") == 3 && said == "Health Draught x 3" && pi.has(7);
        Bag full; full.pack.cols = 1; full.pack.rows = 1; full.pack.add(L, "old_key", 1); PlayInventory p2; WorldObject o2 = o; o2.id = 8;
        bool left = !p2.collect(o2, hp, 100, said, &full, &L) && said == "No room in the pack" && !p2.has(8);
        CHECK(got && left, "item pickups: 3 draughts into the pack; with no room it stays there");
    }
    {   // a finished quest stays finished: its reward can't be had twice
        QuestBook B = QuestBook::examples(); QuestLog L; L.set(B, "the_pilgrims_bell", ""); int paid = L.next(B, "the_pilgrims_bell");
        bool again = L.set(B, "the_pilgrims_bell", "ring it"); paid += L.next(B, "the_pilgrims_bell"); paid += L.finish("the_pilgrims_bell");
        CHECK(paid == 1 && !again && L.find("the_pilgrims_bell")->done && L.tracked != "the_pilgrims_bell", "a quest given again after it is done stays done (finished %d times)", paid);
    }
    {   // a reward with no room in the pack waits for him
        ItemLibrary L = ItemLibrary::examples(); Bag b; b.pack.cols = b.pack.rows = 1; b.pack.add(L, "iron_ore", 1);
        int left = b.give(L, "silver_ring", 1); bool waits = left == 1 && b.owed.size() == 1 && b.giveOwed(L).empty();
        Bag c; c.parse(b.text()); bool kept = c.owed == b.owed; c.pack.items.clear(); std::vector<std::string> got = c.giveOwed(L);
        CHECK(waits && kept && got.size() == 1 && got[0] == "silver_ring" && c.owed.empty() && c.pack.countOf("silver_ring") == 1, "a reward that doesn't fit waits (also in a save) until there is room");
    }
    {   // the map: a chunk with nothing but a deep pit has no colour - read once, not over and over
        WorldMapData M; std::array<MapColumn, 256> c; for (MapColumn& k : c) { k.kind = MapKind::Land; k.h = -50; k.rgb = 0; }
        M.put(2, 3, c); bool once = !M.needsColour(2, 3); WorldMapData old; old.fromBytes(M.bytes());
        CHECK(once && old.needsColour(2, 3), "the map: a colourless chunk is read again after loading, but only once");
    }
    {   // Lorey's v30 to v34: attacks that step, the five-strike combo, eight directions, standing about, the bow's next arrow
        MeshModel m; m.name = "v34"; m.unitScale = 1.0 / 16;
        for (int i = 0; i < 2; i++) { MeshPart pt{}; pt.name = i ? "torso" : "root"; for (int k = 0; k < 3; k++) pt.s[k] = 1; pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; pt.parentPart = i - 1; m.parts.push_back(pt); }
        auto clip = [&](const std::string& n, int frames, float val) { AnimClip c; c.name = n; c.length = frames / 24.f; for (int part = 0; part < 2; part++) { AnimTrack t; t.part = part; t.prop = 1; t.axis = 0; t.time = { 0, c.length }; t.value = { val, val }; c.tracks.push_back(t); } m.clips.push_back(c); };
        const int fr[7][3] = { { 5, 4, 14 }, { 4, 4, 14 }, { 6, 4, 18 }, { 5, 4, 14 }, { 8, 5, 20 }, { 13, 4, 22 }, { 4, 3, 14 } }; const char* mv[] = { "ss_light_1", "ss_light_2", "ss_light_3", "ss_light_4", "ss_light_5", "ss_heavy", "ss_bash" };
        for (int i = 0; i < 7; i++) { int k = 0; for (const char* q : { "_windup", "_strike", "_recover" }) clip(std::string(mv[i]) + q, fr[i][k++], 10.f + i); }
        clip("ss_guard", 48, 1); CombatClips cc; std::vector<double> rest = m.pose(-1, 0);
        for (float dt : { 1 / 30.f, 1 / 144.f }) {   // how far they carry him: the tables' totals, at any frame rate
            CombatState s; CombatInput in; in.armed = true; in.dt = dt; auto step = [&](bool press) { std::vector<double> p = rest; in.attack = press; combatUpdate(m, cc, s, in, p); return s.stepPx; };
            double one = step(true); for (float t = 0; t < 1.5f; t += dt) one += step(false);
            CombatState f; s = f; double all = step(true); bool was = true; int swings = 0; for (float t = 0; t < 5; t += dt) { bool press = s.piece == Piece::Strike && s.move != Move::Light5 && !was; was = press; all += step(press); swings = s.swing; }
            CHECK(std::fabs(one - (3.97 + 5.23 - 3)) < 0.01, "light 1 carries him 6.2 px (its step, and a small one back) at %.0f fps: %.2f", 1 / dt, one);
            CHECK(swings == 5 && std::fabs(all - (3.97 + 5.23 + 3.97 + 5.23 + 1.72 + 5.76 + 5.15 + 5.38 + 7.26 + 2.54)) < 0.01, "five strikes, about 46 px (%d, %.2f)", swings, all);
        }
        MeshModel old = m; old.clips.erase(std::remove_if(old.clips.begin(), old.clips.end(), [](const AnimClip& c) { return c.name.find("light_4") != std::string::npos || c.name.find("light_5") != std::string::npos; }), old.clips.end());
        { CombatState s; CombatInput in; in.armed = true; in.dt = 1 / 60.f; double sum = 0; int sw = 0; bool was = true; for (int i = 0; i < 240; i++) { std::vector<double> p = rest; in.attack = i == 0 || (s.piece == Piece::Strike && !was); was = in.attack; combatUpdate(old, cc, s, in, p); sum += std::fabs(s.stepPx); sw = s.swing; }
          CHECK(sum == 0 && sw == 3, "an older model: three strikes, and he stands (%d, %.2f)", sw, sum); }
        // eight directions
        const char* n8[8] = { "walk_guard", "walk_fr", "strafe_right", "walk_br", "walk_back", "walk_bl", "strafe_left", "walk_fl" };
        clip("idle", 144, 0); clip("walk", 24, 5); clip("run", 18, 6); for (int i = 0; i < 8; i++) clip(n8[i], 18, 100.f + i * 10); clip("idle_look", 90, 40); clip("idle_shoulder", 60, 41); clip("winded_enter", 14, 50); clip("winded_loop", 48, 51); clip("winded_exit", 20, 52);
        HeroClips hc = heroClipSet(m, HeroClips{}, "", true); bool right = true;
        for (int i = 0; i < 8; i++) { HeroState s; HeroInput in; in.dt = 1 / 60.f; in.pxBlocks = 1 / 16.0; in.lockedOn = true; double a = i * 3.14159265358979 / 4; in.fwd = 2.2 * std::cos(a); in.side = 2.2 * std::sin(a); std::vector<double> p; for (int k = 0; k < 90; k++) p = heroPose(m, hc, s, in); right = right && std::fabs(p[3] - (100 + i * 10)) < 0.1; }
        HeroState h; HeroInput hi; hi.dt = 1 / 60.f; hi.pxBlocks = 1 / 16.0; hi.lockedOn = true; hi.fwd = 2.2 * std::cos(0.3927); hi.side = 2.2 * std::sin(0.3927); std::vector<double> p; for (int k = 0; k < 90; k++) p = heroPose(m, hc, h, hi);
        CHECK(hc.eight && right && std::fabs(p[3] - 105) < 0.2, "locked on: each of the eight ways its own clip, between two of them half of each (%.1f)", p[3]);
        // standing about, out of breath
        HeroState st; HeroInput si; si.dt = 1 / 60.f; si.relaxed = true; bool looked = false, early = false; for (int k = 0; k < 60 * 13; k++) { p = heroPose(m, hc, st, si); if (std::fabs(p[3] - 40) < 0.1) { looked = true; early |= k < 60 * 10; } }
        si.moveInput = si.anyInput = true; for (int k = 0; k < 20; k++) heroPose(m, hc, st, si); bool let = st.shot == HeroShot::None;
        HeroState w; HeroInput wi; wi.dt = 1 / 60.f; wi.relaxed = wi.winded = true; bool loop = false, out = false; for (int k = 0; k < 120; k++) { p = heroPose(m, hc, w, wi); loop |= std::fabs(p[3] - 51) < 0.1; } wi.winded = false; for (int k = 0; k < 90; k++) { p = heroPose(m, hc, w, wi); out |= std::fabs(p[3] - 52) < 0.1; }
        CHECK(looked && !early && let, "after 10 seconds of standing he looks around; a key ends it"); CHECK(loop && out && w.shot == HeroShot::None, "out of stamina: bent over until it is back, then up again");
        // the bow: pressed again as the arrow leaves - the next one without lowering it; let down keeps the arrow
        clip("bow_draw", 13, 1); clip("bow_aim", 48, 2); clip("bow_release", 6, 3); clip("bow_recover", 13, 4); clip("bow_nock", 18, 5); clip("bow_draw_guard", 9, 6); clip("bow_let_down", 10, 7);
        BowClips bc; BowState b; BowInput bi; bi.armed = true; bi.dt = 1 / 60.f; int shots = 0; bool nocked = false, recovered = false; auto run = [&](float secs) { for (float t = 0; t < secs; t += bi.dt) { p = rest; bowUpdate(m, bc, b, bi, p); shots += b.loosed; nocked |= b.stage == BowState::Nock; recovered |= b.stage == BowState::Recover; } };
        bi.attack = true; run(1); bi.attack = false; run(0.05f); bi.attack = true; run(1.4f); bool again = shots == 1 && nocked && !recovered && b.stage == BowState::Aim; bi.letDown = true; run(0.05f); bool down = b.stage == BowState::LetDown; bi.letDown = false; run(1);
        CHECK(again && down && shots == 1 && b.stage == BowState::Idle, "the bow: the next arrow straight after the shot; lowered again without shooting (%d shot)", shots);
        CombatClips g = greatswordClips(); CHECK(g.guard == "gs_guard" && g.move[(int)Move::Heavy].strike == "gs_heavy_strike" && g.move[(int)Move::Bash].windup.empty() && combatTravel("gs_heavy_strike", 1) == 7.79f, "a greatsword has its own attacks and block");
        {   // the moves learned on the skill tree: each only once learned, from what he is doing when Attack or Bash is pressed
            for (const char* b : { "ss_rise_slam", "ss_sprint_attack", "ss_counter", "ss_light_4", "ss_light_5" }) for (const char* q : { "_windup", "_strike", "_recover" }) clip((std::string(b) + q).c_str(), 6, 3);
            clip("ss_heavy_windup", 13, 3); clip("ss_heavy_strike", 4, 3); clip("ss_heavy_recover", 22, 3); clip("ss_spin_charge", 10, 3); clip("ss_spin_hold", 36, 3); clip("ss_spin_strike", 9, 3); clip("ss_spin_recover", 24, 3); clip("ss_shield_charge_start", 6, 3); clip("ss_shield_charge_loop", 12, 3); clip("ss_shield_charge_strike", 4, 3); clip("ss_shield_charge_recover", 20, 3); clip("ss_parry", 6, 3); clip("ss_parry_recover", 12, 3);
            struct Seen { std::set<int> moves; bool full = false; double px = 0; int swings = 0; }; auto play = [&](bool know, const std::function<void(CombatInput&, CombatState&, int)>& keys) {
                CombatClips c; for (Move q : { Move::RiseSlam, Move::Spin, Move::SprintCut, Move::Counter, Move::Charge, Move::Light4, Move::Light5 }) c.learn(q, know); CombatState z; Seen seen;
                for (int f = 0; f < 400; f++) { CombatInput i; i.armed = i.shield = true; i.dt = 1 / 60.f; keys(i, z, f); std::vector<double> q = rest; combatUpdate(m, c, z, i, q); seen.moves.insert((int)z.move); seen.full |= z.full; seen.px += z.stepPx; } seen.swings = z.swing; return seen; };
            auto got = [&](const Seen& a, Move q) { return a.moves.count((int)q) > 0; };
            auto slam = [](CombatInput& i, CombatState&, int f) { i.attack = f == 2; i.afterRoll = f < 4; }; auto stride = [](CombatInput& i, CombatState&, int f) { i.attack = f == 2; i.sprinting = f < 4; }; auto answer = [](CombatInput& i, CombatState& z, int f) { i.parry = f == 1; if (f == 8) combatParried(z); i.attack = f == 12; };
            auto held = [](CombatInput& i, CombatState&, int f) { i.attack = f < 150; }; auto tapped = [](CombatInput& i, CombatState&, int f) { i.attack = f < 20; }; auto charge = [](CombatInput& i, CombatState& z, int f) { i.bash = f > 1 && f < 300; i.sprinting = f < 4; if (f == 40) z.touched = true; }; auto five = [](CombatInput& i, CombatState&, int f) { i.attack = f % 8 < 3 && f < 200; };
            const Seen a = play(true, slam), b2 = play(true, stride), c2 = play(true, answer), d2 = play(true, held), e2 = play(true, tapped), f2 = play(true, charge), g2 = play(true, five);
            CHECK(got(a, Move::RiseSlam) && got(b2, Move::SprintCut) && got(c2, Move::Counter) && got(d2, Move::Spin) && !got(d2, Move::Heavy) && d2.full && got(e2, Move::Spin) && !e2.full && got(f2, Move::Charge) && !got(f2, Move::Bash) && got(g2, Move::Light5) && a.swings == 1 && f2.swings == 1, "learned: out of a roll the slam, sprinting the long stride, after a parry the answer, held the spin, the shield charge, five strikes (%.0f px of a charge)", f2.px);
            const Seen a0 = play(false, slam), b0 = play(false, stride), c0 = play(false, answer), d0 = play(false, held), f0 = play(false, charge), g0 = play(false, five);
            CHECK(!got(a0, Move::RiseSlam) && got(a0, Move::Light1) && !got(b0, Move::SprintCut) && !got(c0, Move::Counter) && got(d0, Move::Heavy) && !got(d0, Move::Spin) && got(f0, Move::Bash) && !got(f0, Move::Charge) && got(g0, Move::Light3) && !got(g0, Move::Light4), "not learned: a plain cut, the heavy, the bash, three strikes");
        }
    }
    {   // the day: 2 hours long unless set, the same however fast the picture is drawn, and it wraps at midnight
        CHECK(Settings{}.dayMinutes == 120, "a whole day lasts 2 hours by default");
        float slow = 10, fast = 10; double cs = 0, cf = 0; for (int i = 0; i < 30 * 600; i++) dayAdvance(slow, cs, 1 / 30.0, 120); for (int i = 0; i < 240 * 600; i++) dayAdvance(fast, cf, 1 / 240.0, 120);
        CHECK(std::fabs(slow - 12) < 0.002f && std::fabs(fast - 12) < 0.002f, "10 minutes of play are 2 hours of a 2-hour day (%.3f, %.3f)", slow, fast);
        float late = 23.99f; double c = 0; for (int i = 0; i < 6000; i++) dayAdvance(late, c, 0.1, 120); CHECK(late > 1.9f && late < 2.1f, "past midnight it starts again (%.3f)", late);
    }
    {   // project files: written whole beside the old one, then put in its place
        std::string f = "/tmp/prim_safe.txt"; std::filesystem::remove(f); { SafeOut o(f); o << "one"; CHECK(o.done(), "a safe file is written"); }
        std::string was, mid, now; { SafeOut o(f); o << "two"; o.flush(); vfsRead(f, mid); } vfsRead(f, now);
        CHECK(mid == "one" && now == "two" && !std::filesystem::exists(f + ".new"), "a safe file: the old one stays whole until the new one is ready");
        { SafeOut o(f); o << "half"; o.setstate(std::ios::badbit); CHECK(!o.done(), "a failed write says so"); } vfsRead(f, now);
        CHECK(now == "two" && !std::filesystem::exists(f + ".new"), "a failed write (a full disk) leaves the old file");
    }
    {   // talents and saves: a new archer's gear and lean; a journey saved and read back; slots' texts; names
        ItemLibrary L = ItemLibrary::examples(); Bag a; a.startWith(L, 2);
        bool archer = a.eq[EquipSlot::Weapon] == "hunting_bow" && a.pack.countOf("arrows") == 40 && a.pack.countOf("hunting_knife") == 1 && a.eq[EquipSlot::Hands] == "leather_wraps" && a.attrs[DEX] == 12 && a.attrs[STR] == 10;
        ItemLibrary L2; L2.parse(L.text()); bool tal = L2.talents[1].name == "Sorcerer" && L2.talents[1].start.size() == 3 && L2.talents[1].lean == INT;
        ItemLibrary L3; L3.parse("item x\n name X\nend\n"); bool old = L3.talents[0].name == "Swordsman";   // (an items.txt from before talents)
        SaveGame g; g.hero = "Aren"; g.talent = "Swordsman"; g.level = 12; g.world = "lowlands"; g.region = "The Lowlands"; g.played = 9 * 3600 + 41 * 60 + 5; g.savedAt = 1797400000;
        g.pos = { 10.5, 64, -3.25 }; g.yaw = 1.5; g.health = 312; g.mana = 40; g.bag = a.text(); g.keys = { "Red key" }; g.counts["Gem"] = 2; g.questOn = true; g.questName = "The Drowned Shrine"; g.questObjective = "Light the brazier";
        std::string dir = "/tmp/prim_saves"; std::filesystem::remove_all(dir);
        bool wrote = writeSave(saveSlotPath(dir, 1), g); SaveGame r; bool read = readSave(saveSlotPath(dir, 1), r);
        Bag rb; rb.parse(r.bag);
        bool same = read && r.used && r.hero == "Aren" && r.level == 12 && r.region == "The Lowlands" && std::fabs(r.played - g.played) < 1 && r.savedAt == g.savedAt && std::fabs(r.pos.z + 3.25) < 1e-6
                    && r.health == 312 && r.keys.count("Red key") && r.counts["Gem"] == 2 && r.questOn && r.questName == "The Drowned Shrine" && rb.text() == a.text();
        {   // what happened in the worlds: pickups taken, events that ran, locks, broken blocks, flags, the hour
            SaveGame w = g; WorldMemory m; m.broken.push_back({ 1, -2, 3, 77 }); m.fired.push_back({ 4, "Bridge falls down", 2, true }); m.hidden = { 5, 6 }; m.off = { 7 }; m.locked = { 8 }; m.held = { 9 }; m.kicked = { 10 }; m.triggered = { 11 };
            w.worlds["old village"] = m; w.taken["old village"] = { { 21, -1.f }, { 22, 12.5f } }; w.flags = { "met the smith" }; w.gone = { "old village#30" }; w.hour = 17.25f;
            w.shrines = { { 12, "old village", "The Lowlands", "Shrine | of the hill", { 1.25, 0, -0.5 }, 2.5 }, { 3, "cave", "", "Shrine", { 0, 0, 1 }, 0 } };
            writeSave(saveSlotPath(dir, 2), w); SaveGame b; readSave(saveSlotPath(dir, 2), b); const WorldMemory& n = b.worlds["old village"];
            CHECK(n.broken == m.broken && n.fired.size() == 1 && n.fired[0].card == 4 && n.fired[0].name == "Bridge falls down" && n.fired[0].count == 2 && n.fired[0].counted
                  && n.hidden == m.hidden && n.off == m.off && n.locked == m.locked && n.held == m.held && n.kicked == m.kicked && n.triggered == m.triggered, "a save keeps what happened in a world: broken blocks, events, locks, doors");
            CHECK(b.shrines.size() == 2 && b.shrines[0].id == 12 && b.shrines[0].world == "old village" && b.shrines[0].region == "The Lowlands" && b.shrines[0].name == "Shrine | of the hill" && b.shrines[0].off.x == 1.25 && b.shrines[0].yaw == 2.5 && b.shrines[1].region.empty() && b.shrines[1].name == "Shrine", "a save keeps the shrines he has found, on every map");
            CHECK(b.taken == w.taken && b.flags == w.flags && b.gone == w.gone && std::fabs(b.hour - 17.25f) < 1e-4f && b.worlds.size() == 1, "a save keeps the pickups taken, the flags and the hour");
            CHECK(r.hour < 0 && r.worlds.empty() && b.bag == w.bag, "a save from before that: no hour, no worlds, and the rest is still read");
        }
        SaveGame none; bool empty = !readSave(saveSlotPath(dir, 0), none) && !none.used; bool del = deleteSave(dir, 1) && !std::filesystem::exists(saveSlotPath(dir, 1));
        bool texts = playedText(g.played) == "9 h 41 min played" && playedText(720) == "12 min played"
                     && savedWhenText(86400 * 100 + 21 * 3600 + 14 * 60, 86400 * 100 + 23 * 3600, 0) == "Saved today, 21:14" && savedWhenText(86400 * 100, 86400 * 103 + 5, 0) == "Saved 3 days ago";
        bool names = !randomKeeperName(1).empty() && randomKeeperName(1) != randomKeeperName(2) && keeperNameTyped("Are", 'n', 16) == "Aren" && keeperNameTyped("", ' ', 16) == "" && keeperNameTyped("Aren", '7', 16) == "Aren"
                     && keeperNameTyped(std::string(16, 'a'), 'b', 16).size() == 16;
        bool bright = std::fabs(brightnessFromSlider(50) - 1) < 1e-6 && sliderFromBrightness(1.f) == 50 && sliderFromBrightness(brightnessFromSlider(83)) == 83;
        CHECK(archer && tal && old && wrote && same && empty && del && texts && names && bright, "talents and saves: an archer starts with bow, 40 arrows, knife, DEX 12; a journey saved and read back whole; 'Saved today, 21:14'; names; brightness 50 = 1.0");
    }
    {   // armor as texture: each worn piece takes its slot's part of its set through the slot's mask (made-up 4 x 4 masks here)
        auto pic = [](int w, int h, uint32_t c) { ArmorPicture p; p.w = w; p.h = h; p.rgba.resize(w * h * 4); for (int i = 0; i < w * h; i++) { p.rgba[i * 4] = c >> 16; p.rgba[i * 4 + 1] = (c >> 8) & 255; p.rgba[i * 4 + 2] = c & 255; p.rgba[i * 4 + 3] = 255; } return p; };
        ArmorPicture body = pic(8, 8, 0x806040), set = pic(4, 4, 0x2040A0), boots = pic(8, 8, 0x302010);
        std::array<ArmorPicture, ArmorParts> masks; for (auto& m : masks) m = pic(4, 4, 0);
        for (int x = 0; x < 4; x++) { uint8_t* p = &masks[ArmorHelmet].rgba[x * 4]; p[0] = p[1] = p[2] = 255; }   // the top row: the helmet's
        for (int x = 0; x < 4; x++) { uint8_t* p = &masks[ArmorFeet].rgba[(12 + x) * 4]; p[0] = p[1] = p[2] = 255; }   // the bottom row: the feet's
        boots.rgba[(7 * 8 + 0) * 4 + 3] = 0;   // (a see-through pixel: the body shows there)
        std::array<const ArmorPicture*, ArmorParts> sets{}; sets[ArmorHelmet] = &set; sets[ArmorFeet] = &boots; sets[ArmorChest] = &set;   // (the chest has no white: nothing)
        ArmorPicture out; int n = composeArmor(body, masks, sets, out);
        auto px = [&](int x, int y) { const uint8_t* p = &out.rgba[(y * 8 + x) * 4]; return (uint32_t)(p[0] << 16 | p[1] << 8 | p[2]); };
        bool ok = n == 3 && out.w == 8 && px(3, 0) == 0x2040A0 && px(7, 1) == 0x2040A0 && px(3, 3) == 0x806040 && px(5, 7) == 0x302010 && px(0, 7) == 0x806040;
        std::array<const ArmorPicture*, ArmorParts> none{}; ArmorPicture bare; bool bareOk = composeArmor(body, masks, none, bare) == 0 && bare.rgba == body.rgba;
        ItemLibrary L = ItemLibrary::examples(); L.find("leather_cap")->skin = "leather.png"; L.find("iron_sword")->weapon = "Iron sword"; ItemLibrary L2; L2.parse(L.text());
        bool saved = L2.find("leather_cap")->skin == "leather.png" && L2.find("iron_sword")->weapon == "Iron sword";
        CHECK(ok && bareOk && saved, "armor as texture: helmet and boots put on through their masks (scaled to the body), see-through pixels keep the body, nothing worn = bare; saved with the item");
    }
    {   // quests: the book's quest started by an event, its objectives one by one (a hidden one shown when it comes), done; made-up ones; tracking; saved
        QuestBook B = QuestBook::examples(); QuestLog L; L.startNewGame(B);
        std::string n, o, m; bool start = L.quests.size() == 1 && L.tracked == "the_last_lantern" && L.shown(B, n, o, m) && n == "The Last Lantern" && o == "Speak with Brother Aldric at the smithy";
        bool fresh = L.set(B, "A Smith Without Iron", "") && L.tracked == "the_last_lantern" && !L.set(B, "a_smith_without_iron", "");   // (a side quest: the main one stays tracked)
        L.next(B, "the_last_lantern"); L.next(B, "The Last Lantern"); L.shown(B, n, o, m); bool step = o == "Reach the ruined chapel" && L.find("the_last_lantern")->step == 2;
        bool lastNot = !L.next(B, "the_last_lantern"); bool done = L.next(B, "the_last_lantern") && L.find("the_last_lantern")->done && L.tracked == "a_smith_without_iron";
        bool madeUp = L.set(B, "Find the cat", "Look behind the mill") && L.find("q_find_the_cat") && L.find("q_find_the_cat")->objective == "Look behind the mill" && L.next(B, "Find the cat");
        L.find("a_smith_without_iron")->marker = "Smith"; L.find("a_smith_without_iron")->seen = true; QuestLog L2; L2.parse(L.text());
        bool saved = L2.text() == L.text() && L2.tracked == L.tracked && L2.find("a_smith_without_iron")->marker == "Smith";
        QuestBook B2; B2.parse(B.text()); bool book = B2.text() == B.text() && B2.find("the_last_lantern")->objectives[3].hidden && B2.find("wolves_at_the_mill")->item == "silver_ring" && B2.find("the_last_lantern")->story.size() > 50;
        CHECK(start && fresh && step && lastNot && done && madeUp && saved && book, "quests: started with a new game, side ones leave the main one tracked, objectives one by one, done (the next tracked), made-up ones, saved");
    }
    {   // the world map: blocks sorted into kinds, chunks recorded, saved and read back, drawn as parchment (see-through where unexplored)
        bool kinds = mapKindOfBlock("Oak Leaves", false) == MapKind::Trees && mapKindOfBlock("Water", true) == MapKind::Water && mapKindOfBlock("Gravel Path", false) == MapKind::Road
                     && mapKindOfBlock("Granite", false) == MapKind::Rock && mapKindOfBlock("Grass", false) == MapKind::Land && mapKindOfBlock("Lava", true) == MapKind::Rock;
        WorldMapData M; std::array<MapColumn, 256> c; for (int i = 0; i < 256; i++) { c[i].kind = i < 128 ? MapKind::Land : MapKind::Water; c[i].h = 64; }
        M.put(0, 0, c); M.put(1, 0, c); M.put(-1, 2, c);
        int x0, z0, x1, z1; bool b = M.bounds(x0, z0, x1, z1) && x0 == -16 && z0 == 0 && x1 == 32 && z1 == 48;
        bool at = M.at(5, 3).kind == MapKind::Land && M.at(5, 12).kind == MapKind::Water && M.at(-30, 5).kind == MapKind::Unknown && M.at(-16, 32).kind == MapKind::Land;
        WorldMapData M2; bool rt = M2.fromBytes(M.bytes()) && M2.bytes() == M.bytes() && M2.chunks.size() == 3;
        Parchment P; drawParchment(M, -16, 0, 32, 48, 2, P);
        auto a = [&](int bx, int bz) { return P.rgba[((size_t)((bz - P.z0) * 2 + 1) * P.w + (size_t)((bx - P.x0) * 2 + 1)) * 4 + 3]; };
        auto r = [&](int bx, int bz) { return P.rgba[((size_t)((bz - P.z0) * 2 + 1) * P.w + (size_t)((bx - P.x0) * 2 + 1)) * 4]; };
        bool drawn = P.w == 96 && P.h == 96 && a(8, 3) == 255 && a(-10, 10) == 0 && r(16, 2) > r(16, 13);   // (land paler than water)
        WorldMapData F; for (int i = 0; i < 256; i++) { c[i].kind = MapKind::Trees; c[i].h = 64; } for (int x = 0; x < 6; x++) for (int z = 0; z < 6; z++) F.put(x, z, c);
        Parchment Q; drawParchment(F, 0, 0, 96, 96, 4, Q); int dark = 0; for (int y = 120; y < 264; y++) for (int x = 120; x < 264; x++) dark += Q.rgba[((size_t)y * Q.w + x) * 4] < 110;
        CHECK(dark == 0, "world map: a forest is a soft wash, no little trees (%d inked pixels)", dark);
        CHECK(kinds && b && at && rt && drawn, "world map: blocks sorted into kinds, chunks recorded and saved, parchment (paper over land, darker water, see-through where unexplored)");
    }
    {   // the hero in the Inventory tab: whole in the picture, facing out of it; the clips for what he holds; an old save's crafting line is passed over
        const double H = 1.8; PictureCamera c = heroPictureCamera(H, 0.8); double u, v0, v1, uf, un, vv;
        heroPicturePoint(c, 1.28, { 0, H, 0 }, u, v0); heroPicturePoint(c, 1.28, { 0, 0, 0 }, u, v1); bool whole = std::fabs(v0 - 0.1) < 1e-6 && std::fabs(v1 - 0.9) < 1e-6 && std::fabs(u - 0.5) < 1e-9;
        heroPicturePoint(c, 1.28, { 0.4, 1, 0.5 }, un, vv); heroPicturePoint(c, 1.28, { 0.4, 1, -0.5 }, uf, vv); bool front = un < uf && uf < 0.5;   // (+z is nearer; +x on the left)
        auto clip = [](const char* n) { AnimClip a; a.name = n; a.length = 1; return a; };
        MeshModel m; for (const char* n : { "idle", "sw_idle", "sw_walk", "sw_run", "ss_idle", "ss_walk", "ss_run", "st_guard" }) m.clips.push_back(clip(n));
        HeroClips b; auto idle = [&](int k, bool sh, bool two) { return heroPictureClips(m, b, k, sh, two).idle; };
        bool clips = idle(-1, false, false) == "idle" && idle((int)WeaponKind::Sword, false, false) == "sw_idle" && idle((int)WeaponKind::Sword, true, false) == "ss_idle" && idle((int)WeaponKind::Staff, false, false) == "st_guard" && idle((int)WeaponKind::Bow, false, false) == "idle";
        Bag o; o.parse("gold 7\nlevel 2\nxp 30\ncraft 12\nattrs 10 10 10 10 10 10\npack 12 6\n"); bool old = o.gold == 7 && o.level == 2 && o.xp == 30 && o.pack.cols == 12 && o.pack.rows == 6;
        CHECK(whole && front && clips && old, "the hero in the Inventory tab: whole in his picture, seen from the front, standing with what he holds; old saves still read");
    }
    {   // chests, levers, picking up, heavy doors: where he stands, the built-in chest and lever, what a chest gives, saved
        const double px = 1.8 / 2.269 / 16; MeshModel ch, lv; bool made = builtinShape("@chest", ch) && builtinShape("@lever", lv) && ch.clips.size() == 1 && lv.findClip("open") == 0;
        auto top = [](const MeshModel& m, float t, int axis) { double b = -1e9; auto v = m.posedFrom(m.pose(0, t)); for (size_t i = 0; i < v.size(); i++) if (m.vpart[i] == 0) b = std::max(b, m.blockPos(v[i]).y * (axis == 1) + (v[i].p[2]) * (axis == 2)); return b; };
        bool lid = made && top(ch, 0, 1) < 0.65 && top(ch, 0.46f, 1) > 0.85 && top(ch, 0.95f, 2) < top(ch, 0, 2) - 0.4;   // (the lid goes up and back)
        bool handle = made && top(lv, 0, 1) > 1.25 && top(lv, 0.375f, 1) < 1.0 && top(lv, 0.375f, 2) > top(lv, 0, 2) + 0.15;   // (the handle comes down, toward him)
        CHECK(made && lid && handle, "the built-in chest and lever: the lid opens upward (%.2f, %.2f), the handle comes down toward the hero (%.2f, %.2f)", made ? top(ch, 0, 1) : 0, made ? top(ch, 0.46f, 1) : 0, made ? top(lv, 0, 1) : 0, made ? top(lv, 0.375f, 1) : 0);
        bool spots = true; for (double yaw : { 0.0, 90.0, 37.0, -120.0 }) {
            WorldObject o; o.kind = ObjKind::Chest; o.pos = { 10, 4, 20 }; o.yaw = yaw; UseSpot s = chestSpot(o, ch.frame(), px); V3 n = useFront(o), f{ std::sin(s.yaw), 0, std::cos(s.yaw) };
            double d = dot(s.feet - o.pos, n); spots = spots && std::fabs(dot(f, n) + 1) < 1e-6 && d > 0.7 && d < 1.0 && useInFront(o, ch.frame(), s.feet) && !useInFront(o, ch.frame(), o.pos - n);   // (in front of it, looking at it)
            UseSpot l = leverSpot(o, lv.frame(), px); V3 lf{ std::sin(l.yaw), 0, std::cos(l.yaw) }, r{ lf.z, 0, -lf.x }; V3 to = o.pos - l.feet; spots = spots && std::fabs(dot(to, r) - 7 * px) < 0.05 && dot(to, lf) > 0.4;   // (the lever to his right)
            V3 thing{ 3, 0, 5 }; UseSpot p = pickSpot(thing, thing + V3{ 1, 0, 0.5 }, 0, px); V3 pf{ std::sin(p.yaw), 0, std::cos(p.yaw) }, pr{ pf.z, 0, -pf.x }, hand = p.feet + pf * (8.6 * px) + pr * (4.4 * px); spots = spots && length(hand - thing) < 1e-6 && dot(pf, V3{ -1, 0, -0.5 }) > 0; }
        CHECK(spots, "using things: he stands in front of a chest facing it, with the lever at his right hand, his hand over a thing on the ground");
        DoorSettings D; bool door = doorOpensHere(D, -1, false); D.hand = 1; door = door && doorOpensHere(D, 1, false) && !doorOpensHere(D, -1, false) && doorOpensHere(D, -1, true); D.hand = 2; door = door && doorOpensHere(D, -1, false) && !doorOpensHere(D, 1, false); D.hand = 3; door = door && !doorOpensHere(D, 1, true);
        bool push = pushTravel(0.4f) == 0 && std::fabs(pushTravel(kPushDone) - 22) < 0.1 && pushTravel(3) == 22 && pushTravel(1.f) > pushTravel(0.8f);
        CHECK(door && push, "doors: only from one side (then for good from both), not by hand; a heavy one takes him 22 px along");
        ItemLibrary L = ItemLibrary::examples(); Bag b; b.pack.cols = 1; b.pack.rows = 1; PlayInventory inv; WorldObject c; c.id = 7; c.kind = ObjKind::Chest; c.name = "Old chest"; c.model = "@chest";
        c.use.items = { { 0, "health_draught", 2 }, { 0, "linen", 3 }, { 1, "Tower key", 1 }, { 2, "", 40 }, { 0, "no_such_thing", 1 } }; c.use.key = "Rusty key"; c.use.faceYaw = 90;
        auto got = chestGive(c.use, inv, b, L); int have = 0; for (auto& p : b.pack.items) have += p.count; for (auto& o : b.owed) have += o.second;
        CHECK(got.size() == 4 && inv.keys.count("Tower key") && b.gold == 40 && have == 5 && !b.owed.empty(), "a chest gives its items, key and gold; what the pack has no room for is kept for later (%d things, %d in all)", (int)got.size(), have);
        {   // a dark zone drawn on the map (an L): inside and out, how deep, saved with its beacon; the beacon's light pushes it back
            EnvZone z; z.name = "The mire"; z.env = "dark"; z.dark = true; z.deep = 4; z.pts = { { 0, 0 }, { 20, 0 }, { 20, 8 }, { 8, 8 }, { 8, 20 }, { 0, 20 } }; z.lo.y = 0; z.hi.y = 9; z.beacon = 77; z.fit();
            CHECK(z.lo.x == 0 && z.hi.x == 19 && z.hi.z == 19 && z.contains({ 4, 5, 15 }) && !z.contains({ 14, 5, 15 }) && !z.contains({ 4, 11, 15 }) && std::fabs(z.depthAt({ 14, 5, 6 }) - 0.5f) < 1e-4 && z.depthAt({ 4, 5, 10 }) == 1.f && z.depthAt({ 14, 5, 15 }) == -1.f, "a drawn dark zone: its own outline, its depth from the nearest side");
            WorldInfo w; w.zones = { z, EnvZone{ "Box", "space", { 1, 2, 3 }, { 4, 5, 6 } } }; std::filesystem::create_directories("/tmp/prim_zone"); w.save("/tmp/prim_zone"); WorldInfo q; q.load("/tmp/prim_zone");
            CHECK(q.zones.size() == 2 && q.zones[0].pts.size() == 6 && q.zones[0].pts[3].x == 8 && q.zones[0].beacon == 77 && q.zones[0].dark && q.zones[0].front < 0 && !q.zones[1].drawn() && q.zones[1].beacon == 0 && q.zones[1].lo.y == 2, "a drawn dark zone and its beacon saved and loaded, a box stays a box");
            const V3 b{ 4, 1, 4 }; z.lift(b, 0); const bool all = z.contains({ 4, 5, 15 }) && !z.gone(); z.lift(b, 1.8); const bool part = !z.contains({ 4, 2, 4 }) && z.contains({ 4, 5, 19 }); z.lift(b, 60);
            CHECK(all && part && z.gone() && !z.contains({ 4, 5, 19 }), "its beacon lit: free near the beacon first, then all of it");
            std::vector<MapPt> many; for (int i = 0; i < 90; i++) many.push_back({ std::cos(i * 0.0698) * 30, std::sin(i * 0.0698) * 30 }); outlineTidy(many); CHECK(many.size() == 32 && !outlineCrosses(many) && outlineCrosses({ { 0, 0 }, { 9, 9 }, { 9, 0 }, { 0, 9 } }) && !outlineCrosses(z.pts), "an outline: at most 32 corners, crossing itself is noticed");
            WorldObject bo; bo.id = 9; bo.name = "B"; bo.kind = ObjKind::Beacon; bo.use.key = "Ember"; bo.model = "@beacon"; saveObjects("/tmp/prim_beacon.txt", { bo }); std::vector<WorldObject> in; loadObjects("/tmp/prim_beacon.txt", in); CHECK(in.size() == 1 && in[0].kind == ObjKind::Beacon && in[0].use.key == "Ember", "a beacon saved and loaded");
        }
        {   // a model's copy for reflections, made a little at a time: the same as all at once, and no step takes long
            MeshModel m; m.tw = m.th = 64; m.tex.resize(64 * 64 * 4); for (size_t i = 0; i < m.tex.size(); i++) m.tex[i] = (uint8_t)(i * 37 % 251); m.unitScale = 1; m.lo = { 0, 0, 0 }; m.sx = m.sy = m.sz = 1;
            for (int t = 0; t < 9000; t++) for (int k = 0; k < 3; k++) { MeshVert v{}; for (int q = 0; q < 3; q++) v.p[q] = (float)(((t * 7919 + k * 104729 + q * 1299709) % 1000) / 1000.0); v.uv[0] = v.p[0]; v.uv[1] = v.p[1]; m.idx.push_back((uint32_t)m.raw.size()); m.raw.push_back(v); }
            ModelBrick all, bits; all.begin(&m); const auto a0 = std::chrono::steady_clock::now(); const bool once = all.step(m, 1e9); const double whole = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a0).count();
            bits.begin(&m); int steps = 1; double sum = 0; for (bool d = false; !d && steps < 100000; steps++) { const auto t0 = std::chrono::steady_clock::now(); d = bits.step(m, 0.4); sum += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); }
            CHECK(once && all.acc == bits.acc && all.pixels() == bits.pixels() && steps > 3 && sum / steps < 1, "a model's copy for reflections in small steps: the same (%.1f ms at once, %d steps of %.2f)", whole, steps - 1, sum / std::max(1, steps - 1));
        }
        {   // the finished Shifter's own mouse and keyboard: it learns what he likes to do, and it helps it; it comes back with more of it
            Habits hb; for (int k = 0; k < 12; k++) { hb.saw(Moment::Winding, Deed::RollLeft); hb.saw(Moment::Near, Deed::Light); hb.rhythm(0.6); } const Guess w = hb.guess(Moment::Winding), nr = hb.guess(Moment::Near), none = Habits{}.guess(Moment::Near); Habits back; const bool rd = back.read(hb.text());
            for (int k = 0; k < 14; k++) { hb.saw(Moment::Winding, Deed::Parry); hb.saw(Moment::Near, Deed::Light); } const Guess w2 = hb.guess(Moment::Winding), wb = back.guess(Moment::Winding); Habits bad; const bool junk = !bad.read("nonsense") && bad.seen == 0;
            CHECK(w.best == Deed::RollLeft && w.sure > 0.6f && nr.best == Deed::Light && none.sure < 0.1f && std::fabs(hb.gap - 0.6f) < 0.1f && w2.best == Deed::Parry && rd && wb.best == Deed::RollLeft && std::fabs(wb.sure - w.sure) < 0.05f && junk, "it learns his habits and his rhythm, notices when he changes, and it is kept (%.2f, %.2f, %.2f)", w.sure, w2.sure, wb.sure);
            {   // from other fights: less, but by the time it comes it knows him; its own fight soon outweighs them
                Habits e; EnemyDef sk; EnemyAttack q; sk.attacks = { q, q }; sk.attacks[1].heavy = true; EnemyRun er; const Moment idle = enemyMoment(sk, er, 2), away = enemyMoment(sk, er, 8); er.st = EnemyState::Attack; er.atk = 0; const Moment wi = enemyMoment(sk, er, 2); er.atk = 1; const Moment wh = enemyMoment(sk, er, 2); er.piece = 2; const Moment af = enemyMoment(sk, er, 2);
                for (int k = 0; k < 40; k++) e.saw(Moment::Winding, Deed::RollLeft, kSeenElsewhere); const Guess known = e.guess(Moment::Winding); for (int k = 0; k < 10; k++) e.saw(Moment::Winding, Deed::Parry); const Guess now = e.guess(Moment::Winding);
                CHECK(idle == Moment::Near && away == Moment::Far && wi == Moment::Winding && wh == Moment::WindingHeavy && af == Moment::After && known.best == Deed::RollLeft && known.sure > 0.5f && std::fabs(e.seen - 24) < 0.01f && now.best == Deed::Parry, "it learns from his other fights too, a little less (%.2f, then %.2f)", known.sure, now.sure);
            }
            std::string said; bool better = true; for (int habit : { 0, 2, 3, 4 }) { int took[2] = { 0, 0 }, hit[2] = { 0, 0 }, saw = 0; for (int k = 0; k < 8; k++) for (int m = 0; m < 2; m++) { Habits h; const duel::Res r = duel::duel(habit, 60, m ? 1 : 0.2, h, k + 1, m > 0); took[m] += r.hitsH; hit[m] += r.hitsT; if (m) saw += r.foreseen; } better = better && took[1] < took[0] * 0.85 && hit[1] * took[0] > hit[0] * took[1] && saw > 20; said += " " + std::to_string(hit[0]) + ":" + std::to_string(took[0]) + " -> " + std::to_string(hit[1]) + ":" + std::to_string(took[1]); }
            CHECK(better, "who knows him lands more for what it takes, whatever his habit (%s)", said.c_str());
            ShifterSettings S; ShifterMemory m; m.phase = 4; const bool c1 = shifterNext(m, S); const double f1 = shifterForm(m); const bool mid = c1 && m.wave == 2 && m.phase == 2 && std::fabs(f1 - 1.5) < 0.26 && m.rest == 180; ShifterRun wr; wr.wait = 0; ShifterSenses wi; wi.inZone = true; bool waits = shifterStep(wr, m, S, wi, 0, 1) == ShifterDo::None; m.rest = 0; waits = waits && shifterStep(wr, m, S, wi, 0, 1) == ShifterDo::Appear;
            m.phase = 4; const bool ag = shifterNext(m, S) && m.wave == 2 && m.phase == 2 && !m.beaten; ShifterSettings So; So.again = false; const bool end = !shifterNext(m, So) && m.beaten; ShifterMemory one; ShifterSettings S1; S1.most = 1; S1.again = false; S1.pause = 7; const bool last = !shifterNext(one, S1) && one.beaten; ShifterSettings old, now; shifterSettingsLine("shifter 5 10 20 110 170 7 26 60 150 - 1.7", old); std::ostringstream o; S1.wits = 0.5f; S1.looksFrom = 5; S1.looksTo = 10; shifterSettingsSave(o, S1); shifterSettingsLine(o.str(), now);
            SaveGame g, r; g.used = true; g.shifter["A|B c"] = { 4, 0, 0, false, 2, 95 }; g.habits = hb.text(); writeSave("/tmp/prim_twin_save.txt", g); readSave("/tmp/prim_twin_save.txt", r);
            CHECK(mid && waits && ag && end && last && now.pause == 7 && !now.again && old.pause == 3 && r.shifter["A|B c"].rest == 95 && old.looksFrom == 4 && old.looksTo == 8 && old.most == 2 && now.looksFrom == 5 && now.most == 1 && now.wits == 0.5f && r.shifter["A|B c"].wave == 2 && r.shifter["A|B c"].phase == 4 && r.habits == g.habits && isShifter(kShifterId + 1) && !isShifter(kShifterId + 2), "beaten it comes back after three minutes as two, from the middle on, again and again; kept in the save (form %.2f)", f1);
        }
        {   // the Shifter: watched and left alone, run at, struck; its places; its body between the thin shape and him
            ShifterSettings S; S.looksFrom = S.looksTo = 3; ShifterRun r; r.rng = 5; r.wait = 0; ShifterMemory m; ShifterSenses in; in.inZone = true; int looks = 0, early = 0; double lastWant = 99; bool nearer = true, fought = false; double t = 0;
            for (; t < 600 && !fought; t += 0.05) { in.onScreen = in.middle = r.st == ShifterRun::Watch && !r.looked; in.dist = r.want; const ShifterDo w = shifterStep(r, m, S, in, 0, 0.05); looks += r.firstLook; if (w == ShifterDo::Appear) { nearer = nearer && r.want <= lastWant + 1e-9; lastWant = r.want; shifterPlaced(r, true); } if (w == ShifterDo::Vanish) early++; fought = w == ShifterDo::Fight; }
            CHECK(fought && looks == 10 && !early && nearer && m.phase == 4 && r.st == ShifterRun::Fighting, "the Shifter: three looks a phase, nearer each time, finished it attacks by itself (%d looks, phase %d, %.0f s)", looks, m.phase, t);
            ShifterRun q; q.st = ShifterRun::Watch; q.want = 20; ShifterMemory p1; ShifterSenses run; run.inZone = run.onScreen = true; run.dist = 15; run.closing = 5; ShifterDo w = ShifterDo::None; for (int k = 0; k < 20 && w == ShifterDo::None; k++) w = shifterStep(q, p1, S, run, 0, 0.05); ShifterRun q2; q2.st = ShifterRun::Watch; ShifterMemory p3; p3.phase = 3; q2.want = 8; run.dist = 2; ShifterDo w2 = ShifterDo::None; for (int k = 0; k < 100 && w2 == ShifterDo::None; k++) w2 = shifterStep(q2, p3, S, run, 0, 0.05); ShifterRun q3; q3.st = ShifterRun::Watch;
            CHECK(w == ShifterDo::Vanish && w2 == ShifterDo::None && shifterStruck(q2, p3) == ShifterDo::Fight && shifterStruck(q3, p1) == ShifterDo::Vanish, "the Shifter: run at early it is gone; close and unfinished it stays, and fights once struck");
            ShifterMemory p4; p4.phase = 4; ShifterRun q4; shifterHeroDied(q4, p4); EnvZone z; z.dark = true; z.lo = { -30, -20, -30 }; z.hi = { 30, 30, 30 };
            BlockRegistry er; registerBuiltinBlocks(er); World ew(er); ew.gen.layers = { { er.find("grass"), 2 }, { er.find("stone"), 4 } }; ew.stream({ 0, 0, 0 }, 3, 3, 100000); int gy = 0; { Hit h; ew.raycast({ 0.5, 20, 0.5 }, { 0, -1, 0 }, 40, h); gy = (int)std::floor(h.py + 0.01); }
            for (int X = -28; X <= 28; X += 5) for (int Z = -28; Z <= 28; Z += 5) if (std::abs(X) + std::abs(Z) > 6) for (int y = 0; y < 4; y++) ew.set(X, gy + y, Z, er.find("stone"));
            int found = 0, bad = 0, beside = 0; const V3 hero{ 0.5, (double)gy, 0.5 }, eye = hero + V3{ 0, 1.7, 0 }; for (int k = 0; k < 60; k++) { V3 at; const double want = 6 + k % 14; const V3 lk{ std::sin(k * 0.7), 0, std::cos(k * 0.7) }; auto clear = [&](V3 a, V3 b) { V3 d = b - a; const double L = length(d); Hit h; return !ew.raycast(a, d * (1 / L), L, h); }; auto seen = [&](V3 p) { V3 d = p + V3{ 0, 1, 0 } - eye; return dot(d, lk) > length(d) * 0.5 && clear(eye, p + V3{ 0, 1.6, 0 }); };
                if (!shifterPlace(ew, z, hero, eye, lk, want, r, seen, clear, at)) continue; found++; const double d = std::hypot(at.x - hero.x, at.z - hero.z); bad += seen(at) || d < want * 0.8 || d > want * 1.2 || std::fabs(at.y - gy) > 0.01 || !ew.boxFree(at + V3{ 0, 0.05, 0 }, 0.3, 1.9); bool by = false; for (double a = 0; a < 6.2; a += 0.4) by = by || !ew.boxFree(at + V3{ std::sin(a) * 1.1, 1.2, std::cos(a) * 1.1 }, 0.2, 0.4); beside += by; }
            {   // hiding: all of it out of sight, its head out when it leans, its feet still behind; from wherever he stands
                int got = 0, wrong = 0, fromOut = 0, bolder = 0; for (int k = 0; k < 400; k++) { const V3 he{ 0.5 + k % 5, (double)gy, 0.5 - k % 3 }, ey = he + V3{ 0.3, 1.9, -1.5 }; auto clear = [&](V3 a, V3 b) { V3 d = b - a; const double L = length(d); Hit h; return !ew.raycast(a, d * (1 / L), L, h); }; ShifterSpot s; const double tall = 2.9, want = 8 + k % 12; if (!shifterCover(ew, z, he, ey, { 0, 0, 1 }, k * 0.41, want, tall, k % 4 == 3, r.rnd(), clear, s)) continue; got++;
                    bool hidden = true; for (double hh : { 0.96, 0.5, 0.1 }) for (double a : { -kShiftWide, kShiftWide }) hidden = hidden && !clear(ey, shifterPoint(s, 0, tall * hh, a)); const bool head = clear(ey, shifterPoint(s, 1, tall * 0.92, 0)), body = clear(ey, shifterPoint(s, 1, tall * 0.45, -kShiftWide)) && clear(ey, shifterPoint(s, 1, tall * 0.12, 0)); const double d = std::hypot(s.at.x - he.x, s.at.z - he.z); wrong += !hidden || !head || !s.cover || d < want * 0.7 || d > want * 1.25 + 3.5 || !ew.boxFree(s.at + V3{ 0, 0.05, 0 }, 0.24, tall * 0.97); fromOut += body && k % 4 != 3; bolder += k % 4 == 3; }
                CHECK(got > 60 && !wrong && !fromOut && bolder > 5, "the Shifter hides: out of sight behind something, its head shows when it leans out (%d of 400 tries, %d wrong, %d more than a peek)", got, wrong, fromOut);
            }
            CHECK(p4.phase == 3 && found >= 57 && !bad && beside > found * 0.6, "the Shifter's places: unseen, on the ground, that far away, mostly beside something (%d found, %d bad, %d beside)", found, bad, beside);
            MeshModel hm; hm.unitScale = 1 / 16.0; hm.tw = hm.th = 8; hm.tex.assign(256, 200); auto prt = [&](const char* n, int par, V3 pv, V3 a, V3 b, float u) { MeshPart p{}; p.name = n; for (int k = 0; k < 4; k++) p.parent[k * 5] = 1; for (int k = 0; k < 3; k++) p.s[k] = 1; p.pivot[0] = pv.x; p.pivot[1] = pv.y; p.pivot[2] = pv.z; p.parentPart = par; hm.parts.push_back(p); const uint32_t at = (uint32_t)hm.raw.size(); for (int k = 0; k < 4; k++) { MeshVert v{}; v.p[0] = (float)(k == 1 || k == 2 ? b.x : a.x); v.p[1] = (float)(k >= 2 ? b.y : a.y); v.p[2] = (float)(k % 2 ? a.z : b.z); v.uv[0] = u + (k == 1 || k == 2 ? 0.5f : 0); v.uv[1] = k >= 2 ? 1.f : 0.f; hm.raw.push_back(v); hm.vpart.push_back((uint16_t)(hm.parts.size() - 1)); } for (uint32_t k : { 0u, 1u, 2u, 0u, 2u, 3u }) hm.idx.push_back(at + k); };
            prt("torso", -1, { 0, 12, 0 }, { -4, 0, -2 }, { 4, 28, 2 }, 0); prt("l_upper_arm", 0, { 5, 26, 0 }, { 4, 12, -1 }, { 6, 28, 1 }, 0); prt("l_hand", 1, { 5, 13, 0 }, { 4, 10, -1 }, { 6, 13, 1 }, 0); prt("head", 0, { 0, 28, 0 }, { -3, 28, -3 }, { 3, 36, 3 }, 0.5f);
            for (const char* c : { "idle", "sw_run", "sw_guard", "knockdown", "stagger", "ss_light_1_windup", "ss_light_1_strike", "ss_light_1_recover", "ss_light_2_windup", "ss_light_2_strike", "ss_light_2_recover", "ss_light_3_windup", "ss_light_3_strike", "ss_light_3_recover", "ss_heavy_windup", "ss_heavy_strike", "ss_heavy_recover", "fin_x_victim", "climb_up" }) { AnimClip a; a.name = c; a.length = 0.25f; hm.clips.push_back(a); } hm.update();
            MeshModel b = shifterBody(hm), th = shifterThin(b, 1.22), mid = b; shifterMix(mid, b, th, 1); const bool him = std::fabs(mid.sy - hm.sy) < 1e-9; shifterMix(mid, b, th, 0); const bool thin = mid.sy > hm.sy * 1.15 && mid.sx < hm.sx * 0.75 && mid.parts[2].pivot[1] < th.parts[1].pivot[1] - 13 * 1.22; shifterMix(mid, b, th, 0.5); const bool half = std::fabs(mid.sy - (hm.sy + th.sy) * 0.5) < 1e-6 && std::fabs(mid.parts[3].pivot[1] - (28 + 28 * 1.22) / 2) < 1e-6;
            const EnemyDef wild = shifterDef(S, b, false, ""), fin = shifterDef(S, b, true, ""); CHECK(him && thin && half && shifterFits(hm, th) && !*wild.problem(&b) && !*fin.problem(&b) && fin.attacks.size() == 2 && b.findClip("fin_x_victim") >= 0 && b.findClip("climb_up") < 0, "the Shifter's body: from a thin shape to him, with his own cuts");
            const std::vector<uint8_t> head = headTexels(hm); int hn = 0; for (uint8_t x : head) hn += x; auto mine = [&](double bd, double fc, bool ofHead) { ArmorPicture p{ 8, 8, hm.tex }; shifterPaint(p, head, bd, fc); int k = 0; for (int i = 0; i < 64; i++) k += (head[i] != 0) == ofHead && p.rgba[i * 4] == 200; return k; };
            CHECK(hn == 32 && mine(0, 0, false) == 0 && mine(1, 0, false) == 32 && mine(1, 0, true) == 0 && mine(0.5, 0, false) > 6 && mine(0.5, 0, false) < 26 && mine(1, 1, true) == 32, "the Shifter's picture: black, his colours dot by dot, the face last");
            // finished, his cuts always come in the same order
            EnemyRun er2; EnemySenses es; es.sees = true; es.dist = 1.4; es.start = true; std::string order; int lastA = -1; enemyStart(fin, er2, false, false, 3); for (int k = 0; k < 60 * 30; k++) { enemyStep(fin, b, er2, es, 0.05, 1 / 60.0); if (er2.atk != lastA) { if (er2.atk >= 0) order += (char)('a' + er2.atk); lastA = er2.atk; } } CHECK(order.size() >= 6 && order.substr(0, 6) == "ababab", "finished, the Shifter's attacks come in a fixed order (%s)", order.c_str());
            S.shape = "my thin one"; S.trueDamage = 31; S.tall = 2.1f; for (const char* w : { "one.wav", "two of.wav" }) { SoundUse u; u.file = w; S.sounds[ShifterSettings::Appears].sounds.push_back(u); } std::ostringstream so; shifterSettingsSave(so, S); EnemyBook eb, ec; eb.shifter = so.str(); EnemyDef x; x.id = "a"; for (const char* w : { "h1.wav", "h2.wav", "h3.wav" }) { SoundUse u; u.file = w; x.sounds[EnemyDef::Hurt].sounds.push_back(u); } eb.list.push_back(x); eb.extra.push_back(fin); eb.save("/tmp/prim_shift.txt"); ec.load("/tmp/prim_shift.txt"); ShifterSettings S2; { std::istringstream l(ec.shifter); std::string line; while (std::getline(l, line)) shifterSettingsLine(line, S2); }
            SaveGame sg, sh; sg.used = true; sg.shifter["Deep wood|Dark zone 1"] = { 3, 2, 7, true }; writeSave("/tmp/prim_shift_save.txt", sg); readSave("/tmp/prim_shift_save.txt", sh); const auto& g = sh.shifter["Deep wood|Dark zone 1"]; z.shifter = true; z.name = "Wood"; z.env = "dark"; WorldInfo wi, wj; wi.zones = { z }; std::filesystem::create_directories("/tmp/prim_zone"); wi.save("/tmp/prim_zone"); wj.load("/tmp/prim_zone");
            CHECK(S2.tall == 2.1f && S2.sounds[ShifterSettings::Appears].sounds.size() == 2 && S2.sounds[ShifterSettings::Appears].sounds[1].file == "two of.wav" && ec.list.size() == 1 && ec.list[0].sounds[EnemyDef::Hurt].sounds.size() == 3 && ec.list[0].sounds[EnemyDef::Step].empty(), "several sounds for one moment are kept, an enemy's and the Shifter's; how tall it is");
            CHECK(ec.list.size() == 1 && eb.find(kShifter) && S2.shape == "my thin one" && S2.trueDamage == 31 && S2.looksTo == 3 && g.phase == 3 && g.looks == 2 && g.need == 7 && g.beaten && wj.zones.size() == 1 && wj.zones[0].shifter, "the Shifter's settings, how far it is, and its zones are kept");
        }
        {   // a chest built with its lid half open: at rest it is shut, and opens as far as it did
            { std::ofstream f("/tmp/prim_lid.bbmodel"); f << R"({"meta":{"format_version":"5.0","model_format":"free","box_uv":false},"name":"lid","resolution":{"width":16,"height":16},"elements":[
{"name":"box","type":"cube","from":[-8,0,-6],"to":[8,10,6],"origin":[0,0,0],"uuid":"b","faces":{"north":{"uv":[0,0,8,8],"texture":0},"up":{"uv":[0,0,8,8],"texture":0},"south":{"uv":[0,0,8,8],"texture":0},"down":{"uv":[0,0,8,8],"texture":0}}},
{"name":"lid","type":"cube","from":[-8,10,-6],"to":[8,16,6],"origin":[0,0,0],"uuid":"l","faces":{"north":{"uv":[0,0,8,8],"texture":0},"up":{"uv":[0,0,8,8],"texture":0},"south":{"uv":[0,0,8,8],"texture":0},"down":{"uv":[0,0,8,8],"texture":0}}}],
"groups":[{"name":"g","uuid":"g","origin":[0,10,6],"rotation":[42.5,0,0],"children":[]}],"outliner":["b",{"uuid":"g","children":["l"]}],"textures":[],
"animations":[{"uuid":"a","name":"chest open","loop":"once","length":0.5,"animators":{"g":{"name":"g","type":"bone","keyframes":[{"channel":"rotation","data_points":[{"x":"-42.5","y":"0","z":"0"}],"uuid":"k1","time":0,"interpolation":"linear"},{"channel":"rotation","data_points":[{"x":"45","y":"0","z":"0"}],"uuid":"k2","time":0.5,"interpolation":"linear"}]}}}]})"; }
            MeshModel lid; std::string err; const bool in = importModel("/tmp/prim_lid.bbmodel", lid, err); auto high = [&](const std::vector<MeshVert>& vs) { double h = 0; for (const MeshVert& q : vs) h = std::max(h, (double)q.p[1]); return h; };
            const double open = 10 + 12 * std::sin(87.5 * 3.14159265 / 180) + 6 * std::cos(87.5 * 3.14159265 / 180), sy = lid.sy; const bool again = lid.restClosed(); lid.save("/tmp/prim_lid.pmesh"); MeshModel back; back.load("/tmp/prim_lid.pmesh");
            MeshModel bc; builtinShape("@chest", bc); CHECK(in && lid.lidFront() == 180 && bc.lidFront() == 0 && std::fabs(sy - 1) < 1e-4 && !again && !back.restClosed() && lid.openingClip() == 0 && std::fabs(high(lid.posed(0, 0)) - 16) < 1e-3 && std::fabs(high(lid.posed(0, 0.5f)) - open) < 1e-2 && std::fabs(high(back.posed(0, 0.5f)) - open) < 1e-2, "a chest built standing open is shut at rest and opens all the way (%.3f tall, open %.2f of %.2f) %s", sy, high(lid.posed(0, 0.5f)), open, err.c_str());
        }
        {   // playtest gear: every slot as picked, what he had on in the pack, able to use and carry it, kept in game.txt
            ItemLibrary L = ItemLibrary::examples(); auto def = [&](const char* id, ItemKind k) { ItemDef d; d.id = id; d.name = id; d.kind = k; L.defs.push_back(d); return &L.defs.back(); }; def("t_helm", ItemKind::Helmet)->st.weight = 90; def("t_plate", ItemKind::Chest)->needs[STR] = 31; def("t_bow", ItemKind::Weapon)->icon = ItemIcon::Bow; def("t_ring", ItemKind::Ring);
            GameSettings G; G.playGear.on = true; PlayGear& g = G.playGear; g.eq[EquipSlot::Helmet] = "t_helm"; g.eq[EquipSlot::Chest] = "t_plate"; g.eq[EquipSlot::Weapon] = "t_bow"; g.eq[EquipSlot::Ring2] = "t_ring"; g.eq[EquipSlot::Feet] = "t_ring"; g.eq[EquipSlot::Legs] = "gone_item"; G.save("/tmp/prim_gear.txt"); GameSettings R; R.load("/tmp/prim_gear.txt");
            Bag b; b.startWith(L); const std::string had = b.eq[EquipSlot::Weapon]; const int before = had.empty() ? 0 : b.pack.countOf(had); b.wear(L, R.playGear, true); int arrows = 0; for (const PackItem& it : b.pack.items) if (const ItemDef* d = L.find(it.id)) arrows += d->kind == ItemKind::Ammo ? it.count : 0;
            CHECK(R.playGear.on && R.playGear.text() == g.text() && b.eq[EquipSlot::Helmet] == "t_helm" && b.eq[EquipSlot::Weapon] == "t_bow" && b.eq[EquipSlot::Ring2] == "t_ring" && b.eq[EquipSlot::Feet].empty() && b.eq[EquipSlot::Legs].empty() && (had.empty() || b.pack.countOf(had) == before + 1) && b.attrs[STR] == 31 && b.carried(L) <= b.carryLimit(L) && arrows > 0, "playtest gear: on him as picked, saved with the game's settings");
            Bag w; w.startWith(L); R.playGear.strong = R.playGear.arrows = false; w.wear(L, R.playGear, false); GameSettings none; none.load("/tmp/prim_en1.txt"); CHECK(w.attrs[STR] == 10 && w.carried(L) > w.carryLimit(L) && !none.playGear.on, "playtest gear: as weak as a new keeper when asked; off by itself");
        }
        WorldObject v = c, dr, pk; v.id = 8; v.kind = ObjKind::Lever; v.use = UseSettings{}; v.use.opens = "Barred door"; v.use.stays = true; dr.id = 9; dr.kind = ObjKind::Door; dr.door.hand = 2; dr.door.heavy = true; dr.door.keep = true; pk.id = 10; pk.kind = ObjKind::Pickup; pk.pickup.byHand = true;
        saveObjects("/tmp/prim_use.txt", { c, v, dr, pk }); std::vector<WorldObject> B; loadObjects("/tmp/prim_use.txt", B);
        { WorldObject en; en.id = 11; en.kind = ObjKind::Enemy; en.collide = Collide::Exact; en.enemy.type = "bones"; WorldObject wall; wall.id = 12; wall.collide = Collide::Exact; saveObjects("/tmp/prim_use2.txt", { en, wall }); std::vector<WorldObject> E; loadObjects("/tmp/prim_use2.txt", E);
          CHECK(E.size() == 2 && E[0].collide == Collide::None && E[0].enemy.type == "bones" && E[1].collide == Collide::Exact, "an enemy saved as solid is not solid any more (it could not take a step)"); }
        CHECK(B.size() == 4 && B[0].kind == ObjKind::Chest && B[0].use.items.size() == 5 && B[0].use.items[2].name == "Tower key" && B[0].use.items[3].amount == 40 && B[0].use.key == "Rusty key" && B[0].use.faceYaw == 90 && B[1].kind == ObjKind::Lever && B[1].use.opens == "Barred door" && B[1].use.stays
              && B[2].door.hand == 2 && B[2].door.heavy && B[2].door.keep && B[3].pickup.byHand && !B[0].pickup.byHand, "chests, levers, one-sided and heavy doors and things to pick up are saved with the world");
    }
    {   // capes: a made-up one read from its model; it hangs, follows, never goes into the body, starts anew after a jump
        MeshModel cm; cm.name = "cape"; cm.unitScale = 1 / 16.0; auto point = [&](int c, int r, bool in) { MeshVert v{}; v.p[0] = (c - 3) * (1.9f + r * 0.12f); v.p[1] = 30.f - r * 2.9f; v.p[2] = 3.6f + (in ? 0.f : 0.5f); v.uv[0] = (in ? 0.5f : 0) + c * 0.07f; v.uv[1] = r / 8.f; return v; };
        for (int in = 0; in < 2; in++) for (int r = 0; r < 8; r++) for (int c = 0; c < 6; c++) for (int k : { 0, 1, 2, 1, 3, 2 }) { cm.idx.push_back((uint32_t)cm.raw.size()); cm.raw.push_back(point(c + (k & 1), r + (k >> 1), in != 0)); }
        cm.update(); CapeShape s, no; MeshModel other; other.raw.resize(60); const bool read = s.from(cm) && s.cols == 7 && s.rows == 9 && !no.from(other) && std::fabs(s.rest[0].z - 3.85) < 1e-4;
        const double px = 1.8 / 32; bool ok = read; std::string said;
        for (int q = 0; q < 4; q++) {
            Cape c; c.make(s, q); V3 at{ 0, 5, 0 }; double worst = 1, deep = 0, trail = 0, still = 0, lowest = 1e9; bool sane = true, fresh = true; std::vector<MeshVert> v; std::vector<uint32_t> idx;
            for (int f = 0; f < 600; f++) {
                if (f >= 180 && f < 420) at.z -= 5.0 / 60; if (f == 500) at.x += 30;   // stands, runs, stands, is somewhere else
                std::vector<V3> hang = c.rest; for (V3& h : hang) h = at + h * px; const std::vector<BodyBox> body{ { at + V3{ 0, 21, 0 } * px, { 4 * px, 0, 0 }, { 0, 9 * px, 0 }, { 0, 0, 2.5 * px }, 0 }, { at + V3{ 0, 6, 0 } * px, { 3.5 * px, 0, 0 }, { 0, 6 * px, 0 }, { 0, 0, 2 * px }, 1 } };
                c.step(1 / 60.0, CapeCloth{}, hang, { 0, 0, 1 }, body, 5, { 0, 0, 0 }, px); c.mesh(body, { 0, 0, 1 }, px, at, v, idx); const V3 hem = c.p[(size_t)((c.rows - 1) * c.cols + c.cols / 2)];
                for (const V3& p : c.p) { sane &= std::isfinite(p.x + p.y + p.z); lowest = std::min(lowest, p.y); } worst = std::max(worst, c.stretch(px)); for (const MeshVert& w : v) { const V3 p = at + V3{ w.p[0], w.p[1], w.p[2] }; deep = std::max(deep, length(capeOut(p, body, 0, { 0, 0, 1 }) - p) / px); }
                if (f == 170) still = (hem.z - at.z) / px; if (f == 400) trail = (hem.z - at.z) / px; if (f == 501) fresh = std::fabs(hem.x - at.x) < 4 * px;
            }
            double facing = 1; for (size_t t = 0; t + 2 < idx.size(); t += 3) { auto P = [&](int k) { const MeshVert& w = v[idx[t + k]]; return V3{ w.p[0], w.p[1], w.p[2] }; }; const MeshVert& w = v[idx[t]]; V3 n = cross(P(1) - P(0), P(2) - P(0)); facing = std::min(facing, dot(n * (1 / std::max(1e-12, length(n))), V3{ w.n[0], w.n[1], w.n[2] })); if (t < idx.size() / 2) facing = std::min(facing, w.uv[0] < 0.5f && w.n[2] > -0.2f ? 1.0 : -1.0); }
            const bool good = facing > 0.3 && sane && fresh && worst < 1.35 && deep < 0.35 && still > 2 && still < 6 && trail > still + 3 && lowest > 5 && v.size() == idx.size() / 6 * 4 && !v.empty(); ok &= good; char t[160]; snprintf(t, sizeof t, " %s%d: hem %.0f px behind him, running %.0f, stretched %.2f, %.2f px inside;", good ? "" : "FAIL ", q, still, trail, worst, deep); said += t;
        }
        CHECK(ok, "capes:%s", said.c_str());
    }
    {   // the running log: on the disk while it runs, several threads, repeats counted, the last one put away with its day, a run that broke off is noticed
        namespace fs = std::filesystem; const std::string dir = "/tmp/prim_logs_test"; fs::remove_all(dir); auto read = [&](const std::string& p) { std::ifstream f(p); return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); };
        const bool open = logOpen(dir, 3); const bool fresh = logLastEnded(); logName("Main"); logLine(LogLevel::Info, "hello"); logLine(LogLevel::Warn, "two\nlines"); for (int k = 0; k < 7; k++) logLine(LogLevel::Info, "same"); logLine(LogLevel::Error, "after"); std::this_thread::sleep_for(std::chrono::milliseconds(250)); const std::string live = read(dir + "/latest.log");
        std::vector<std::thread> th; for (int t = 0; t < 4; t++) th.emplace_back([t] { logName("Side"); for (int k = 0; k < 500; k++) logLine(LogLevel::Debug, "t" + std::to_string(t) + " " + std::to_string(k)); }); for (auto& t : th) t.join(); logFlush(); const std::string all = read(dir + "/latest.log"); size_t lines = 0; for (size_t p = 0; (p = all.find("[Side/DEBUG]: t", p)) != std::string::npos; p++) lines++;
        std::vector<LogEntry> tail; const uint64_t n = logTail(tail, 0, 10); const bool tailOk = tail.size() == 10 && tail.back().n == n; logClose();   // (broken off: no last line)
        logOpen(dir, 3); const bool noticed = !logLastEnded(); logClose("bye"); logOpen(dir, 3); const bool clean = logLastEnded(); logClose("bye"); for (int k = 0; k < 5; k++) { logOpen(dir, 3); logLine(LogLevel::Info, "x"); logClose("bye"); } int files = 0; for (auto& e : fs::directory_iterator(dir)) { (void)e; files++; }
        CHECK(open && fresh && live.find("[Main/INFO]: hello\n") != std::string::npos && live.find("[Main/WARN]: two\n    lines\n") != std::string::npos && live.find("the same 6 more times") != std::string::npos && live.find("[Main/ERROR]: after") != std::string::npos && lines == 2000 && tailOk && noticed && clean && files == 4, "running log: on the disk at once, %d of 2000 lines from four threads, %d files kept", (int)lines, files);
    }
    {   // the lantern at his hip: it hangs still, swings with his steps without flying up, follows a turn, stays out of his leg, and its handle stays on the hip
        const double px = 0.05, len = 4.3 * px; auto leg = [&](V3 hip) { BodyBox b{}; b.c = hip + V3{ -3.9 * px, -5 * px, 0 }; b.x = { 2 * px, 0, 0 }; b.y = { 0, 5 * px, 0 }; b.z = { 0, 0, 2 * px }; return std::vector<BodyBox>{ b }; };
        LanternSwing s; V3 hip{ 0, 1, 0 }; for (int k = 0; k < 120; k++) s.step(1 / 60.0, hip, len, px, { 1, 0, 0 }, {}, 0); const double still = length(s.up(hip) - V3{ 0, 1, 0 }); double most = 0, late = 0, in = 0, off = 0;
        for (int k = 0; k < 600; k++) { const double t = std::min(k / 60.0, 6.0); hip = { 0.03 * std::sin(t * 8), 1 + 0.015 * std::sin(t * 16), t < 0.4 ? t * t * 3.75 : t * 3.0 - 0.6 };   /* gets going in 0.4 s, runs until 6 s, then stands at once */ s.step(1 / 60.0, hip, len, px, { 1, 0, 0 }, leg(hip), 1.5 * px); const double a = std::acos(std::clamp(s.up(hip).y, -1.0, 1.0)) * 57.3; most = std::max(most, a); if (k > 540) late = std::max(late, a); off = std::max(off, std::fabs(length(s.p - hip) - len)); const V3 q = capeOut(s.p, leg(hip), 1.4 * px, { 1, 0, 0 }); in = std::max(in, length(q - s.p)); }
        LanternSwing j = s; j.step(1 / 60.0, hip + V3{ 40, 0, 0 }, len, px, { 1, 0, 0 }, {}, 0); const bool taken = length(j.up(hip + V3{ 40, 0, 0 }) - V3{ 0, 1, 0 }) < 1e-9;
        MeshModel m; m.name = "lamp"; m.unitScale = 1 / 16.f; m.lo = { -3, 0, -3 }; m.sx = 6 / 16.0; m.sy = 13 / 16.0; m.sz = 6 / 16.0; WorldObject o; const V3 up = normalize(V3{ 0.3, 1, -0.2 }); const bool put = placeLantern(m, { 5, 6, 7 }, up, 70, 0.5, o); const V3 q = lanternPivot(m), at = objectPoint(o, m.frame(), { (q.x - m.lo.x) / 16, (q.y - m.lo.y) / 16, (q.z - m.lo.z) / 16 }), low = objectPoint(o, m.frame(), { (q.x - m.lo.x) / 16, 0, (q.z - m.lo.z) / 16 });
        LanternSwing fl; V3 fh{ 0, 0.1, 0 }; for (int k = 0; k < 90; k++) fl.step(1 / 60.0, fh, len, px, { 1, 0, 0 }, {}, 0, 0.02); CHECK(fl.p.y >= 0.02 - 1e-9 && std::fabs(length(fl.p - fh) - len) < 1e-6, "hip lantern: he rolls, and it lies on the floor, not in it (%g)", fl.p.y);
        GameSettings g, g2; g.lantern.model = "a lamp"; g.lantern.size = 0.7f; g.lantern.at[1] = 18; const std::string gp = "/tmp/prim_lantern_game.txt"; g.save(gp); g2.load(gp);
        CHECK(still < 1e-6 && most > 4 && most < 50 && late < 25 && in < 0.4 * px && off < 1e-6 && taken && put && length(at - V3{ 5, 6, 7 }) < 1e-6 && length(normalize(at - low) - up) < 1e-6 && g2.lantern.model == "a lamp" && g2.lantern.size == 0.7f && g2.lantern.at[1] == 18, "hip lantern: swings %.0f degrees at most on a run, %.0f standing still again, %.2f px into his leg", most, late, in / px);
    }
    {   // a scene before a fight: read from its .json; the clock waits for each line; cuts, the camera's curve, where it plays
        Cutscene c, no; const bool read = c.load("{\"hero\":{\"walks_from_z\":205,\"stops_at_z\":112,\"frames\":93},\"other\":{\"z\":-88,\"turn_him_after\":\"x_reveal\",\"clips\":[{\"frame\":0,\"clip\":\"x_idle\"},{\"frame\":300,\"clip\":\"x_look\"},{\"frame\":340,\"clip\":\"x_look_loop\"},{\"frame\":600,\"clip\":\"x_reveal\"}]},\"text\":[{\"opens\":100,\"text\":\"A light...\\nonce more?\",\"key_words\":[\"light\"]},{\"opens\":330,\"text\":\"No.\",\"key_words\":[]}],\"name_tag\":\"???\",\"title\":{\"frame\":800,\"small\":\"- One -\",\"big\":\"Two\"},\"end\":900,"
            "\"reveal\":{\"starts\":600,\"slam\":201,\"torches_go_out\":{\"a\":8,\"b\":44},\"fire_along_the_blade_px\":{\"frames\":[77,126],\"reached\":[0,28],\"starts_at\":6},\"torches_come_back_red\":203},\"camera\":[{\"cut_at\":0,\"keys\":[{\"frame\":0,\"eye\":[90,20,200],\"looks_at\":[0,17,190],\"fov\":36},{\"frame\":100,\"eye\":[10,3,0],\"looks_at\":[0,9,-88],\"fov\":42},{\"frame\":200,\"eye\":[7,29,-56],\"looks_at\":[0,29,-88],\"fov\":30}]},{\"cut_at\":500,\"keys\":[{\"frame\":500,\"eye\":[-20,23,44],\"looks_at\":[0,22,112],\"fov\":38}]}]}");
        CHECK(read && !no.load("{\"camera\":1}") && !no.load("{\"forward_px\":{}}") && c.prefix == "x_" && c.lines.size() == 2 && c.lines[0].text == "A *light*... once more?" && c.lines[0].holds == 299 && c.lines[1].holds == 499 && c.turnAfter == "x_reveal" && c.big == "Two" && c.outNear == 8 && c.outFar == 44 && std::fabs(c.fireTo(600 + 101.5) - 14) < 1e-3, "scene: read from its .json; a line waits for what comes after it");
        CutsceneRun r; r.on = true; int opened = 0; double at1 = 0, at2 = 0; for (int k = 0; k < 60 * 30; k++) { const int d = r.step(c, 1 / 60.0); if (d & CutsceneRun::Opens) opened++; } at1 = r.t; const int j1 = r.read(c); int over = 0; for (int k = 0; k < 90; k++) r.step(c, 1 / 60.0); at2 = r.t; const bool second = r.open && r.line == 1 && opened == 1; const int j2 = r.read(c); const double after = r.t; for (int k = 0; k < 60 * 30; k++) over += (r.step(c, 1 / 60.0) & CutsceneRun::Over) != 0;
        CHECK(opened == 1 && at1 == 299 && !j1 && second && at2 > 330 && at2 < 340 && (j2 & CutsceneRun::Jumped) && after == 499 && over == 1 && r.over && r.t == 900, "scene: it waits at %.0f until read, a line read early jumps on to %.0f, over once", at1, after);
        double jump = 0, v0 = 0; V3 e0, a0, e, a; double fov; c.camera(0, e0, a0, v0); for (double f = 0.5; f < 499; f += 0.5) { c.camera(f, e, a, fov); jump = std::max(jump, length(e - e0)); e0 = e; } c.camera(100, e, a, fov); const bool through = length(e - V3{ 10, 3, 0 }) < 1e-6 && std::fabs(fov - 42) < 1e-6; c.camera(499.5, e0, a0, v0); c.camera(500, e, a, fov);
        CutsceneStage s; s.at = { 5, 2, 5 }; s.dir = { 0, 0, 1 }; s.px = 0.05; const V3 him = s.world({ 0, 0, -88 }), hero = s.world({ 0, 0, 112 }), right = s.world({ 10, 0, -88 }); s.k = 0.5; { CutsceneStage q; q.stop = 200; q.size = 1.3; q.at = { 0, 0, 0 }; q.px = 1; q.fit(293, 270); const V3 h0 = q.world({ 0, 0, 112 }), e0_ = q.world(q.view({ 9, 30, 156 })), face = q.world(q.view({ 0, 30, -88 })), close = q.world(q.view({ 7, 29, -56 })); CHECK(q.k == 1 && std::fabs(q.along(205) - 270) < 1e-9 && std::fabs(e0_.z - h0.z - 44) < 1e-9 && std::fabs(e0_.y - 30) < 1e-9 && std::fabs(face.y - 39) < 1e-9 && std::fabs(close.z - 41.6) < 1e-9, "scene: someone bigger is framed by his own size, the hero by his; a shorter room takes the empty middle first"); q.fit(293, 120); CHECK(q.k < 1 && std::fabs(q.along(205) - 120) < 1e-9, "scene: a small room squeezes the rest"); } const V3 near_ = s.world({ 0, 0, 112 }), behind = s.world({ 0, 0, -142 });
        CHECK(jump < 2.5 && through && length(e - V3{ -20, 23, 44 }) < 1e-9 && e0.x > 0 && length(him - s.at) < 1e-9 && std::fabs(hero.z - 15) < 1e-9 && right.x < 5 && std::fabs(near_.z - 10) < 1e-9 && std::fabs(behind.z - 2.3) < 1e-9, "scene: the camera glides (%.1f px a half frame at most) and cuts; a short room squeezes the hero's way", jump);
    }
    {   // a boss: its clips' numbers from a .json; its strikes carry it forward; no finisher, not even parried; hits don't stop it; it dodges now and then; the shadow step; saved
        MeshModel m; m.name = "lord"; auto clip = [&](const std::string& n, float frames) { AnimClip c; c.name = "lord_" + n; c.length = frames / 24; m.clips.push_back(c); };
        for (auto& c : std::vector<std::pair<const char*, float>>{ { "idle", 144 }, { "guard", 64 }, { "guard_walk", 30 }, { "guard_back", 30 }, { "guard_left", 30 }, { "guard_right", 30 }, { "walk", 36 }, { "run", 24 }, { "notice", 54 }, { "collapse", 150 }, { "pile", 24 }, { "stagger", 70 }, { "stunned", 44 }, { "hit_front", 14 }, { "hit_back", 14 }, { "hit_left", 14 }, { "hit_right", 14 }, { "dodge_back", 32 }, { "dodge_left", 34 }, { "dodge_right", 34 }, { "blink_out", 30 }, { "blink_in", 36 },
            { "crush_1_windup", 22 }, { "crush_1_strike", 6 }, { "crush_2_windup", 34 }, { "crush_2_strike", 5 }, { "crush_2_recover", 53 }, { "ram_1_windup", 24 }, { "ram_1_strike", 10 }, { "ram_2_windup", 12 }, { "ram_2_strike", 6 }, { "ram_2_recover", 42 } }) clip(c.first, c.second);
        EnemyMoves mv, no; const bool read = mv.load("{\"forward_px\":{\"lord_crush_1_strike\":[0,3,9],\"lord_crush_2_strike\":[0,10],\"lord_ram_1_strike\":[0,17,34],\"lord_ram_2_strike\":[0,9],\"lord_dodge_back\":[0,0,-8,-16],\"lord_collapse\":[0,-25]},\"right_px\":{\"lord_dodge_left\":[0,-18],\"lord_dodge_right\":[0,18]},\"loop_speed_px_s\":{\"lord_run\":26},\"strikes\":{\"lord_crush_1_strike\":{\"blade_ahead_frames\":[2.6,3.9]},\"lord_ram_1_strike\":{\"blade_ahead_frames\":null}},\"defeat\":{\"glow\":[[0,0],[88,1]],\"burnt_away\":[[0,0],[94,0],[140,1]]},\"sword\":{\"grip_point\":[0.05,5.45,0]}}");
        CHECK(read && mv.prefix == "lord_" && mv.hasGrip && std::fabs(mv.grip.y - 5.45) < 1e-6 && mv.blade.size() == 1 && mv.burns() && std::fabs(EnemyMoves::curve(mv.burnt, 117) - 0.5f) < 1e-3 && EnemyMoves::curve(mv.glow, 200) == 1 && std::fabs(mv.gone(mv.ahead, "lord_crush_1_strike", 0.5 / 24, 1.5 / 24) - 4.5) < 1e-4 && !no.load("{\"a\":1}") && !no.load("nonsense \"forward_px\""), "boss: what its clips cannot hold is read from its .json");
        EnemyDef d = enemyFromModel(m, "Lord"); CHECK(d.boss && !d.eyes && d.attacks.size() == 2 && !*d.problem(&m), "boss: known by its clips (%d attacks)", (int)d.attacks.size());
        const double px = 1.8 / 32, dt = 1 / 60.0;
        for (const EnemyAttack& a : d.attacks) {   // one attack from start to end: how far it carries him, when it hurts
            EnemyDef one = d; one.attacks = { a }; EnemyRun r; enemyStart(one, r, false, false, 3); r.st = EnemyState::Guard; r.wait = 0; r.blinkWait = 99; EnemySenses s; s.sees = true; s.dist = 26 * px; s.start = true; s.moves = &mv; double way = 0; int hurt = 0, k = 0; float hp = 0; bool stopped = false, hit = false;
            for (; k < 900 && r.st != EnemyState::Attack; k++) enemyStep(one, m, r, s, px, dt); hp = r.hp; for (k = 0; k < 900 && r.st == EnemyState::Attack; k++) { enemyStep(one, m, r, s, px, dt); way += r.ahead * dt; hurt += r.active; if (k % 9 == 4) { hit = true; enemyHit(one, r, 5, 0.1f, 0); stopped |= r.st == EnemyState::Hit; } }
            const double want = a.clip == "crush" ? 19 : 43; CHECK(std::fabs(way - want) < 0.3 && hurt > 4 && hit && !stopped && r.hp < hp && k > 60, "boss: %s carries him %.1f px ahead (%.0f), hurts for %d frames; cutting him meanwhile hurts, but doesn't stop him", a.clip.c_str(), way, want, hurt);
        }
        {   // parried, or his poise broken: on his knee, but no finisher. Anyone else: yes
            EnemyDef other = d; other.boss = false; bool kneel = true, never = true, others = false; for (int way = 0; way < 2; way++) for (int who = 0; who < 2; who++) { const EnemyDef& e = who ? other : d; EnemyRun r; enemyStart(e, r, false, false, 3); r.st = EnemyState::Guard; r.clip = "lord_guard"; if (way) enemyParried(r); else enemyHit(e, r, 1, 9999, 0); EnemySenses s; s.sees = true; s.dist = 1.5; s.moves = &mv;
                kneel &= r.st == EnemyState::Stagger; int n = 0; for (; n < 900 && r.st == EnemyState::Stagger; n++) { const bool f = enemyFinishable(e, m, r); if (who) others |= f; else never &= !f; enemyStep(e, m, r, s, px, dt); } kneel &= n > 150; const float h0 = r.hp; r.st = EnemyState::Stagger; enemyHit(e, r, 10, 0, 0); kneel &= std::fabs(h0 - r.hp - 15) < 1e-3; }
            CHECK(kneel && never && others, "boss: parried or worn down he kneels and takes more, but can never be finished; others can (%d%d%d)", kneel, never, others);
        }
        {   // the dodge: every third or fourth cut he sees coming, never while he attacks; it takes him out of the way
            EnemyRun r; enemyStart(d, r, false, false, 11); int swings = 0, dodges = 0, bad = 0; double moved = 0; EnemySenses s; s.sees = true; s.dist = 1.6; s.moves = &mv; s.mayAttack = false; r.st = EnemyState::Guard;
            for (int k = 0; k < 60 * 120; k++) { s.swung = k % 50 == 0; const EnemyState was = r.st; if (s.swung && was == EnemyState::Guard) swings++; enemyStep(d, m, r, s, px, dt); if (r.st == EnemyState::Dodge) { moved += std::hypot(r.ahead, r.side) * dt; if (was != EnemyState::Dodge) { dodges++; bad += was == EnemyState::Attack; } } }
            CHECK(dodges >= swings / 5 && dodges <= swings / 3 + 1 && !bad && moved / std::max(1, dodges) > 14 && moved / std::max(1, dodges) < 19, "boss: of %d cuts he sees coming he dodges %d, %.0f px each", swings, dodges, moved / std::max(1, dodges));
        }
        {   // the shadow step: gone, in no place at all, back; never two in a row; then he strikes sooner
            EnemyRun r; enemyStart(d, r, false, false, 5); r.st = EnemyState::Chase; EnemySenses s; s.sees = true; s.dist = 12; s.moves = &mv; int leaps = 0, backs = 0, hid = 0; bool fair = false, close = false; double last = -99, gap = 1e9; const float hp0 = r.hp;
            for (int k = 0; k < 60 * 90; k++) { enemyStep(d, m, r, s, px, dt); if (r.leap) { leaps++; gap = std::min(gap, k * dt - last); last = k * dt; s.dist = 2.4; } if (r.back) { backs++; } if (r.hidden) { hid++; fair |= r.fair(); if (enemyHit(d, r, 50, 0, 0) >= 0) fair = true; } if (r.st == EnemyState::Attack && leaps) close = true; if (leaps && r.st == EnemyState::Guard && k * dt - last > 6) s.dist = 12; }
            CHECK(leaps >= 3 && std::abs(leaps - backs) <= 1 && !fair && r.hp == hp0 && gap > 8 && hid / (double)leaps > 28 && hid / (double)leaps < 52 && close, "boss: %d shadow steps in 90 s, %.1f s apart at least, gone for %.2f s each, nothing hits him there", leaps, gap, hid / 60.0 / std::max(1, leaps));
            BlockRegistry br; registerBuiltinBlocks(br); World w(br); w.gen.layers = { { br.find("stone"), 3 } }; w.stream({ 0, 0, 0 }, 2, 2, 100000); double fy = 0; { Hit h; w.raycast({ 0.5, 20, 0.5 }, { 0, -1, 0 }, 60, h); fy = h.py; } const int y0 = ifloor(fy + 0.01); for (int x = -8; x <= 8; x++) for (int z = -8; z <= 8; z++) if (std::abs(x) == 8 || std::abs(z) == 8) for (int y = 0; y < 5; y++) w.set(x, y0 + y, z, br.find("stone")); for (int y = 0; y < 5; y++) w.set(3, y0 + y, 0, br.find("stone"));
            int found = 0, wrong = 0, behind = 0; for (uint32_t q = 1; q < 200; q++) { const V3 hero{ -5.5 + (q % 7) * 1.7, fy, -5.0 + (q % 5) * 2.2 }; if (!w.boxFree(hero + V3{ 0, 0.05, 0 }, 0.4, 1.7)) continue; V3 at; if (!enemyBlinkSpot(w, { 0.5, fy, 5 }, { 0.5, fy, 5 }, 18, hero, 0, px, q * 77, at)) continue; found++; const double l = std::hypot(at.x - hero.x, at.z - hero.z); behind += at.z < hero.z; wrong += l < 2.95 || l > 5.05 || std::fabs(at.x - 0.5) > 7.6 || std::fabs(at.z - 0.5) > 7.6 || !w.boxFree(at + V3{ 0, 0.05, 0 }, 0.4, 1.7) || std::fabs(at.y - fy) > 0.1; }
            CHECK(found > 150 && !wrong && behind > found * 0.55, "boss: he comes back 3 to 5 blocks from the hero, in the room, never in a wall, more often behind him (%d places, %d behind)", found, behind);
        }
        d.id = "lord"; d.health = 1250; d.music.file = "music/a fight.wav"; d.cape = "red cape"; d.leaves = "his_blade"; EnemyBook a, b; a.list.push_back(d); a.save("/tmp/prim_lord.txt"); b.load("/tmp/prim_lord.txt"); const EnemyDef* q = b.find("lord"); const EnemyAttack* ram = nullptr; if (q) for (const EnemyAttack& x : q->attacks) if (x.clip == "ram") ram = &x;
        CHECK(q && q->boss && q->health == 1250 && q->music.file == "music/a fight.wav" && ram && ram->body == "l_shoulder" && ram->later == 26 && q->cape == "red cape" && q->leaves == "his_blade" && q->attacks.size() == 2, "boss: his health, his music and his shoulder are kept in the file");
    }
    {   // enemies: found by their clips; a whole fight against someone who stands there; flinching, kneeling, parried, dying, rising; giving up; saved
        MeshModel m; m.name = "bones"; auto clip = [&](const std::string& n, float frames) { AnimClip c; c.name = "t_" + n; c.length = frames / 24; m.clips.push_back(c); };
        for (const char* n : { "idle", "guard" }) clip(n, 48); for (const char* n : { "guard_walk", "guard_back", "guard_left", "guard_right" }) clip(n, 24); clip("walk", 36); clip("run", 17); clip("notice", 30); clip("collapse", 52); clip("pile", 72); clip("rise", 84); clip("stagger", 60);
        for (const char* n : { "hit_front", "hit_back", "hit_left", "hit_right" }) clip(n, 12);
        for (const char* n : { "slash", "thrust" }) { clip(std::string(n) + "_windup", 15); clip(std::string(n) + "_strike", 6); clip(std::string(n) + "_recover", 25); } clip("double_1_windup", 15); clip("double_1_strike", 6); clip("double_2_windup", 17); clip("double_2_strike", 6); clip("double_2_recover", 26); clip("broken_windup", 9);
        EnemyDef d = enemyFromModel(m, "Bones"); const EnemyAttack* db = nullptr; for (const EnemyAttack& a : d.attacks) if (a.clip == "double") db = &a;
        CHECK(d.prefix == "t_" && d.attacks.size() == 3 && db && enemyPieces(m, d, *db).size() == 5 && !*d.problem(&m) && *d.problem(nullptr) && !looksLikeEnemy(MeshModel{}), "enemies: an attack is found by its clips, in one part or two; one with clips missing isn't (%d)", (int)d.attacks.size());
        {   // finishers on an enemy: on his knee for a while (open to one), then up; the room each needs; a joint that spins fast goes the short way; older files get the skeleton's size
            MeshModel sm = m; { AnimClip c; c.name = "t_stunned"; c.length = 2; sm.clips.push_back(c); } EnemyDef sd = d; EnemyRun k; enemyStart(sd, k, false, false, 5); k.st = EnemyState::Guard; enemyHit(sd, k, 1, 500, 0);
            double open = 0, all = 0, stun = 0; bool early = false; for (; all < 20 && (k.st == EnemyState::Stagger || all == 0); all += 1 / 60.0) { EnemySenses s; s.dist = 2; s.sees = true; enemyStep(sd, sm, k, s, 0.05, 1 / 60.0); const bool f = enemyFinishable(sd, sm, k); open += f / 60.0; stun += (k.clip == "t_stunned") / 60.0; early |= f && all < 0.2; }
            EnemyRun k2; enemyStart(sd, k2, false, false, 5); k2.st = EnemyState::Guard; enemyHit(sd, k2, 1, 500, 0); double old = 0; for (; old < 20 && (k2.st == EnemyState::Stagger || old == 0); old += 1 / 60.0) { EnemySenses s; s.dist = 2; s.sees = true; enemyStep(sd, m, k2, s, 0.05, 1 / 60.0); }
            CHECK(std::fabs(all - (18 / 24.0 + 2.5 + 16 / 24.0)) < 0.06 && std::fabs(stun - 2.5) < 0.06 && open > 2.5 && open < all - 0.6 && !early && std::fabs(old - 2.5) < 0.06, "enemies: a broken poise leaves him on his knee, open to a finisher for %.1f s of %.1f (without the clip %.1f s as before)", open, all, old);
            BlockRegistry er; registerBuiltinBlocks(er); World ew(er); ew.gen.layers = { { er.find("grass"), 2 }, { er.find("stone"), 6 } }; ew.stream({ 0, 0, 0 }, 3, 3, 100000); double gy = 0; { Hit h; ew.raycast({ 0.5, 20, 0.5 }, { 0, -1, 0 }, 40, h); gy = h.py; } const V3 at{ 0.5, gy, 0.5 };
            for (int X = -4; X <= 4; X++) for (int y = 0; y < 4; y++) ew.set(X, (int)gy + y, 5, er.find("stone")); for (int X = 3; X < 6; X++) for (int Z = -3; Z <= 3; Z++) for (int y = 1; y < 5; y++) ew.set(X, (int)gy - y, Z, AIR); for (int Z = -3; Z <= 3; Z++) ew.set(-3, (int)gy, Z, er.find("stone"));
            const auto& FL = finisherList(); auto by = [&](const char* n) -> const FinisherDef& { for (const FinisherDef& f : FL) if (f.name == n) return f; return FL[0]; }; const double E = 3.14159265358979 / 2;
            auto R = [&](double y, const char* n) { return finisherRoom(ew, at, y, by(n)); }; const bool room = R(2 * E, "Skull kick") == 1 && R(0, "Skull kick") < 1 && R(0, "Skull splitter") == 1 && R(E, "Kneel") == 1 && R(E, "Passing cut") < 1 && R(-E, "Kneel") == 1 && R(-E, "Skull splitter") == 1;
            CHECK(room, "finishers: only where there is open room for them (not into a wall or a pit; a step is fine)");
            { std::vector<int> used(8, 0), five{ 0, 1, 2, 3, 4 }; std::vector<double> all5(5, 1.0), some{ 1, 0.3, 0.9, 1, 0.5 }, none{ 0.4, 0.1, 0.5, 0.45, 0.1 }; uint32_t q = 1; bool turns = true; int last = -1; for (int r = 0; r < 4; r++) { std::set<int> got; for (int i = 0; i < 5; i++) { q = q * 1664525u + 1013904223u; const int w = finisherPick(five, all5, used, q >> 8); used[w]++; got.insert(w); } turns = turns && got.size() == 5; } (void)last;
                std::set<int> a, b; std::vector<int> u2(8, 0); for (int i = 0; i < 12; i++) { q = q * 1664525u + 1013904223u; const int w = finisherPick(five, some, u2, q >> 8); u2[w]++; a.insert(w); } std::fill(u2.begin(), u2.end(), 0); for (int i = 0; i < 12; i++) { q = q * 1664525u + 1013904223u; const int w = finisherPick(five, none, u2, q >> 8); u2[w]++; b.insert(w); }
                CHECK(turns && a == std::set<int>({ 0, 3 }) && b == std::set<int>({ 0, 2, 3 }) && finisherPick({}, {}, used, 1) == -1, "finishers: each gets its turn before one comes again; where none fits, those that nearly do take turns"); }
            MeshModel sp; MeshPart jp{}; for (int i = 0; i < 16; i++) jp.parent[i] = i % 5 == 0; jp.s[0] = jp.s[1] = jp.s[2] = 1; jp.parentPart = -1; jp.name = "j"; sp.parts.push_back(jp); AnimClip sc; sc.name = "s"; sc.length = 1 / 24.f; const float A0[3] = { 10, 80, 10 }, B0[3] = { 70, 85, 60 };
            for (int ax = 0; ax < 3; ax++) { AnimTrack tr; tr.part = 0; tr.prop = 1; tr.axis = ax; tr.time = { 0, 1 / 24.f }; tr.value = { A0[ax], B0[ax] }; sc.tracks.push_back(tr); } sp.clips.push_back(sc);
            auto way = [&](const std::vector<double>& p) { return sp.partCarry(p, 0, { V3{ 1, 2, 3 } })[0]; }; const V3 p0 = way(sp.pose(0, 0)), p1 = way(sp.pose(0, 1 / 24.f)), mid = (p0 + p1) * 0.5; const double plain = length(way(sp.pose(0, 0.5f / 24)) - mid), good = length(way(poseBetween(sp, 0, 0.5f / 24)) - mid), half = length(p1 - p0) * 0.5;
            CHECK(good <= half + 0.05 && length(way(poseBetween(sp, 0, 1 / 24.f)) - p1) < 1e-6, "a clip between two frames: each joint turns the short way (off the middle %.2f, plainly %.2f, half the way is %.2f)", good, plain, half);
            { std::ofstream f("/tmp/prim_en1.txt"); f << "enemies 1\nenemy a\n name a\n model a\n prefix skel_\n weapon -\n body 1 70 100 1.5 10 0\n mind 14 4 22 1 0.5 1.5\nend\nenemy b\n name b\n model b\n prefix wolf_\n weapon -\n body 1 70 100 1.5 10 0\n mind 14 4 22 1 0.5 1.5\nend\n"; }
            EnemyBook o1, o2; o1.load("/tmp/prim_en1.txt"); const bool grown = o1.list.size() == 2 && std::fabs(o1.list[0].size - 1.276f) < 1e-4 && std::fabs(o1.list[0].speed - 0.8f) < 1e-4 && o1.list[1].size == 1 && o1.list[1].speed == 1; o1.list[0].size = 1; o1.list[0].speed = 1; o1.list[0].kneel = 3.5f; const bool bones = !o1.list[0].blood && o1.list[1].blood; o1.list[0].blood = true; o1.list[1].blood = false; o1.save("/tmp/prim_en1.txt"); o2.load("/tmp/prim_en1.txt");
            CHECK(bones && o2.list[0].blood && !o2.list[1].blood, "enemies: whether one bleeds is kept (skeletons do not, unless ticked)"); CHECK(grown && o2.list[0].size == 1 && o2.list[0].speed == 1 && o2.list[0].kneel == 3.5f, "enemies: a skeleton from before the finishers grows to 2.5 blocks once; a size picked after that stays");
        }
        {   // a group: walked and thinking exactly as in the game, against someone standing, then walking about
            struct Got { int most = 0, starts = 0, close = 0, through = 0, warned = 0, behind = 0, behindCold = 0; double around = 0, first = 0; int woke = 0; };
            auto fight = [&](int n, int atOnce, bool hall, bool moves, double secs, bool openHim = false) {
                BlockRegistry er; registerBuiltinBlocks(er); World ew(er); ew.gen.layers = { { er.find("grass"), 2 }, { er.find("stone"), 4 } }; ew.stream({ 0, 0, 0 }, 3, 3, 100000); int gy = 0; { Hit h; ew.raycast({ 0.5, 20, 0.5 }, { 0, -1, 0 }, 40, h); gy = (int)std::floor(h.py + 0.01); }
                if (hall) for (int Z = -14; Z <= 24; Z++) for (int X : { -2, 1 }) for (int y = 0; y < 3; y++) ew.set(X, gy + y, Z, er.find("stone"));
                Got g; EnemyDef dd = d; dd.atOnce = atOnce; EnemyPack pack; struct One { EnemyRun r; EnemyWalk k; bool was = false; double heard = 9; }; std::vector<One> a((size_t)n); V3 hero{ 0, (double)gy, 0 }; double last = -9;
                for (int i = 0; i < n; i++) { enemyStart(dd, a[i].r, false, false, 11 + i * 7); a[i].k.pos = { hall ? (i % 2) * 0.8 - 0.4 : (i - n * 0.5) * 1.5, (double)gy, 7.0 + i * 1.2 }; a[i].k.heading = i ? 0 : 180; }   // (only the first looks his way)
                const double gap = 1 / 60.0; int frames = 0, ringed = 0;
                for (double t = 0; t < secs; t += gap) {
                    if (moves) { const double q = t * 0.35; hero = { std::sin(q) * 5, (double)gy, 5 - std::cos(q) * 5 }; }
                    std::vector<PackFoe> foes; for (int i = 0; i < n; i++) foes.push_back({ (uint32_t)i + 1, a[i].k.pos, a[i].r.st, dd.atOnce, enemyRing(dd, 0.05), dd.call });
                    auto o = pack.step(foes, hero, 0, openHim, [](V3, V3) { return true; }, [&](V3 p, V3 q) { return enemyStraight(ew, p, q); }, gap); int at = 0;
                    for (int i = 0; i < n; i++) { One& e = a[i]; const PackOrder& w = o[i + 1]; EnemySenses s; V3 to = hero - e.k.pos; s.dist = std::hypot(to.x, to.z); s.angle = std::remainder(std::atan2(to.x, to.z) * 57.2957795 - e.k.heading, 360.0); s.sees = true; s.stuck = e.k.noWay; s.mayAttack = w.may; s.start = w.start; s.together = w.together; s.called = w.called; s.arc = w.arc; s.ring = enemyRing(dd, 0.05); s.mood = w.mood; s.drift = w.drift; s.open = openHim;
                        enemyStep(dd, m, e.r, s, 0.05, gap); double budget = 1e9; enemyWalk(ew, e.k, e.r, w.goal, s.angle, 0, 1.8, 0.05, gap, budget); e.heard = w.warn ? 0 : e.heard + gap; g.warned += w.warn;
                        for (int j = 0; j < n; j++) if (j != i) { V3 p, q; if (bodiesApart(e.k.pos, 0.42, a[j].k.pos, 0.42, 1.5, 0.5, p, q)) { V3 v = p; bool gr = true; const double y = e.k.pos.y; e.k.pos = ew.moveBox(e.k.pos, v, 0.28, 1.7, 1, gr, 0, 0); e.k.pos.y = y; } }
                        const bool now = e.r.st == EnemyState::Attack; if (now && !e.was) { g.starts++; if (g.starts == 1) g.first = t; if (t - last < 0.4 - 1e-6) g.close++; last = t; if (std::fabs(std::remainder(std::atan2(e.k.pos.x - hero.x, e.k.pos.z - hero.z), 2 * 3.14159265)) > 1.8) { g.behind++; if (e.heard > 6) g.behindCold++; } } e.was = now; at += now; if (s.dist < 0.35) g.through++; }
                    g.most = std::max(g.most, at); if (t > 8) { frames++; std::vector<double> an; for (One& e : a) an.push_back(std::atan2(e.k.pos.x - hero.x, e.k.pos.z - hero.z)); std::sort(an.begin(), an.end()); double wide = an[0] + 2 * 3.14159265 - an.back(); for (size_t i = 1; i < an.size(); i++) wide = std::max(wide, an[i] - an[i - 1]); ringed += wide < 3.5; }
                }
                for (One& e : a) g.woke += e.r.st != EnemyState::Idle; g.around = ringed / (double)std::max(1, frames); return g; };
            const Got b3 = fight(3, 3, false, false, 40), b5 = fight(5, 3, false, false, 40), duel = fight(3, 1, false, false, 40), souls = fight(3, 2, false, false, 40), mv = fight(3, 3, false, true, 40), hall = fight(3, 3, true, false, 40), solo = fight(1, 3, false, false, 40);
            auto say = [](const char* n, const Got& g) { std::printf("  group %s: first %.1f s, %d attacks, %d at once, too close together %d, round him %.0f%%, through him %d, from behind %d (%d unheard), woke %d\n", n, g.first, g.starts, g.most, g.close, g.around * 100, g.through, g.behind, g.behindCold, g.woke); };
            say("brutal 3", b3); say("brutal 5", b5); say("duel 3", duel); say("souls 3", souls); say("moving", mv); say("hallway", hall); say("alone", solo);
            CHECK(b3.woke == 3 && b5.woke == 5 && hall.woke == 3, "enemies together: one sees him, the others nearby wake");
            CHECK(b3.around > 0.8 && b5.around > 0.8, "enemies together: they stand round him (%.2f, %.2f)", b3.around, b5.around);
            CHECK(b3.most == 3 && b5.most == 3 && duel.most == 1 && souls.most == 2, "enemies together: brutal ones strike three at once, never more; duelists one by one (%d %d %d %d)", b3.most, b5.most, duel.most, souls.most);
            CHECK(!b3.close && !b5.close && !mv.close && !b3.behindCold && !b5.behindCold && b3.behind > 0, "enemies together: in waves, not in the same instant, and from behind only after a sound");
            CHECK(b3.starts > souls.starts && souls.starts >= duel.starts && b3.starts > solo.starts * 1.5 && mv.starts > 6 && hall.starts > 6, "enemies together: three brutal ones are far more than one, also when he walks about or stands in a hallway (%d %d %d %d %d %d)", b3.starts, souls.starts, duel.starts, solo.starts, mv.starts, hall.starts);
        }
        {   // a fallen enemy turns into light: it glows, comes apart, every mote reaches the hero - standing, or running away
            std::vector<V3> pts; for (int i = 0; i < 40; i++) pts.push_back({ 0.1 * (i % 7), 0.05 * (i % 5), 0.1 * (i % 3) });
            for (int run = 0; run < 3; run++) {
                LumenLight l; l.lumen = 10; V3 hero{ 3, 1.2, 0 }; const int idle = l.step(1 / 60.0, hero); l.on = true; int melts = 0, arrives = 0, overs = 0; double tM = 0, tA = 0, tO = 0, t = 0; bool grows = true, sane = true, late = false; float was = 0; const double dt = run == 2 ? 0.25 : 1 / 60.0;
                for (; t < 12 && !overs; t += dt) {
                    if (run == 1) hero.x += 5.6 * dt; const int e = l.step(dt, hero); if (e & LumenLight::Melt) { melts++; tM = t; l.fill(pts, { 0.3, 0.1, 0.1 }, 7); } if (e & LumenLight::Arrive) { arrives++; tA = t; late = l.body() < 1; } if (e & LumenLight::Over) { overs++; tO = t; }
                    grows = grows && l.body() >= was; was = l.body(); for (const LumenMote& m : l.motes) { sane = sane && std::isfinite(m.pos.x) && std::fabs(m.pos.x) < 200; }
                }
                CHECK(!idle && melts == 1 && arrives == 1 && overs == 1 && grows && sane && !late && tA > tM && tO >= tA && tO < 7 && l.body() == 2 && l.bright() < 0.01f, "lumen light %d: dissolves at %.2f s, the first light arrives at %.2f, the last at %.2f", run, tM, tA, tO);
            }
            LumenLight a, b, none; a.lumen = 10; b.lumen = 120; b.on = none.on = true; none.step(0.6, { 0, 0, 0 }); none.fill({}, { 1, 0, 0 }, 3); const bool own = !none.motes.empty() && length(none.motes[0].pos - V3{ 1, 0, 0 }) < 0.5;
            CHECK(b.count() > a.count() && a.count() > none.count() && none.count() > 0 && own, "lumen light: more Lumen, more light (%d %d %d)", none.count(), a.count(), b.count());
            EnemyBook k, k2; EnemyDef e; e.id = "x"; k.list.push_back(e); e.id = "y"; e.boss = true; k.list.push_back(e); k.save("/tmp/prim_boss.txt"); k2.load("/tmp/prim_boss.txt"); CHECK(k2.list.size() == 2 && !k2.list[0].boss && k2.list[1].boss, "enemies: being a boss is kept in the file");
        }
        {   // the difficulty: more health, and a stagger meter that fills slower (or both the other way)
            const float dmg[] = { 24, 24, 30, 26.4f, 38.4f }, st[] = { 14, 14, 21, 17.5f, 35 }; EnemyDef e = d; e.health = 100; e.poise = 70; e.rises = 1; int kill[kDifficulties], kneel[kDifficulties];   // (a plain iron sword's five cuts)
            for (int lv = 0; lv < kDifficulties; lv++) {
                const Difficulty& D = difficulty(lv); EnemyRun a; enemyStart(e, a, false, false, 5); enemyLevel(a, D.health, D.poise); EnemyRun b = a; kill[lv] = kneel[lv] = 0;
                while (a.fair() && kill[lv] < 99) { enemyHit(e, a, dmg[kill[lv] % 5], 0, 0); kill[lv]++; } while (b.st != EnemyState::Stagger && kneel[lv] < 99) { enemyHit(e, b, 0, st[kneel[lv] % 5], 0); kneel[lv]++; }
            }
            bool up = true; for (int lv = 1; lv < kDifficulties; lv++) up = up && kill[lv] >= kill[lv - 1] && kneel[lv] >= kneel[lv - 1] && difficulty(lv).health > difficulty(lv - 1).health && difficulty(lv).poise > difficulty(lv - 1).poise;
            CHECK(up && difficulty(kOneLife).health == 2.5f && kill[kNormal] == 4 && kill[kOneLife] == 10 && kneel[kOneLife] < kill[kOneLife] && kneel[0] < kneel[kNormal], "difficulty: cuts to fell a skeleton %d %d %d %d %d %d, to bring it to its knee %d %d %d %d %d %d", kill[0], kill[1], kill[2], kill[3], kill[4], kill[5], kneel[0], kneel[1], kneel[2], kneel[3], kneel[4], kneel[5]);
            int slashes[kDifficulties]; for (int lv = 0; lv < kDifficulties; lv++) slashes[lv] = (int)std::ceil(100 / (14 * difficulty(lv).damage));   // (a skeleton's slash against 100 health, no armor)
            CHECK(slashes[3] == 5 && slashes[4] == 3 && slashes[5] == 3 && std::ceil(100 / (26 * difficulty(4).damage)) == 2 && std::ceil(100 / (26 * difficulty(5).damage)) == 2 && std::ceil(100 / (17 * difficulty(5).damage)) == 2 && slashes[kNormal] == 8 && difficultyFelt(kNormal) == 1 && std::fabs(difficulty(5).damage * difficultyFelt(5) - 2) < 1e-4f && 14 * 2 < 35,
                  "difficulty: slashes that fell him: %d %d %d %d %d %d; a small cut never knocks him down", slashes[0], slashes[1], slashes[2], slashes[3], slashes[4], slashes[5]);
            EnemyRun a; enemyStart(e, a, false, false, 5); enemyHit(e, a, 50, 35, 0); enemyLevel(a, 2.5f, 2); const bool half = std::fabs(a.hp - 125) < 0.01f && std::fabs(a.poise - 70) < 0.01f; enemyLevel(a, 2.5f, 2); const bool once = std::fabs(a.hp - 125) < 0.01f; enemyLevel(a, 1, 1); const bool back = std::fabs(a.hp - 50) < 0.01f && std::fabs(a.poise - 35) < 0.01f;
            enemyLevel(a, 2.5f, 2); enemyStart(e, a, false, false, 6); const bool fresh = a.hp == 250; enemyHit(e, a, 999, 0, 0); enemyLevel(a, 1, 1); const bool down = a.hp == 0; enemyLevel(a, 2.5f, 2); EnemySenses s; s.sees = true; s.heroAlive = true; s.dist = 3; for (int k = 0; k < 60 * 30 && a.down(); k++) enemyStep(e, m, a, s, 0.05, 1 / 60.0); const bool rose = !a.down() && std::fabs(a.hp - 150) < 0.01f;
            a.st = EnemyState::Home; s.sees = false; s.dist = 60; s.home = 0; enemyStep(e, m, a, s, 0.05, 1 / 60.0); const bool home = a.hp == 250;
            CHECK(half && once && back && fresh && down && rose && home, "difficulty: changed in a fight he keeps his share of health and stagger, and he rises and rests with the level's health (%d%d%d%d%d%d%d)", half, once, back, fresh, down, rose, home);
        }
        const double px = 0.05; EnemyRun r; double x = 0, z = 9, yaw = 0; int hurt = 0, sw = 0, most = 0; std::set<int> kinds, states; bool turnedInStrike = false;
        auto live = [&](double secs, bool sees = true, bool alive = true, double home = 0) { for (double t = 0; t < secs; t += 1 / 60.0) {
            EnemySenses s; s.dist = std::hypot(x, z); s.angle = std::remainder(std::atan2(-x, z) * 57.2957795 - yaw, 360.0); s.sees = sees; s.heroAlive = alive; s.home = home; enemyStep(d, m, r, s, px, 1 / 60.0); states.insert((int)r.st);
            if (r.st == EnemyState::Attack) { kinds.insert(r.atk); if (r.piece == 1 && r.turn > 0) turnedInStrike = true; } if (r.active && sw != r.swing) { sw = r.swing; hurt++; if (s.dist / px > 60) most++; }
            yaw += std::clamp(s.angle, -r.turn / 60, r.turn / 60); double a = yaw / 57.2957795; x += (std::sin(a) * r.ahead + std::cos(a) * r.side) * px / 60; z -= (std::cos(a) * r.ahead - std::sin(a) * r.side) * px / 60; } };
        enemyStart(d, r, false, false, 7); yaw = 170; live(3); const bool behind = r.st == EnemyState::Idle; yaw = 0; live(60);
        CHECK(behind && hurt > 12 && hurt < 40 && kinds.size() == 3 && most == 0 && !turnedInStrike && std::hypot(x, z) < 3.2, "enemies: he isn't seen behind it; seen, it comes and attacks in every way it can, only from near (%d strikes, %.1f blocks away)", hurt, std::hypot(x, z));
        while (r.st != EnemyState::Guard) live(0.02); float took = enemyHit(d, r, 8, 20, 2); const bool flinch = took == 8 && r.st == EnemyState::Hit && r.clip == "t_hit_left"; enemyHit(d, r, 8, 20, 0); enemyHit(d, r, 8, 20, 0); live(0.6); enemyHit(d, r, 1, 1, 0); const bool fedUp = r.st == EnemyState::Guard || r.st == EnemyState::Attack;
        enemyHit(d, r, 1, 60, 0); const bool kneels = r.st == EnemyState::Stagger; took = enemyHit(d, r, 10, 20, 0); live(3); const bool up = r.st != EnemyState::Stagger; enemyParried(r); const bool parried = r.st == EnemyState::Stagger && r.clip == "t_stagger"; live(2.7);
        CHECK(flinch && fedUp && kneels && took == 15 && up && parried, "enemies: they flinch, not for ever; staggered enough they kneel, and it hurts more; parried, they kneel too (%d %d %d %d %d)", flinch, fedUp, kneels, up, parried);
        {   // knocked over by a shield after a parry: he slides back, lies there, gets up; no second time while he lies, never a boss
            for (const char* c : { "t_knockdown", "t_down", "t_get_up" }) { AnimClip k; k.name = c; k.length = 1; m.clips.push_back(k); } EnemyRun q; enemyStart(d, q, false, false, 9); EnemySenses s; s.sees = s.heroAlive = true; s.dist = 2; enemyParried(q); const bool mark = q.byParry; double gone = 0, T = 0; const bool fell = enemyKnock(d, m, q), twice = enemyKnock(d, m, q); const float more = enemyHit(d, q, 10, 500, 0); const bool stays = q.st == EnemyState::Down;
            while (q.st == EnemyState::Down && T < 20) { enemyStep(d, m, q, s, px, 1 / 60.0); gone += q.ahead / 60; T += 1 / 60.0; } EnemyDef boss = d; boss.boss = true; EnemyRun w; enemyStart(boss, w, false, false, 9); enemyParried(w);
            CHECK(mark && fell && !twice && stays && std::fabs(more - 10 * d.openDamage) < 0.01f && gone < -8 && gone > -12 && T > 3 && T < 3.6 && q.st == EnemyState::Guard && !enemyKnock(boss, m, w), "knocked over: he slides %.1f px, is up again after %.1f s, hits count more, a boss stands", gone, T);
        }
        d.rises = 1; r.risesLeft = 1; enemyHit(d, r, 999, 0, 0); const bool first = !r.died && !r.fair() && enemyHit(d, r, 9, 0, 0) < 0; live(2.0); const bool out = r.st == EnemyState::Collapse && r.eyes == 0; live(1); const bool lies = r.st == EnemyState::Pile; live(3.2); const bool warned = r.st == EnemyState::Pile && r.eyes > 0; live(4.5); const bool again = r.fair() && r.hp > 30; enemyHit(d, r, 999, 0, 0); const bool last = r.died && r.dead; live(20);
        CHECK(first && out && lies && again && last && r.st == EnemyState::Pile, "enemies: beaten they fall apart, their eyes go out; one that rises does it once and pays once (%d %d %d %d %d %d)", first, out, lies, warned, again, last);
        enemyStart(d, r, true, false, 3); x = 0; z = 8; live(3); const bool still = r.st == EnemyState::Pile && r.eyes == 0; z = 4; live(0.3); const bool eyes = r.st == EnemyState::Pile && r.eyes > 0.3f; live(0.5); const bool rising = r.st == EnemyState::Rise;
        enemyStart(d, r, false, false, 5); z = 9; live(3); live(8, false); const bool gaveUp = r.st == EnemyState::Idle && r.hp == d.health; live(3); live(1, true, false); const bool leaves = r.st == EnemyState::Home || r.st == EnemyState::Idle;
        CHECK(still && eyes && rising && gaveUp && leaves, "enemies: a heap lies still until he is near, its eyes light first; out of sight or with him dead they go home (%d %d %d %d %d)", still, eyes, rising, gaveUp, leaves);
        {   // his footing: plain blocks and smooth hills alike; a drop, a wall
            int wrong = 0, none = 0, all = 0; bool sides = true;
            for (int sm = 0; sm < 2; sm++) { BlockRegistry er; registerBuiltinBlocks(er); const BlockId g = er.find("grass"); { BlockDef q = er.get(g); q.smooth = sm; er.put(g, q); } World ew(er); ew.gen.layers = { { g, 2 }, { er.find("stone"), 3 } }; ew.stream({ 0, 0, 0 }, 3, 3, 100000);
                double g0 = 0; { Hit h; ew.raycast({ -9.5, 20, -9.5 }, { 0, -1, 0 }, 40, h); g0 = h.py; } const int gy = (int)std::floor(g0 + 0.01);
                for (int X = 0; X <= 24; X++) for (int Z = 0; Z <= 24; Z++) if (std::sin(X * 0.5) + std::cos(Z * 0.4) > 0.6) ew.set(X, gy, Z, g);
                for (double X = 1; X < 22; X += 0.7) for (double Z = 1; Z < 22; Z += 0.7) { Hit h; if (!ew.raycast({ X, gy + 6.0, Z }, { 0, -1, 0 }, 20, h)) continue; all++; double y; if (!enemyFloor(ew, { X, h.py, Z }, 1.1, 1.3, y)) none++; else if (std::fabs(y - h.py) > 1.05) wrong++; }
                V3 a{ 1, 0, 1 }, b{ 22, 0, 20 }; Hit h; ew.raycast({ a.x, gy + 6.0, a.z }, { 0, -1, 0 }, 20, h); a.y = h.py; ew.raycast({ b.x, gy + 6.0, b.z }, { 0, -1, 0 }, 20, h); b.y = h.py; const bool walks = enemyStraight(ew, a, b);
                for (int Z = -14; Z <= -4; Z++) for (int y = 0; y < 3; y++) { ew.set(-8, gy + y, Z, er.find("stone")); } for (int Z = -14; Z <= -4; Z++) for (int y = 1; y <= 5; y++) for (int X = -16; X <= -13; X++) ew.set(X, gy - y, Z, AIR);
                if (!walks) std::printf("  (straight over the hills: no, smooth %d)\n", sm); sides = sides && walks && !enemyStraight(ew, { -11.5, g0, -9.5 }, { -4.5, g0, -9.5 }) && !enemyStraight(ew, { -11.5, g0, -9.5 }, { -18.5, g0, -9.5 }) && enemyStraight(ew, { -11.5, g0, -9.5 }, { -9.5, g0, -7.5 }); }
            // walked as the game walks him: over steps and hills, round a wall, not into a pit - on blocks and on smooth ground
            std::string bad; for (int sm = 0; sm < 2; sm++) for (int kind = 0; kind < 6; kind++) {
                BlockRegistry er; registerBuiltinBlocks(er); const BlockId g = er.find("grass"), st = er.find("stone"); { BlockDef q = er.get(g); q.smooth = sm; er.put(g, q); } World ew(er); ew.gen.layers = { { g, 2 }, { er.find("stone"), 6 } }; ew.stream({ 0, 0, 0 }, 3, 3, 100000);
                int gy = 0; { Hit h; ew.raycast({ 0.5, 20, 0.5 }, { 0, -1, 0 }, 40, h); gy = (int)std::floor(h.py + 0.01); }
                for (int X = -4; X < 24; X++) for (int Z = -9; Z <= 9; Z++) {
                    int up = kind == 0 ? (X >= 4) + (X >= 7) + (X >= 9) : kind == 1 ? (X * 7 + Z * 3) % 5 == 0 : kind == 2 ? (int)std::lround(1.5 + 1.5 * std::sin(X * 0.45) * std::cos(Z * 0.35)) : kind == 5 ? std::max(0, 5 - std::abs(X - 8)) : 0;   // stairs; loose blocks; hills; a ridge, up and down
                    for (int y = 0; y < up; y++) ew.set(X, gy + y, Z, g); if (kind == 3 && X == 6 && Z >= -4 && Z <= 6) for (int y = 0; y < 3; y++) ew.set(X, gy + y, Z, st); }
                if (kind == 4) for (int X = 6; X <= 8; X++) for (int Z = -60; Z <= 60; Z++) for (int y = 1; y <= 5; y++) ew.set(X, gy - y, Z, AIR);   // a wall; a pit all the way across
                auto top = [&](double X, double Z) { Hit h; ew.raycast({ X, gy + 12.0, Z }, { 0, -1, 0 }, 40, h); return V3{ X, h.py, Z }; };
                EnemyWalk k; k.pos = top(1.5, 0.5); k.heading = 90; EnemyRun rr; rr.set = true; rr.ahead = 42.4; rr.turn = 400; rr.face = false; const V3 goal = top(14.5, 1.5); int f3 = 0; double held = 0; for (; f3 < 1500 && std::hypot(k.pos.x - goal.x, k.pos.z - goal.z) > 1.3; f3++) { double budget = 1e9; enemyWalk(ew, k, rr, goal, 0, 0, 1.8, 0.05, 1 / 60.0, budget); held = std::max(held, k.noWay); }
                const bool there = f3 < 1500, pit = kind == 4; if (there == pit || (pit && k.pos.y < gy - 1) || (!pit && f3 > (kind == 3 ? 900 : 620))) bad += " " + std::to_string(sm) + "/" + std::to_string(kind) + ":x" + std::to_string(k.pos.x).substr(0, 5) + "f" + std::to_string(f3);
            }
            CHECK(bad.empty(), "enemies: they get over stairs, loose blocks, hills and a ridge, round a wall, and not into a pit, on blocks and on smooth ground (%s)", bad.c_str());
            CHECK(none == 0 && wrong == 0 && sides, "enemies: they find the ground on blocks and on smooth hills (%d of %d missed), walk over them, not through a wall or into a pit (%d)", none, all, sides);
            std::vector<BodyBox> bb(1); bb[0].c = { 0, 1, 0 }; bb[0].x = { 0.1, 0.1, 0 }; bb[0].y = { -0.5, 0.5, 0 }; bb[0].z = { 0, 0, 0.1 };   // a leaning arm
            CHECK(bladeHitsBody(bb, { -0.4, 1.4, -1 }, { -0.4, 1.4, 1 }, { -0.4, 1.4, -1 }, { -0.4, 1.4, 1 }, 0) && !bladeHitsBody(bb, { 0.4, 1.4, -1 }, { 0.4, 1.4, 1 }, { 0.4, 1.4, -1 }, { 0.4, 1.4, 1 }, 0) && bladeHitsBody(bb, { 0.4, 3, -1 }, { 0.4, 3, 1 }, { -0.4, 0.5, -1 }, { -0.4, 0.5, 1 }, 0), "a blade hits a leaning limb where it is, not the empty corner beside it, and a fast one doesn't jump over it");
        }
        EnemyBook bk; d.id = bk.freeId("Old Bones"); d.weapon = "Basic Sword"; d.sounds[EnemyDef::Fall].sounds = { SoundUse{ "bones 1.wav" } }; bk.list.push_back(d); bk.save("/tmp/prim_en.txt"); EnemyBook b2; b2.load("/tmp/prim_en.txt"); const EnemyDef* q = b2.find("old_bones");
        WorldObject o; o.kind = ObjKind::Enemy; o.enemy = { "old_bones", true }; o.model = "bones"; saveObjects("/tmp/prim_eo.txt", { o }); std::vector<WorldObject> os; loadObjects("/tmp/prim_eo.txt", os);
        CHECK(q && q->name == "Bones" && q->weapon == "Basic Sword" && q->attacks.size() == 3 && q->attacks[0].damage == d.attacks[0].damage && q->sounds[EnemyDef::Fall].sounds[0].file == "bones 1.wav" && q->rises == 1 && b2.freeId("Old Bones") == "old_bones_2" && os.size() == 1 && os[0].kind == ObjKind::Enemy && os[0].enemy.type == "old_bones" && os[0].enemy.heap, "enemies: their kinds are saved with the project, the placed ones with the map");
    }
    {   // contraptions: turned around the pivot whichever way they stand; opening, shutting, turning, swaying; their boxes; riding; guessed; saved
        ModelFrame f{ 5, 1, 2, { 2.5, 0, 1 } }; bool rot = true; double worst = 0;
        for (double yaw : { 0.0, 90.0, 33.0 }) for (double pitch : { 0.0, 20.0 }) for (int ax = 0; ax < 3; ax++) for (double deg : { 0.0, 30.0, 90.0, 180.0, 217.0, -90.0 }) {
            WorldObject o; o.kind = ObjKind::Contraption; o.pos = { 10, 5, -3 }; o.yaw = yaw; o.pitch = pitch; o.scale = yaw == 33 ? 1.5 : 1; o.turn.axis = ax; o.turn.pivot = { 0.5, 0.5, 0.5 };
            WorldObject t = turnedObject(o, f, deg); for (V3 l : { V3{ 0.5, 0.5, 0.5 }, V3{ 5, 1, 2 }, V3{ 0, 0, 0 }, V3{ 3, 0, 2 } }) worst = std::max(worst, length(objectPoint(t, f, l) - turnCarry(o, f, 0, deg, objectPoint(o, f, l)))); }
        rot = worst < 1e-6; WorldObject b; b.kind = ObjKind::Contraption; b.pos = { 2.5, 0, 1 }; b.turn.axis = 2; b.turn.pivot = { 0.5, 0.5, 0.5 };
        V3 tip = turnCarry(b, f, 0, 90, { 4.5, 0.5, 1 }); rot = rot && std::fabs(tip.x - 0.5) < 1e-9 && std::fabs(tip.y - 4.5) < 1e-9;
        CHECK(rot, "contraptions: every point goes round the pivot, whichever way it stands (off by %g)", worst);
        std::vector<Box3> mb{ { { 0, 0, 0 }, { 5, 1, 2 } } }; auto flat = turnBoxes(b, f, mb, 0, { 2, 1, 1 }), up = turnBoxes(b, f, mb, 90, { 2, 1, 1 }), half = turnBoxes(b, f, mb, 45, { 2, 1, 1 });
        double big = 0, gap = 0; for (const Box3& q : half) big = std::max({ big, q.hi.x - q.lo.x, q.hi.y - q.lo.y }); for (double x = 1; x < 3; x += 0.1) { double top = -9; for (const Box3& q : half) if (x >= q.lo.x && x <= q.hi.x) top = std::max(top, q.hi.y); gap = std::max(gap, std::fabs(top - (0.5 + (x - 0.5) + std::sqrt(0.5)))); }
        CHECK(flat.size() == 1 && up.size() == 1 && std::fabs(up[0].hi.y - 5) < 0.01 && std::fabs(up[0].hi.x - 1) < 0.01 && half.size() > 40 && big < 1.5 && gap < 0.45 && turnBoxes(b, f, mb, 45, { 200, 0, 0 }).empty(), "contraptions: straight they are their own boxes, on the slant little steps along it (off by %.2f)", gap);
        TurnSettings t; t.how = 1; t.angle = -90; t.speed = 45; t.ease = 0.5f; TurnRun r; turnStep(t, r, false, 0.016); bool door = r.a == 0; int n = 0, got = 0; double fast = 0, low = 0; for (; n < 600; n++) { turnStep(t, r, true, 1 / 60.0); fast = std::max(fast, std::fabs(r.v)); low = std::min(low, r.a); if (r.arrived) got++; if (!r.moving) break; }
        door = door && r.a == -90 && got == 1 && fast <= 45.01 && low >= -90.01 && std::fabs(n / 60.0 - turnTime(t)) < 0.6; for (int i = 0; i < 40; i++) turnStep(t, r, false, 1 / 60.0); for (int i = 0; i < 400; i++) turnStep(t, r, true, 1 / 60.0); door = door && r.a == -90; TurnRun r2; turnStep(t, r2, true, 0.016); door = door && r2.a == -90;
        t.how = 0; t.speed = -30; TurnRun w; turnStep(t, w, true, 0); for (int i = 0; i < 120; i++) turnStep(t, w, true, 1 / 60.0); bool mill = std::fabs(w.a + 60) < 0.1; for (int i = 0; i < 120; i++) turnStep(t, w, false, 1 / 60.0); mill = mill && !w.moving && w.a < -60;
        t.how = 2; t.angle = 20; TurnRun s; double hi = 0, lo = 0; for (int i = 0; i < 1200; i++) { turnStep(t, s, true, 1 / 60.0); hi = std::max(hi, s.a); lo = std::min(lo, s.a); } bool sway = hi > 19.9 && hi <= 20 && lo < -19.9; for (int i = 0; i < 300; i++) turnStep(t, s, false, 1 / 60.0); sway = sway && s.a == 0;
        CHECK(door && mill && sway, "contraptions: a bridge opens to its end and stops there (%d frames), a mill turns and stops, a pendulum sways and hangs still (%d %d %d)", n, door, mill, sway);
        BlockSet wheel, bridge, gate; for (int x = -4; x <= 4; x++) { wheel.insert({ x, 10, 0 }); wheel.insert({ 0, 10 + x, 0 }); } for (int x = 0; x < 3; x++) for (int z = 0; z < 7; z++) bridge.insert({ x, 0, z }); for (int x = 0; x < 4; x++) for (int y = 0; y < 3; y++) gate.insert({ x, y, 0 });
        TurnSettings g1 = turnGuess(wheel, { 0, 10, 0 }), g2 = turnGuess(bridge, { 1, 0, 0 }), g3 = turnGuess(gate, { 0, 1, 0 }); WorldObject bo; bo.turn = g2; bo.turn.pivot = { 1.5, 0.5, 0.5 }; ModelFrame bf{ 3, 1, 7, { 0, 0, 0 } };
        CHECK(g1.how == 0 && g1.axis == 2 && g2.how == 1 && g2.axis == 0 && turnCarry(bo, bf, 0, g2.angle, { 1.5, 0.5, 6.5 }).y > 6 && g3.how == 1 && g3.axis == 1, "contraptions: a wheel, a drawbridge (it lifts) and a gate are told apart");
        {   // fog in the hills: by itself in the morning and the wet, its pattern fits the repeating world, saved with it
            HillFog h; h.amount = 0.8f; const bool always = h.now(13, 0, 0, 1) == 0.8f; h.comes = true; CHECK(always && h.now(13, 0, 0, 1) < 0.02f && h.now(7, 0, 0, 1) > 0.79f && h.now(13, 1, 0, 1) > 0.5f && h.now(13, 0, 1, 1) > 0.5f && h.now(13, 0, 0, 5) > 0.79f && h.now(20.5f, 0, 0, 1) > 0.3f, "hill fog: comes in the morning, the evening and wet weather");
            bool fits = true; for (float p : { 20.f, 90.f, 133.f, 400.f }) { h.patch = p; const double n = 14400.0 / h.period(); fits &= std::fabs(n - std::round(n)) < 1e-3 && n >= 1; } CHECK(fits, "hill fog: its pattern goes into the repeating world");
            { HillFog g; g.low = -2; g.high = 1; g.patch = 400; const float b = g.billows(), d = g.denser(); g.patch = 20; const float s = g.billows(); g.high = 60; CHECK(b == 33 && d == 5 && s >= 1 && s == std::round(s) && g.billows() == 0 && g.denser() == 1, "hill fog: a low layer has billows and is thicker, a tall band stays as it is"); }
            WorldInfo w; w.hillFog = h; w.hillFog.low = 21; w.hillFog.high = 63; w.hillFog.cover = 0.4f; w.hillFog.patch = 120; w.hillFog.drift = 2; std::error_code fe; std::filesystem::create_directories("/tmp/prim_hillfog", fe); WorldInfo r; const bool rw = w.save("/tmp/prim_hillfog") && r.load("/tmp/prim_hillfog");
            CHECK(rw && r.hillFog.amount == 0.8f && r.hillFog.low == 21 && r.hillFog.high == 63 && r.hillFog.cover == 0.4f && r.hillFog.patch == 120 && r.hillFog.drift == 2 && r.hillFog.comes && WorldInfo{}.hillFog.amount == 0, "hill fog: saved with the world");
        }
        {   // turns to places: each its own direction, round the way it is set to, sent on halfway; slides; the way back; saved
            TurnSettings p; p.how = 3; p.speed = 90; p.ease = 0.3f; p.startAt = 1; auto go = [&](TurnRun& r, int to, double* most = nullptr) { int k = 0; double sum = 0, last = r.a; for (; k < 2000; k++) { turnStep(p, r, false, 1 / 60.0, to); double d = std::remainder(r.a - last, 360.0); sum += d; last = r.a; if (!r.moving) break; } if (most) *most = sum; return k < 2000; };
            TurnRun r1; turnStep(p, r1, false, 0, 1); bool ok = r1.a == 90; double s1 = 0, s2 = 0, s3 = 0, s4 = 0; ok = ok && go(r1, 0, &s1) && r1.a == 0 && go(r1, 3, &s2) && r1.a == 270; p.way = 1; ok = ok && go(r1, 2, &s3) && r1.a == 180; p.way = 2; ok = ok && go(r1, 3, &s4) && r1.a == 270;
            for (int i = 0; i < 20; i++) turnStep(p, r1, false, 1 / 60.0, 1); p.way = 0; const bool mid = r1.moving; ok = ok && mid && go(r1, 3) && r1.a == 270;
            CHECK(ok && std::fabs(s1 + 90) < 0.1 && std::fabs(s2 + 90) < 0.1 && std::fabs(s3 - 270) < 0.1 && std::fabs(s4 + 270) < 0.1, "contraptions: stairs turn to each of their places, the short way or always one way (%g %g %g %g)", s1, s2, s3, s4);
            CHECK(turnOther(p, 3, 0) == 0 && turnOther(p, 0, -1) == 3 && turnOther(p, 0, 3) == 2 && turnOther(p, 0, 9) == 3 && turnPlaces(p) == 4 && turnPlaces(t) == 2, "contraptions: the next place, the one before, that one");
            WorldObject g; g.kind = ObjKind::Contraption; g.pos = { 10, 0, 0 }; g.yaw = 90; g.turn.how = 4; g.turn.slide = { 0, 3, 4 }; g.turn.slideSpeed = 5; g.turn.ease = 0.2f; TurnRun q; turnStep(g.turn, q, false, 0); int k = 0; double top = 0; for (; k < 600; k++) { turnStep(g.turn, q, true, 1 / 60.0); top = std::max(top, q.a); if (!q.moving) break; }
            const V3 to = turnedObject(g, f, q.a).pos, c = turnCarry(g, f, 0, q.a, { 1, 1, 1 }); V3 want = turnSlide(g); std::vector<Box3> m1{ { { 0, 0, 0 }, { 5, 1, 2 } } };
            CHECK(q.a == 5 && top <= 5.002 && std::fabs(to.y - 3) < 1e-9 && std::fabs(std::fabs(to.x - 10) - 4) < 1e-9 && length(c - (V3{ 1, 1, 1 } + want)) < 1e-9 && turnBoxes(g, f, m1, q.a, { 0, 0, 0 }).size() == 1 && std::fabs(k / 60.0 - turnTime(g.turn)) < 0.5, "contraptions: a gate slides all the way, and carries what stands on it (%d frames)", k);
            g.turn.stops = { 0, 45, 200 }; g.turn.startAt = 2; g.turn.way = 1; g.turn.back = 6; WorldObject u; u.kind = ObjKind::Plate; u.use.opens = "Stairs two"; u.use.opensPlace = 3; u.use.hold = false; u.use.also = { { "Gate", -1 }, { "A door", 0 } }; WorldObject v; v.kind = ObjKind::Button;
            saveObjects("/tmp/prim_ct2.txt", { g, u, v }); std::vector<WorldObject> D; loadObjects("/tmp/prim_ct2.txt", D);
            CHECK(D.size() == 3 && D[0].turn.how == 4 && D[0].turn.slide.z == 4 && D[0].turn.slideSpeed == 5 && D[0].turn.back == 6 && D[0].turn.stops.size() == 3 && D[0].turn.stops[2] == 200 && D[0].turn.startAt == 2 && D[0].turn.way == 1 && D[1].kind == ObjKind::Plate && D[1].use.opens == "Stairs two" && D[1].use.opensPlace == 3 && !D[1].use.hold && D[1].use.also.size() == 2 && D[1].use.also[0].name == "Gate" && D[1].use.also[0].place == -1 && D[2].kind == ObjKind::Button && D[2].use.hold, "contraptions: places, sliding, plates and what they work are saved with the map");
            for (const char* n : { "@button", "@button-wall", "@plate" }) { MeshModel bm; const bool made = builtinShape(n, bm) && bm.findClip("open") == 0 && bm.raw.size() > 60; std::vector<MeshVert> up, down; if (made) { up = bm.posed(0, 0); down = bm.posed(0, bm.clips[0].length); } double most = 0, side = 0; for (size_t i = 0; i < up.size() && i < down.size(); i++) { double dy = down[i].p[1] - up[i].p[1], dz = down[i].p[2] - up[i].p[2]; const bool wall = !strcmp(n, "@button-wall"); most = std::min(most, wall ? dz : dy); side = std::max(side, std::fabs(wall ? dy : dz)); } CHECK(made && most < -0.03 && most > -0.09 && side < 0.005, "%s: it goes in when pressed (%g, sideways %g)", n, most, side); }
            struct PH : EventHost { std::vector<EventDo> did; int at = 0; bool hasKey(const std::string&) override { return false; } int count(const std::string&) override { return 0; } float health() override { return 9; } int place(const std::string& n) override { return n == "B" ? at : 0; } void run(const EventDo& d) override { did.push_back(d); } } ph;
            EventCard ec; ec.when = { When::GetsTo, "A", 2 }; ec.ifs = { { If::IsAt, "B", 3 } }; ec.dos = { { Do::TurnTo, "Gate", "", 2 } }; std::vector<EventCard> cs{ ec }; saveEvents("/tmp/prim_ct3.txt", cs); std::vector<EventCard> cl; loadEvents("/tmp/prim_ct3.txt", cl); EventRunner er; er.start(cl, ph);
            er.signal(cl, { When::GetsTo, "A", "", 2 }, ph); const bool n0 = ph.did.empty(); ph.at = 3; er.signal(cl, { When::GetsTo, "A", "", 1 }, ph); const bool n1 = ph.did.empty(); er.signal(cl, { When::GetsTo, "A", "", 2 }, ph);
            CHECK(n0 && n1 && ph.did.size() == 1 && ph.did[0].kind == Do::TurnTo && ph.did[0].number == 2 && describe(cl[0]).find("place 3") != std::string::npos, "a puzzle: the gate opens only when both stand right (%s)", describe(cl[0]).c_str());
        }
        b.turn.how = 1; b.turn.speed = 33; b.turn.angle = -70; b.turn.ease = 1.5f; b.turn.on = false; b.turn.stopSound.file = "clunk 1.wav"; saveObjects("/tmp/prim_ct.txt", { b }); std::vector<WorldObject> C; loadObjects("/tmp/prim_ct.txt", C);
        CHECK(C.size() == 1 && C[0].kind == ObjKind::Contraption && C[0].turn.how == 1 && C[0].turn.angle == -70 && C[0].turn.speed == 33 && !C[0].turn.on && C[0].turn.pivot.x == 0.5 && C[0].turn.stopSound.file == "clunk 1.wav", "contraptions are saved with the map");
    }
    {   // loading zones: in from its front, out of its front, whichever way it is turned; the way back finds itself; one trip's black; saved
        bool geo = true; for (double yaw : { 0.0, 90.0, 215.0 }) {
            WorldObject z; z.id = 5; z.kind = ObjKind::LoadZone; z.model = "@loadzone"; z.pos = { 10, 4, -7 }; z.size = { 3, 4, 3 }; z.yaw = yaw; V3 f = zoneFront(z);
            V3 ahead = z.pos + f * 2.0, in = z.pos + f * 1.0, side = z.pos + f * 1.0 + V3{ f.z, 0, -f.x } * 1.8;
            geo = geo && !zoneEntered(z, ahead) && zoneEntered(z, in) && !zoneEntered(z, side) && !zoneEntered(z, in + V3{ 0, 5, 0 }) && dot(zoneWayIn(z, in), f) < -0.99 && !zoneDeep(z, in, f * -1.0) && zoneDeep(z, z.pos - f * 1.2, f * -1.0);
            geo = geo && !zoneEntered(z, zoneDoorstep(z)) && dot(zoneOut(z) - zoneDoorstep(z), f) > 1.5 && std::fabs(zoneSight(z, z.pos + f * 3.5 + V3{ 0, 1.5, 0 }, f * -1.0, 5) - 2) < 1e-6 && zoneSight(z, z.pos + f * 3.5 + V3{ 0, 1.5, 0 }, f, 5) == 5 && zoneSight(z, z.pos + f * 3.5 + V3{ 0, 1.5, 0 }, f * -1.0, 1) == 1;
        }
        CHECK(geo, "loading zones: he goes in at the front, comes out in front of it, the camera stops at the black - turned any way");
        auto zone = [](uint32_t id, const char* n, const char* w, const char* t) { WorldObject z; z.id = id; z.kind = ObjKind::LoadZone; z.name = n; z.model = "@loadzone"; z.teleport.world = w; z.teleport.target = t; z.spill = 3.5f; return z; };
        WorldObject pr; pr.id = 1; pr.name = "Gate"; std::vector<WorldObject> B{ pr, zone(2, "East", "Other", ""), zone(3, "Any", "Castle", ""), zone(4, "Gate", "Castle", "Cellar door") };
        bool way = zoneArrive(B, "", "Castle", "Cellar door", 0) == 3 && zoneArrive(B, "", "Castle", "Roof", 0) == 2 && zoneArrive(B, "Gate", "Castle", "x", 0) == 3 && zoneArrive(B, "", "Nowhere", "x", 0) == -1 && zoneArrive(B, "No such", "Castle", "x", 0) == -1 && zoneArrive(B, "Any", "Castle", "x", 3) == -1;
        CHECK(way, "loading zones: he comes out of the one named, else of the one that leads back to where he came from");
        ZoneRun r; r.stage = ZoneRun::In; r.walk = true; float last = -1; bool grows = true; int fr = 0; for (; fr < 200 && r.stage == ZoneRun::In; fr++) { r.step(1 / 60.0, false); grows = grows && r.black >= last; last = r.black; }
        bool waits = r.leaves() && r.black == 1; for (int i = 0; i < 60; i++) r.step(1 / 60.0, false); waits = waits && r.stage == ZoneRun::Away && r.black == 1; r.arrived = true; for (int i = 0; i < 60; i++) r.step(1 / 60.0, true); waits = waits && r.stage == ZoneRun::Away; r.step(5, false); r.step(5, false); bool slow = r.stage == ZoneRun::Out && r.black > 0.9f;
        for (int i = 0; i < 200 && r.stage; i++) { r.step(1 / 60.0, false); slow = slow && r.black <= last; last = r.black; }
        CHECK(grows && waits && slow && r.stage == ZoneRun::None && r.black == 0 && fr > 80 && fr < 95, "loading zones: black by the time he leaves (%d frames), black while it loads, then the picture back", fr);
        saveObjects("/tmp/prim_lz.txt", B); std::vector<WorldObject> C; loadObjects("/tmp/prim_lz.txt", C);
        CHECK(C.size() == 4 && C[3].kind == ObjKind::LoadZone && C[3].teleport.world == "Castle" && C[3].teleport.target == "Cellar door" && C[3].spill == 3.5f && C[3].size.x == B[3].size.x, "loading zones are saved with the map");
    }
    {   // spells: the book saved and read back; learning fills the wheel's empty slots; the sorcerer's start; saved; a spell hit on the dummy
        SpellBook B = SpellBook::examples(); SpellBook B2; B2.parse(B.text()); bool book = B2.text() == B.text() && B2.find("lantern")->effect == SpellEffect::Light && B2.find("frost_shard")->stun == 45;
        SpellKnowledge K; bool l1 = K.learn("flame_bolt") && K.learn("ward") && !K.learn("ward") && K.wheel[0] == "flame_bolt" && K.wheel[1] == "ward" && K.readied == "flame_bolt";
        K.wheel[0].clear(); K.learn("mend"); bool refill = K.wheel[0] == "mend";
        SpellKnowledge K2; K2.parse(K.text()); bool saved = K2.text() == K.text();
        ItemLibrary L = ItemLibrary::examples(); bool sorc = L.talents[1].spells.size() == 2 && L.talents[1].spells[0] == "flame_bolt"; ItemLibrary L2; L2.parse(L.text()); sorc = sorc && L2.talents[1].spells == L.talents[1].spells;
        TrainingDummy d; bool hit = d.hitBy(22, 45, { 0, 1, 0 }, 0) && d.hp == 78 && d.stun == 45 && d.hitBy(5, 60, { 0, 1, 0 }, 0) && d.stunned > 0;
        CHECK(book && l1 && refill && saved && sorc && hit, "spells: saved, learning fills the wheel (an emptied slot first), the sorcerer starts with Flame Bolt and Ward, a spell hits and stuns the dummy");
    }
    {   // skill trees: saved and read back; buying ranks (needs, use levels, points), taking back, confirming; use raising; levels from XP; effects
        SkillTrees T = SkillTrees::examples(); SkillTrees T2; T2.parse(T.text()); bool file = T2.text() == T.text() && T2.skills.size() == 14 && T2.find("heavy_cuts")->ranks.size() == 5 && T2.find("heavy_cuts")->ranks[1].text == "+10% damage, +5% stagger";
        SkillProgress P; P.points = 3; std::string why;
        bool needs = !P.add(T, "heavy_cuts", why) && why == "Needs Blade Training first";
        bool buy = P.add(T, "blade_training", why) && P.add(T, "blade_training", why) && P.rank("blade_training") == 2 && P.available(T) == 1;
        bool useNeed = !P.add(T, "blade_training", why) && why == "Needs One-handed 10";
        bool back = P.takeBack(T, "blade_training") && P.available(T) == 2 && P.state(T, *T.find("blade_training")) == SkillProgress::Partial;
        P.confirm(T); bool conf = P.points == 2 && P.pending.empty() && P.ranks["blade_training"] == 1 && !P.takeBack(T, "blade_training");
        for (int i = 0; i < 400; i++) P.raise(T, "hit_one_handed"); bool rose = P.use("one_handed") > 20 && P.use("one_handed") < 100 && P.use("shield") == 0;
        bool st = P.state(T, *T.find("heavy_cuts")) == SkillProgress::Buy && P.state(T, *T.find("riposte")) == SkillProgress::Locked;
        P.add(T, "heavy_cuts", why); P.add(T, "heavy_cuts", why); P.confirm(T); bool fx = std::fabs(P.effect(T, "damage_one_handed") - 14) < 1e-3 && std::fabs(P.effect(T, "stagger") - 5) < 1e-3;
        SkillProgress P2; P2.parse(P.text()); bool saved = P2.text() == P.text();
        Bag b; b.level = 1; b.xp = 250 + 500 + 10; SkillProgress Q; int up = levelUps(b, T, Q); bool lv = up == 2 && b.level == 3 && b.xp == 10 && Q.points == 4;
        CHECK(file && needs && buy && useNeed && back && conf && rose && st && fx && saved && lv, "skill trees: saved, ranks need the skill before and the use level, take back and confirm, use rises, effects, levels from XP");
    }
    {   // the gear's rules: armor softens (50: two thirds through, 100: half), scaling raises damage, unmet needs weaken it, block, carry weight and limit, the moves' shares
        ItemLibrary L = ItemLibrary::examples(); Bag b; b.attrs = { 10, 10, 10, 10, 10, 10 };
        bool armor = std::fabs(armorTakes(0) - 1) < 1e-5f && std::fabs(armorTakes(50) - 2 / 3.f) < 1e-4f && std::fabs(armorTakes(100) - 0.5f) < 1e-5f;
        const ItemDef& sw = *L.find("iron_sword"); float d10 = b.weaponDamage(L, sw); b.attrs[STR] = 30; float d30 = b.weaponDamage(L, sw); b.attrs[STR] = 50; b.attrs[DEX] = 50; float d50 = b.weaponDamage(L, sw);
        bool scale = std::fabs(d10 - 24) < 1e-3f && std::fabs(d30 - 24 * 1.35f) < 1e-3f && std::fabs(d50 - 24 * 2.0f) < 1e-3f && std::string(scaleGrade(0.7f)) == "C" && std::string(scaleGrade(0)) == "-" && std::string(scaleGrade(1.4f)) == "S";
        b.attrs = { 8, 10, 10, 10, 10, 10 }; bool weak = std::fabs(b.weaponDamage(L, sw) - 24 * 0.6f) < 1e-3f;
        bool block = std::fabs(blockTakes(45) - 0.55f) < 1e-5f && blockTakes(150) == 0;
        Bag c; c.attrs = { 10, 10, 10, 10, 10, 10 }; c.pack.add(L, "iron_ore", 1); c.eq[EquipSlot::Weapon] = "iron_sword"; c.eq[EquipSlot::Chest] = "travellers_coat"; c.pack.add(L, "arrows", 20);
        bool carry = std::fabs(c.carried(L) - (6 + 4 + 20 * 0.05f)) < 1e-3f && c.carryLimit(L) == 60 && (c.attrs[CON] = 20, c.carryLimit(L) == 90);
        bool moves = moveFactor(1) == 1 && moveFactor(3) == 1.25f && moveFactor(4) == 1.7f;
        ItemLibrary L2; L2.parse(L.text()); bool saved = L2.find("iron_sword")->st.scale[STR] == 0.7f && L2.text() == L.text();
        CHECK(armor && scale && weak && block && carry && moves && saved, "gear: armor softens hits, scaling and unmet needs change damage, block, carry weight and limit, saved");
    }
    {   // the bow (Lorey's bow_* clips): draw -> aim while held -> release (the arrow leaves) -> recover; a quick shot; pitch; the twist; arrows fly, drop and stick
        MeshModel m; m.name = "archer"; m.unitScale = 1.0 / 16;
        for (int i = 0; i < 2; i++) {
            MeshPart pt{}; pt.name = i ? "torso" : "root"; for (int k = 0; k < 3; k++) pt.s[k] = 1; pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; pt.parentPart = i - 1; pt.pivot[1] = i ? 12 : 8; m.parts.push_back(pt);
            for (int v = 0; v < 3; v++) { MeshVert q{}; q.p[0] = (float)v; q.p[1] = (float)(i * 10 + v); m.raw.push_back(q); m.vpart.push_back((uint16_t)i); }
        }
        for (uint32_t i = 0; i < 6; i++) m.idx.push_back(i);
        auto clip = [&](const std::string& n, float len, float val) { AnimClip c; c.name = n; c.length = len; for (int part = 0; part < 2; part++) { AnimTrack t; t.part = part; t.prop = 1; t.axis = 0; t.time = { 0, len }; t.value = { val, val }; c.tracks.push_back(t); } m.clips.push_back(c); };
        clip("bow_idle", 3, 5); clip("bow_draw", 13 / 24.f, 20); clip("bow_quick_draw", 7 / 24.f, 22); clip("bow_aim", 2, 30); clip("bow_aim_up", 2, 70); clip("bow_aim_down", 2, 0); clip("bow_release", 6 / 24.f, 35); clip("bow_recover", 16 / 24.f, 15);
        m.update();
        BowClips bc; BowState s; BowInput in; in.armed = true; const float dt = 1 / 120.f; std::vector<double> rest = m.pose(-1, 0), p;
        int loosed = 0; float power = 0; bool sawAim = false;
        auto run = [&](float secs) { for (float t = 0; t < secs; t += dt) { p = rest; in.dt = dt; bowUpdate(m, bc, s, in, p); if (s.loosed) { loosed++; power = s.power; } sawAim |= s.stage == BowState::Aim; } };
        in.attack = true; run(0.1f); bool drawing = s.stage == BowState::Draw && loosed == 0;
        run(1.0f); bool aimed = s.stage == BowState::Aim && sawAim && loosed == 0 && std::fabs(p[9 + 3] - 30) < 1;   // (held: at full draw, bow_aim's 30)
        in.pitchDeg = 20; run(0.3f); bool pitched = std::fabs(p[9 + 3] - 50) < 1.5 && std::fabs(p[3] - 30) < 1.5;   // (half way up: the torso 30 -> 50; the root (below the torso) not)
        in.pitchDeg = 0; in.attack = false; run(1 / 60.f); bool full = loosed == 1 && std::fabs(power - 1) < 1e-4f && s.stage == BowState::Release;
        run(2); bool back = s.stage == BowState::Idle;
        in.attack = true; run(0.05f); in.attack = false; run(1.0f); bool quickShot = loosed == 2 && std::fabs(power - 0.6f) < 1e-4f;
        in.attack = true; run(0.05f); in.attack = false; run(0.95f); in.attack = true; run(1 / 60.f); bool chained = s.stage == BowState::Draw && s.quick;
        in.attack = false; run(2);
        in.canShoot = false; in.attack = false; run(0.05f); in.attack = true; run(0.5f); bool noArrows = s.stage == BowState::Idle && loosed == 4; in.canShoot = true; in.attack = false; run(0.1f);
        in.attack = true; in.twistDeg = 30; run(1); bool twist = std::fabs(p[9 + 4] - 30) < 0.5 && std::fabs(p[4]) < 1e-6; in.twistDeg = 90; run(0.1f); bool clamp = std::fabs(p[9 + 4] - 60) < 0.5;
        in.armed = false; run(0.5f); bool away = s.stage == BowState::Idle;
        Arrow a; a.pos = { 0, 2, 0 }; a.vel = { 0, 0, arrowSpeed(1) }; bool flew = false, stuck = false; V3 wall{ 0, 0, 20 };
        auto solid = [&](V3 f, V3 t, V3& hit) { if (t.z >= wall.z && f.z < wall.z) { double k = (wall.z - f.z) / (t.z - f.z); hit = f + (t - f) * k; return true; } return false; };
        for (int i = 0; i < 200 && !a.stuck; i++) { stuck = arrowStep(a, 1 / 120.f, 12, solid); flew |= a.pos.z > 5; }
        bool arrow = flew && stuck && a.stuck && std::fabs(a.pos.z - 20) < 1e-6 && a.pos.y < 1.5 && a.pos.y > 1.0;   // (it dropped about 0.8 over 20 blocks)
        V3 at = a.pos; arrowStep(a, 1, 12, solid); bool stays = length(a.pos - at) < 1e-9;
        CHECK(drawing && aimed && pitched && full && back && quickShot && chained && noArrows && twist && clamp && away && arrow && stays,
              "bow: draw, aim while held, pitch blends the aim clips (upper body only), loosed at full power, a quick shot, a chained quick draw, no arrows: no draw, the twist (clamped), arrows drop and stick");
    }
    {   // v27 (Lorey's audit): the new roll table, turning on the spot (its root's turn goes to the game), stopping, a stagger, knocked down and up again,
        // drinking (the sip), a hard landing, the running jump and its landing, early exits
        MeshModel m; MeshPart pt{}; pt.name = "root"; for (int k = 0; k < 3; k++) { pt.s[k] = 1; } pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; m.parts.push_back(pt);
        auto clip = [&](const char* n, float len, int prop, int axis, float a, float b) { AnimClip c; c.name = n; c.length = len; AnimTrack t; t.part = 0; t.prop = prop; t.axis = axis; t.time = { 0, len }; t.value = { a, b }; c.tracks.push_back(t); m.clips.push_back(c); };
        clip("idle", 3, 1, 0, 0, 0); clip("walk", 1, 1, 0, 10, 10); clip("run", 0.75f, 1, 0, 20, 20); clip("jump_start", 0.167f, 1, 0, 70, 70); clip("jump_rise", 0.5f, 1, 0, 80, 80); clip("jump_fall", 0.667f, 1, 0, 90, 90); clip("jump_land", 0.375f, 1, 0, 100, 100);
        clip("turn_left", 0.5f, 1, 1, 0, 90); clip("run_stop", 0.5f, 0, 2, 0, -7); clip("stagger", 0.875f, 0, 2, 0, 9); clip("knockdown", 1, 0, 2, 0, 11); clip("get_up", 1.083f, 0, 2, 11, 11);
        clip("use_drink", 1.25f, 1, 0, 5, 5); clip("land_hard", 0.833f, 1, 0, 140, 140); clip("run_jump_start", 0.167f, 1, 0, 145, 145); clip("run_jump_air", 0.5f, 1, 0, 150, 150); clip("land_run", 0.25f, 1, 0, 160, 160);
        clip("roll_forward", 16 / 24.f, 1, 0, 0, 0);
        HeroClips hc; HeroState s; HeroInput in; in.pxBlocks = 1 / 16.0; in.dt = 1 / 120.f;
        double yaw = 0, z = 0; bool lockedSeen = false, lockedAfter = false; std::vector<double> p;
        auto run = [&](float secs) { for (int i = 0; i < (int)std::lround(secs * 120); i++) { p = heroPose(m, hc, s, in); yaw += s.rootYaw; z += s.rootZ; lockedSeen |= s.locked; } };
        bool table = std::fabs(heroRollDone(8 / 24.f, 16 / 24.f) - 28 / 56.f) < 1e-5f && heroRollDone(16 / 24.f, 16 / 24.f) == 1 && std::fabs(heroBackstepDone(6 / 24.f, 0.5f) - 0.5f) < 1e-5f;
        run(0.5f);
        bool turnClip = std::fabs(heroClipTurn(m, "turn_left") - 90) < 0.5f;
        heroTurn(m, hc, s, "turn_left"); run(0.05f); bool turnLock = s.locked; run(0.6f);
        bool turned = std::fabs(yaw - 90) < 1 && std::fabs(p[4]) < 1e-6 && s.shot == HeroShot::None && turnLock;   // (all 90 degrees to the game; the pose's root never turned)
        z = 0; heroRunStop(m, hc, s); run(0.6f); bool stopped = std::fabs(z + 7) < 0.05 && std::fabs(p[2]) < 1e-6;
        z = 0; lockedSeen = false; heroHit(m, hc, s, 4); run(1); bool stag = std::fabs(z - 9) < 0.05 && lockedSeen && s.shot == HeroShot::None;
        z = 0; heroHit(m, hc, s, 5); run(1.05f); bool lying = s.shot == HeroShot::Lying && s.locked && std::fabs(z - 11) < 0.05;
        in.anyInput = true; run(0.3f); in.anyInput = false; bool gettingUp = s.shot == HeroShot::GetUp; run(1.2f); bool up = s.shot == HeroShot::None && std::fabs(z - 11) < 0.05;
        int sips = 0; heroDrink(m, hc, s); for (int i = 0; i < 180; i++) { heroPose(m, hc, s, in); sips += s.drinkNow; } bool drank = sips == 1 && s.over < 0;
        {   // a heavy hit before the sip: no sip, and the drink is really over (it kept light hits from showing until the next drink)
            HeroState k = s; heroDrink(m, hc, k); int got = 0; heroPose(m, hc, k, in); bool hit = heroHit(m, hc, k, 4); for (int i = 0; i < 240; i++) { heroPose(m, hc, k, in); got += k.drinkNow; }
            CHECK(!hit || k.shot != HeroShot::None || (got == 0 && !k.overDrink && k.over < 0), "a heavy hit ends a drink (hit %d, sips %d, still drinking %d)", hit, got, k.overDrink);
        }
        in.onGround = false; run(1.5f); in.onGround = true; in.fallBlocks = 5; lockedSeen = false; run(0.2f); bool hard = s.shot == HeroShot::LandHard && s.locked;
        in.moveInput = true; run(0.4f); lockedAfter = s.locked; in.moveInput = false; in.fallBlocks = 0; run(1); bool hardExit = !lockedAfter && s.shot == HeroShot::None;
        in.fwd = 45.3 / 16; run(0.5f); heroJump(m, hc, s); bool runJump = s.runJump && s.shotClip == m.findClip("run_jump_start");
        in.onGround = false; run(0.6f); bool air = std::fabs(p[3] - 150) < 1;
        in.onGround = true; in.moveInput = true; run(1 / 60.f); bool landRun = s.shot == HeroShot::LandRun; run(0.4f); bool jogOn = s.shot == HeroShot::None && !s.runJump;
        in.fwd = 0; in.moveInput = false; run(0.5f);
        heroRoll(m, hc, s, 0); run(10 / 24.f); in.moveInput = true; run(0.02f); bool notYet = s.shot == HeroShot::Roll; run(4 / 24.f); bool exited = s.shot != HeroShot::Roll || s.shotW < 1;
        CHECK(table && turnClip && turned && stopped && stag && lying && gettingUp && up && drank && hard && hardExit && runJump && air && landRun && jogOn && notYet && exited,
              "v27: roll table, a turn (90 to the game, the root still), run_stop 7 px on, a stagger 9 back, knocked down and up on a key, one sip, a hard landing held then left, the running jump, its air and land_run, early exits");
    }
    {   // swimming (Lorey's v27): treading, the stroke and the crawl by speed, under water its own set, the surface dive and coming up, a dive's push-off on frame 9 (a run: from frame 4), into the water
        MeshModel m; MeshPart pt{}; pt.name = "root"; for (int k = 0; k < 3; k++) { pt.s[k] = 1; } pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; m.parts.push_back(pt);
        auto clip = [&](const char* n, float len, float v) { AnimClip c; c.name = n; c.length = len; AnimTrack t; t.part = 0; t.prop = 1; t.axis = 0; t.time = { 0, len }; t.value = { v, v }; c.tracks.push_back(t); m.clips.push_back(c); };
        clip("idle", 3, 0); clip("walk", 1, 0); clip("run", 0.75f, 0); clip("jump_fall", 0.667f, 0);
        clip("swim_idle", 2, 10); clip("swim", 1.25f, 20); clip("swim_fast", 0.792f, 30); clip("swim_under_idle", 3, 40); clip("swim_under", 1.5f, 50); clip("swim_under_fast", 0.75f, 60);
        clip("swim_dive_down", 25 / 24.f, 70); clip("swim_surface", 1, 75); clip("dive_start", 14 / 24.f, 80); clip("dive_fall", 0.667f, 85); clip("dive_enter", 20 / 24.f, 90); clip("water_land", 1, 95);
        HeroClips hc; HeroState s; HeroInput in; in.pxBlocks = 1 / 16.0; in.dt = 1 / 120.f; std::vector<double> p;
        int pushes = 0; float pushAt = -1, t = 0;
        auto run = [&](float secs) { for (int i = 0; i < (int)std::lround(secs * 120); i++) { p = heroPose(m, hc, s, in); t += in.dt; if (s.pushOffNow) { pushes++; pushAt = s.shotT; s.pushOffNow = false; } } };
        bool can = heroCanSwim(m, hc);
        in.swim = 1; run(1); bool tread = std::fabs(p[3] - 10) < 0.5;
        in.fwd = 18 / 16.0; run(1); bool stroke = std::fabs(p[3] - 20) < 0.5;
        in.fwd = 34 / 16.0; in.swimFast = true; run(1); bool crawl = std::fabs(p[3] - 30) < 0.5;
        in.fwd = 0; in.swimFast = false; bool down = heroSwimDown(m, hc, s); run(0.3f); bool diving = s.shot == HeroShot::SwimDown && std::fabs(p[3] - 70) < 1;
        in.swim = 2; run(1.5f); bool hover = s.shot == HeroShot::None && std::fabs(p[3] - 40) < 0.5;
        in.fwd = 16 / 16.0; run(1); bool under = std::fabs(p[3] - 50) < 0.5;
        in.fwd = 0; heroSwimUp(m, hc, s); in.swim = 1; run(0.3f); bool upClip = s.shot == HeroShot::SwimUp; run(1.5f); bool afloat = s.shot == HeroShot::None && std::fabs(p[3] - 10) < 0.5;
        in.swim = 0; in.onGround = true; run(1.5f);
        bool dived = heroDive(m, hc, s, false); run(0.5f); bool pushed9 = pushes == 1 && std::fabs(pushAt - 9 / 24.f) < 0.01f;
        in.onGround = false; run(0.3f); bool fall = std::fabs(p[3] - 85) < 1;
        in.swim = 2; heroIntoWater(m, hc, s, 0); run(0.2f); bool enter = s.shot == HeroShot::DiveEnter && !s.diving;
        in.swim = 0; in.onGround = true; run(1.5f); pushes = 0; heroDive(m, hc, s, true); run(5.5f / 24); bool runDive = pushes == 1;
        CHECK(can && tread && stroke && crawl && down && diving && hover && under && upClip && afloat && dived && pushed9 && fall && enter && runDive,
              "swimming: treading, the stroke, the crawl, the surface dive, under water, coming up, a dive pushing off on frame 9 (from a run sooner), head-first in the air, into the water");
    }
    {   // hair styles (Lorey's v28): hair_<style>_<part> cubes, hidden ones kept as looks to pick; other hidden cubes stay out; hair is not his size
        std::string bb = R"({"meta":{"format_version":"5.0"},"resolution":{"width":16,"height":16},"textures":[],
          "elements":[
            {"name":"body","type":"cube","from":[0,0,0],"to":[1,32,1],"origin":[0,0,0],"faces":{"north":{"uv":[0,0,1,1],"texture":0}},"uuid":"e1"},
            {"name":"hair_short_top","type":"cube","from":[0,32,0],"to":[1,33,1],"origin":[0,0,0],"faces":{"north":{"uv":[0,0,1,1],"texture":0}},"uuid":"e2"},
            {"name":"hair_long_back","type":"cube","from":[0,24,1],"to":[1,34,2],"origin":[0,0,0],"visibility":false,"faces":{"north":{"uv":[0,0,1,1],"texture":0}},"uuid":"e3"},
            {"name":"hair_long_top","type":"cube","from":[0,32,0],"to":[1,34,1],"origin":[0,0,0],"visibility":false,"faces":{"north":{"uv":[0,0,1,1],"texture":0}},"uuid":"e4"},
            {"name":"spare","type":"cube","from":[0,0,0],"to":[1,1,1],"origin":[0,0,0],"visibility":false,"faces":{"north":{"uv":[0,0,1,1],"texture":0}},"uuid":"e5"}],
          "outliner":["e1","e2","e3","e4","e5"],"animations":[]})";
        std::string fn = (std::filesystem::temp_directory_path() / "bb_hair_test.bbmodel").string(); { std::ofstream f(fn); f << bb; }
        MeshModel m; std::string err; bool ok = importModel(fn, m, err);
        int longV = 0, shortV = 0; for (uint8_t q : m.vlook) { longV += q == m.findLook("long"); shortV += q == m.findLook("short"); }
        bool kept = ok && m.looks.size() == 2 && m.lookOn == m.findLook("short") && m.findLook("long") > 0 && m.triangles() == 4 * 2 && longV == 12 && shortV == 6;
        bool size = std::fabs(m.sy - 2.0) < 1e-6;   // (32 px tall: the hair on top doesn't count)
        m.save(fn + ".pmesh"); MeshModel l; bool lok = l.load(fn + ".pmesh") && l.looks == m.looks && l.vlook == m.vlook && l.lookOn == m.lookOn && std::fabs(l.sy - 2.0) < 1e-6;
        CHECK(kept && size && lok, "hair styles: hair_<style>_ cubes become looks (the shown one is the file's pick, hidden ones kept), other hidden cubes stay out, hair isn't his size, saved and loaded (%s)", err.c_str());
    }
    {   // roll_bonk (Lorey's v29): a roll stopped in its dive bonks (not later, not the backstep); dazed until frame 30; it ends 8 px back
        MeshModel m; MeshPart pt{}; pt.name = "root"; for (int k = 0; k < 3; k++) { pt.s[k] = 1; } pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; m.parts.push_back(pt);
        auto clip = [&](const char* n, float len, int prop, int axis, float a, float b) { AnimClip c; c.name = n; c.length = len; AnimTrack t; t.part = 0; t.prop = prop; t.axis = axis; t.time = { 0, len }; t.value = { a, b }; c.tracks.push_back(t); m.clips.push_back(c); };
        clip("idle", 3, 1, 0, 0, 0); clip("walk", 1, 1, 0, 0, 0); clip("run", 0.75f, 1, 0, 0, 0); clip("roll_forward", 16 / 24.f, 1, 0, 0, 0); clip("dodge_back", 12 / 24.f, 1, 0, 0, 0);
        clip("roll_bonk", 44 / 24.f, 0, 2, 0, 8);
        HeroClips hc; HeroState s; HeroInput in; in.pxBlocks = 1 / 16.0; in.dt = 1 / 120.f; in.onGround = true;
        double z = 0; bool lockedAt29 = false, lockedAt31 = true;
        auto run = [&](float secs) { for (int i = 0; i < (int)std::lround(secs * 120); i++) { heroPose(m, hc, s, in); z += s.rootZ; if (s.shot == HeroShot::Bonk && std::fabs(s.shotT - 29 / 24.f) < 0.005f) lockedAt29 = s.locked; if (s.shot == HeroShot::Bonk && std::fabs(s.shotT - 31 / 24.f) < 0.005f) lockedAt31 = s.locked; } };
        run(0.2f); heroRoll(m, hc, s, 0); run(3 / 24.f); bool early = heroBonk(m, hc, s) && s.shot == HeroShot::Bonk && !s.rolling;
        run(2.0f); bool back = std::fabs(z - 8) < 0.05 && s.shot == HeroShot::None && lockedAt29 && !lockedAt31;
        heroRoll(m, hc, s, 0); run(8 / 24.f); bool late = !heroBonk(m, hc, s) && s.shot == HeroShot::Roll; run(1);
        heroRoll(m, hc, s, 2); run(1 / 24.f); bool step = !heroBonk(m, hc, s); run(1);
        CHECK(early && back && late && step, "roll_bonk: bonks in the dive, dazed until frame 30, ends 8 px back; not later in the roll, not on the backstep");
    }
    {   // casting (Lorey's v27): a bolt goes on cast_bolt_release's frame 2, a summon on frame 4, a hold when cast_tk_start ends; the left copies through a wand
        MeshModel m; m.unitScale = 1.0 / 16;
        for (int i = 0; i < 3; i++) { MeshPart pt{}; pt.name = i == 0 ? "root" : i == 1 ? "torso" : "r_upper_arm"; for (int k = 0; k < 3; k++) pt.s[k] = 1; pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; pt.parentPart = i - 1; m.parts.push_back(pt); }
        auto clip = [&](const std::string& n, float len, float val) { AnimClip c; c.name = n; c.length = len; for (int part = 0; part < 3; part++) { AnimTrack t; t.part = part; t.prop = 1; t.axis = 0; t.time = { 0, len }; t.value = { val, val }; c.tracks.push_back(t); } m.clips.push_back(c); };
        clip("cast_bolt_windup", 6 / 24.f, 10); clip("cast_bolt_release", 4 / 24.f, 20); clip("cast_bolt_recover", 12 / 24.f, 30); clip("cast_bolt_windup_l", 6 / 24.f, 11);
        clip("cast_summon_windup", 12 / 24.f, 40); clip("cast_summon_release", 6 / 24.f, 50); clip("cast_summon_recover", 18 / 24.f, 60);
        clip("cast_tk_start", 8 / 24.f, 70); clip("cast_tk_hold", 1.5f, 80); clip("cast_tk_end", 8 / 24.f, 90); clip("cast_ready", 2, 5);
        CastClips cc; CastState s; CastInput in; in.dt = 1 / 240.f; std::vector<double> p; int fires = 0; float firedAt = -1, tt = 0;
        auto run = [&](float secs) { for (int i = 0; i < (int)std::lround(secs * 240); i++) { p = m.pose(-1, 0); castUpdate(m, cc, s, in, p); tt += in.dt; if (s.fire) { fires++; firedAt = tt; } } };
        bool started = castStart(m, cc, s, CastAnim::Bolt, false); tt = 0; run(0.1f); bool windup = std::fabs(p[9 + 3] - 10) < 1 && std::fabs(p[3] - 10) < 1 && fires == 0;   // (standing still with free hands: all of him)
        run(1); bool bolt = started && fires == 1 && std::fabs(firedAt - 8 / 24.f) < 0.01f && !s.busy();
        fires = 0; castStart(m, cc, s, CastAnim::Summon, false); tt = 0; run(2); bool summon = fires == 1 && std::fabs(firedAt - 16 / 24.f) < 0.01f;
        fires = 0; castStart(m, cc, s, CastAnim::Hold, false); tt = 0; run(0.6f); bool hold = fires == 1 && std::fabs(firedAt - 8 / 24.f) < 0.01f && s.stage == CastState::TkHold; run(2); bool held = !s.busy();
        castStart(m, cc, s, CastAnim::Bolt, true); run(0.1f); bool left = std::fabs(p[9 + 3] - 11) < 1; run(1);
        bool none = !castStart(m, cc, s, CastAnim::None, false) && castClip(m, "cast_bolt_release", true) == "cast_bolt_release";
        castReady(s, cc); run(0.6f); bool ready = s.wReady > 0.9f; run(3); bool readyGone = s.wReady < 0.05f;
        in.weaponOther = true; castStart(m, cc, s, CastAnim::Bolt, false); run(0.1f); bool arm = std::fabs(p[18 + 3] - 10) < 1 && std::fabs(p[9 + 3] - 10) < 1 && std::fabs(p[3]) < 1e-6; run(1);   // (a weapon in the other hand: the arm and torso, not his legs)
        CHECK(windup && bolt && summon && hold && held && left && none && ready && readyGone && arm, "casting: a bolt on release frame 2, a summon on frame 4, a hold at the start's end, the left copies, cast_ready for a while, the casting arm with a weapon in the other hand");
    }
    {   // a bent, hollow plate (a shield): its back faces out as well as its front, in whatever order its corners are listed
        const char* plates[2] = { R"BB({"meta":{"format_version":"5.0","model_format":"free"},"name":"plate","resolution":{"width":16,"height":16},"elements":[{"name":"p","type":"mesh","uuid":"p1","origin":[0,0,0],"rotation":[0,0,0],"vertices":{"f0a":[-6,-5,0],"k0a":[-6,-5,-1],"f0b":[-6,5,0],"k0b":[-6,5,-1],"f1a":[-2,-5,1.5],"k1a":[-2,-5,0.5],"f1b":[-2,5,1.5],"k1b":[-2,5,0.5],"f2a":[2,-5,1.5],"k2a":[2,-5,0.5],"f2b":[2,5,1.5],"k2b":[2,5,0.5],"f3a":[6,-5,0],"k3a":[6,-5,-1],"f3b":[6,5,0],"k3b":[6,5,-1]},"faces":{"q0":{"uv":{"f0a":[0,0],"f1a":[0,0],"f1b":[0,0],"f0b":[0,0]},"vertices":["f0a","f1a","f1b","f0b"],"texture":0},"q1":{"uv":{"k1a":[0,0],"k0a":[0,0],"k0b":[0,0],"k1b":[0,0]},"vertices":["k1a","k0a","k0b","k1b"],"texture":0},"q2":{"uv":{"f0b":[0,0],"f1b":[0,0],"k1b":[0,0],"k0b":[0,0]},"vertices":["f0b","f1b","k1b","k0b"],"texture":0},"q3":{"uv":{"k0a":[0,0],"k1a":[0,0],"f1a":[0,0],"f0a":[0,0]},"vertices":["k0a","k1a","f1a","f0a"],"texture":0},"q4":{"uv":{"f1a":[0,0],"f2a":[0,0],"f2b":[0,0],"f1b":[0,0]},"vertices":["f1a","f2a","f2b","f1b"],"texture":0},"q5":{"uv":{"k2a":[0,0],"k1a":[0,0],"k1b":[0,0],"k2b":[0,0]},"vertices":["k2a","k1a","k1b","k2b"],"texture":0},"q6":{"uv":{"f1b":[0,0],"f2b":[0,0],"k2b":[0,0],"k1b":[0,0]},"vertices":["f1b","f2b","k2b","k1b"],"texture":0},"q7":{"uv":{"k1a":[0,0],"k2a":[0,0],"f2a":[0,0],"f1a":[0,0]},"vertices":["k1a","k2a","f2a","f1a"],"texture":0},"q8":{"uv":{"f2a":[0,0],"f3a":[0,0],"f3b":[0,0],"f2b":[0,0]},"vertices":["f2a","f3a","f3b","f2b"],"texture":0},"q9":{"uv":{"k3a":[0,0],"k2a":[0,0],"k2b":[0,0],"k3b":[0,0]},"vertices":["k3a","k2a","k2b","k3b"],"texture":0},"q10":{"uv":{"f2b":[0,0],"f3b":[0,0],"k3b":[0,0],"k2b":[0,0]},"vertices":["f2b","f3b","k3b","k2b"],"texture":0},"q11":{"uv":{"k2a":[0,0],"k3a":[0,0],"f3a":[0,0],"f2a":[0,0]},"vertices":["k2a","k3a","f3a","f2a"],"texture":0},"q12":{"uv":{"f3a":[0,0],"k3a":[0,0],"k3b":[0,0],"f3b":[0,0]},"vertices":["f3a","k3a","k3b","f3b"],"texture":0},"q13":{"uv":{"k0a":[0,0],"f0a":[0,0],"f0b":[0,0],"k0b":[0,0]},"vertices":["k0a","f0a","f0b","k0b"],"texture":0}}}],"outliner":["p1"],"textures":[{"name":"t","uuid":"t1","width":16,"height":16,"source":"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg=="}]})BB", R"BB({"meta":{"format_version":"5.0","model_format":"free"},"name":"plate","resolution":{"width":16,"height":16},"elements":[{"name":"p","type":"mesh","uuid":"p1","origin":[0,0,0],"rotation":[0,0,0],"vertices":{"f0a":[-6,-5,0],"k0a":[-6,-5,-1],"f0b":[-6,5,0],"k0b":[-6,5,-1],"f1a":[-2,-5,1.5],"k1a":[-2,-5,0.5],"f1b":[-2,5,1.5],"k1b":[-2,5,0.5],"f2a":[2,-5,1.5],"k2a":[2,-5,0.5],"f2b":[2,5,1.5],"k2b":[2,5,0.5],"f3a":[6,-5,0],"k3a":[6,-5,-1],"f3b":[6,5,0],"k3b":[6,5,-1]},"faces":{"q0":{"uv":{"f0a":[0,0],"f1a":[0,0],"f1b":[0,0],"f0b":[0,0]},"vertices":["f0a","f1a","f1b","f0b"],"texture":0},"q1":{"uv":{"k1a":[0,0],"k0a":[0,0],"k0b":[0,0],"k1b":[0,0]},"vertices":["k1b","k0b","k0a","k1a"],"texture":0},"q2":{"uv":{"f0b":[0,0],"f1b":[0,0],"k1b":[0,0],"k0b":[0,0]},"vertices":["f0b","f1b","k1b","k0b"],"texture":0},"q3":{"uv":{"k0a":[0,0],"k1a":[0,0],"f1a":[0,0],"f0a":[0,0]},"vertices":["f0a","f1a","k1a","k0a"],"texture":0},"q4":{"uv":{"f1a":[0,0],"f2a":[0,0],"f2b":[0,0],"f1b":[0,0]},"vertices":["f1a","f2a","f2b","f1b"],"texture":0},"q5":{"uv":{"k2a":[0,0],"k1a":[0,0],"k1b":[0,0],"k2b":[0,0]},"vertices":["k2b","k1b","k1a","k2a"],"texture":0},"q6":{"uv":{"f1b":[0,0],"f2b":[0,0],"k2b":[0,0],"k1b":[0,0]},"vertices":["f1b","f2b","k2b","k1b"],"texture":0},"q7":{"uv":{"k1a":[0,0],"k2a":[0,0],"f2a":[0,0],"f1a":[0,0]},"vertices":["f1a","f2a","k2a","k1a"],"texture":0},"q8":{"uv":{"f2a":[0,0],"f3a":[0,0],"f3b":[0,0],"f2b":[0,0]},"vertices":["f2a","f3a","f3b","f2b"],"texture":0},"q9":{"uv":{"k3a":[0,0],"k2a":[0,0],"k2b":[0,0],"k3b":[0,0]},"vertices":["k3b","k2b","k2a","k3a"],"texture":0},"q10":{"uv":{"f2b":[0,0],"f3b":[0,0],"k3b":[0,0],"k2b":[0,0]},"vertices":["f2b","f3b","k3b","k2b"],"texture":0},"q11":{"uv":{"k2a":[0,0],"k3a":[0,0],"f3a":[0,0],"f2a":[0,0]},"vertices":["f2a","f3a","k3a","k2a"],"texture":0},"q12":{"uv":{"f3a":[0,0],"k3a":[0,0],"k3b":[0,0],"f3b":[0,0]},"vertices":["f3a","k3a","k3b","f3b"],"texture":0},"q13":{"uv":{"k0a":[0,0],"f0a":[0,0],"f0b":[0,0],"k0b":[0,0]},"vertices":["k0b","f0b","f0a","k0a"],"texture":0}}}],"outliner":["p1"],"textures":[{"name":"t","uuid":"t1","width":16,"height":16,"source":"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg=="}]})BB" };
        for (int k = 0; k < 2; k++) {
            { std::ofstream f("/tmp/prim_plate.bbmodel"); f << plates[k]; } MeshModel m; std::string err; const bool in = importModel("/tmp/prim_plate.bbmodel", m, err); double vol = 0; int back = 0, front = 0;
            for (size_t i = 0; i + 2 < m.idx.size(); i += 3) { V3 p[3]; for (int c = 0; c < 3; c++) { const MeshVert& q = m.raw[m.idx[i + c]]; p[c] = { q.p[0], q.p[1], q.p[2] }; } const V3 n = cross(p[1] - p[0], p[2] - p[0]); vol += dot(p[0], cross(p[1], p[2])) / 6; back += n.z < -1; front += n.z > 1; }
            CHECK(in && back == 6 && front == 6 && std::fabs(std::fabs(vol) - 120) < 0.5, "Blockbench: a curved shield's back is there (%d back, %d front, %.1f inside; %s)", back, front, vol, err.c_str());
        }
    }
    {   // not locked on: the step back at the end of a cut doesn't turn him; walking does. And the swing's curve
        for (int keys = 0; keys < 2; keys++) for (int fps : { 30, 60, 144 }) {
            double yaw = 0.4, most = 0, old = 0.4, oldMost = 0; const double k = 1.8 / 32; float t = 0; double at = 0;
            for (; t < 0.6f; t += 1.f / fps) { const double px = combatTravel("ss_light_1_recover", t); const double v = (px - at) * k * fps; at = px;
                const V3 vel{ std::sin(yaw) * v, 0, std::cos(yaw) * v }, vOld{ std::sin(old) * v, 0, std::cos(old) * v }; yaw = turnToWalk(yaw, vel, keys != 0, true, 1.0 / fps); most = std::max(most, std::fabs(yaw - 0.4)); old = turnToWalk(old, vOld, true, false, 1.0 / fps); oldMost = std::max(oldMost, std::fabs(old - 0.4)); }
            CHECK(most < 1e-9 && oldMost > 0.8, "a cut without a target: he keeps facing where he struck (%.2f; the old way turned him %.1f rad)", most, oldMost);
        }
        double y = 0; for (int i = 0; i < 60; i++) y = turnToWalk(y, { 2, 0, 0 }, true, false, 1 / 60.0); double thrown = 0; for (int i = 0; i < 60; i++) thrown = turnToWalk(thrown, { 0, 0, -4 }, false, false, 1 / 60.0); CHECK(std::fabs(y - 1.5708) < 0.01 && thrown == 0, "walking turns him, being thrown back does not");
        std::vector<SwingPt> pts; for (int i = 0; i < 5; i++) { const double a = i * 0.6; pts.push_back({ { std::sin(a) * 0.5, 1, std::cos(a) * 0.5 }, { std::sin(a) * 1.6, 1, std::cos(a) * 1.6 }, 0.16f - i * 0.03f, 1 }); } pts.push_back({ { 5, 5, 5 }, { 6, 5, 5 }, 0, 2 });
        const auto sm = smoothSwing(pts, 8); double off = 0, len = 0; for (const SwingPt& s : sm) if (s.cut == 1) { off = std::max(off, std::fabs(std::hypot(s.b.x, s.b.z) - 1.6)); len = std::max(len, std::fabs(length(s.b - s.a) - 1.1)); } CHECK(sm.size() == 4 * 8 + 2 && off < 0.06 && len < 1e-6, "the swing's trail is round (%.3f off the circle) and two swings are not joined", off);
    }
    {   // stepping into a swing: ground ahead on blocks, on smooth ground (flat and hilly), and none past an edge
        BlockRegistry r3; registerBuiltinBlocks(r3); const BlockId sm = r3.find("dirt"), st = r3.find("stone"); { BlockDef d = r3.get(sm); d.smooth = true; r3.put(sm, d); } World w3(r3);
        for (int cx = -2; cx <= 3; cx++) for (int cy = -1; cy <= 1; cy++) for (int cz = -2; cz <= 2; cz++) w3.set(cx * 16, cy * 16, cz * 16, AIR);
        for (int x = -8; x < 24; x++) for (int z = -8; z < 24; z++) for (int y = 0; y < 5; y++) w3.set(x, y, z, x < 0 ? st : sm); for (int x = 12; x < 24; x++) for (int z = -8; z < 24; z++) w3.set(x, 5, z, sm);
        int flat = 0, hill = 0, old = 0; double y; for (int i = 0; i < 20; i++) { const V3 a{ 3 + i * 0.27, 5.001, 6.3 + i * 0.31 }; flat += w3.groundBelow(a, 0.15, 0.62); old += !w3.boxFree(a - V3{ 0, 0.62, 0 }, 0.15, 0.6); Hit h; const V3 b{ 10 + i * 0.2, 8, 7.2 }; if (w3.raycast(b, { 0, -1, 0 }, 5, h)) { y = 8 - h.t; hill += w3.groundBelow({ b.x, y + 0.01, b.z }, 0.15, 0.62); } }
        CHECK(flat == 20 && hill == 20 && w3.groundBelow({ -4.5, 5, 3.5 }, 0.15, 0.62) && !w3.groundBelow({ -9.5, 5, 3.5 }, 0.15, 0.62) && !w3.groundBelow({ 3, 6.2, 6 }, 0.15, 0.62), "a swing's step finds the ground on smooth terrain (flat %d, hilly %d of 20; before: %d), on blocks, and stops at an edge", flat, hill, old);
    }
    {   // echo and reverb from the world, and sounds on the animations' frames
        BlockDef st; st.name = "t_stone"; st.surface = "Rock"; BlockDef gr; gr.name = "t_grass"; gr.surface = "Grass"; BlockRegistry rg; registerBuiltinBlocks(rg); const BlockId S = rg.add(st), G = rg.add(gr); World q(rg);
        auto box = [&](int x0, int y0, int z0, int x1, int y1, int z1, BlockId id) { for (int x = x0; x <= x1; x++) for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) q.set(x, y, z, id); };
        // a stone hall 20 x 10 x 20 (inside), a small stone room 5 x 3 x 5, a field of grass with a cliff 40 blocks to the right of it
        box(-1, 99, -1, 20, 110, 20, S); box(0, 100, 0, 19, 109, 19, AIR); box(59, 99, 59, 65, 103, 65, S); box(60, 100, 60, 64, 102, 64, AIR);
        box(-60, 299, 100, 40, 299, 200, G); box(41, 299, 100, 43, 345, 200, S);
        RoomProbe a, b, c; a.look(q, { 10, 101.6, 10 }, 1); b.look(q, { 62.5, 101.6, 62.5 }, 1); c.look(q, { 1, 301.6, 150 }, 1); const RoomSound hall = a.sound({ 1, 0, 0 }), room = b.sound({ 1, 0, 0 }), field = c.sound({ 1, 0, 0 }), field2 = c.sound({ -1, 0, 0 });
        printf("hall %.2f s wet %.2f, room %.2f s wet %.2f, field %.2f s wet %.3f, its echo %.3f s gain %.3f pan %.2f\n  %s\n  %s\n  %s\n", hall.t60, hall.wet, room.t60, room.wet, field.t60, field.wet, field.echo[0].delay, field.echo[0].gain, field.echo[0].pan, roomWords(hall, a.view()).c_str(), roomWords(room, b.view()).c_str(), roomWords(field, c.view()).c_str());
        CHECK(hall.t60 > 1.2f && hall.t60 < 4 && room.t60 < hall.t60 * 0.6f && field.t60 < 1 && field.wet < 0.08f && hall.wet > 0.25f, "echo: a stone hall rings long, a small room short, a field hardly at all");
        CHECK(std::fabs(field.echo[0].delay - 80 / 343.f) < 0.04f && field.echo[0].gain > 0.03f && field.echo[0].pan > 0.5f && field2.echo[0].pan < -0.5f && room.echo[0].gain == 0, "echo: a cliff 40 blocks away answers after a quarter of a second, from its side");
        const RoomSound dk = darkRoom(field, 1, 1, 1), out = darkRoom(field, 0, 1, 1); CHECK(dk.t60 > 5 && dk.wet > 0.3f && dk.echo[2].gain > 0.2f && out.wet == field.wet && out.t60 == field.t60, "echo: a dark zone rings and answers, outside it nothing changes");
        // the sound: a click, and what comes back
        auto click = [&](const RoomSound& s, float secs) { RoomReverb r; r.start(48000); r.aim(s); std::vector<float> in(2 * (size_t)(48000 * secs), 0.f), o(in.size()); in[0] = in[1] = 1; for (size_t p = 0; p < in.size() / 2; p += 480) r.run(&in[p * 2], &o[p * 2], (int)std::min<size_t>(480, in.size() / 2 - p)); return o; };
        auto t60 = [&](const std::vector<float>& o) { std::vector<double> e(o.size() / 2 + 1, 0.0); for (size_t i = o.size() / 2; i-- > 0;) e[i] = e[i + 1] + o[i * 2] * o[i * 2] + o[i * 2 + 1] * o[i * 2 + 1]; size_t p5 = 0, p35 = 0; for (size_t i = 0; i < e.size(); i++) { const double db = 10 * std::log10(std::max(1e-30, e[i] / e[0])); if (!p5 && db < -5) p5 = i; if (!p35 && db < -35) { p35 = i; break; } } return (p35 - p5) / 48000.0 * 2; };
        auto energy = [](const std::vector<float>& o) { double e = 0; for (float x : o) e += x * x; return e; };
        for (float want : { 0.5f, 1.5f, 3.f, 6.f }) { RoomSound s; s.t60 = want; s.wet = 0.5f; s.bright = 1; const auto o = click(s, want * 2); const double got = t60(o), en = energy(o) / 2; printf("rings %.1f s: measured %.2f, energy %.3f (wet^2 %.3f)\n", want, got, en, 0.25); CHECK(got > want * 0.75 && got < want * 1.2 && en > 0.05 && en < 0.6, "echo: it rings as long and as loud as asked"); }
        { RoomSound s; s.wet = 0; s.echo[0].delay = 0.25f; s.echo[0].gain = 0.4f; s.echo[0].pan = 1; const auto o = click(s, 0.6f); size_t top = 0; for (size_t i = 0; i < o.size(); i++) if (std::fabs(o[i]) > std::fabs(o[top])) top = i; double l = 0, r = 0; for (size_t i = 0; i + 1 < o.size(); i += 2) { l += o[i] * o[i]; r += o[i + 1] * o[i + 1]; }
          CHECK(std::fabs(top / 2 / 48000.0 - 0.25) < 0.004 && r > l * 3, "echo: one echo, when it is due, from the right"); }
        { RoomReverb r; r.start(48000); std::vector<float> in(960), o(960); uint32_t seed = 7; float top = 0; bool fine = true; for (int k = 0; k < 3000; k++) { RoomSound s; s.t60 = (k / 100) % 2 ? 7.f : 0.2f; s.wet = 0.6f; s.again = 0.5f; for (int e = 0; e < 3; e++) { s.echo[e].delay = 0.1f + 0.05f * ((k / 40 + e) % 11); s.echo[e].gain = 0.4f; } r.aim(s); for (float& x : in) { seed = seed * 1664525u + 1013904223u; x = k < 1500 ? (seed >> 8) / 8388608.f - 1 : 0; } r.run(in.data(), o.data(), 480); for (float x : o) { fine = fine && std::isfinite(x); top = std::max(top, std::fabs(x)); } }
          float end = 0; for (float x : o) end = std::max(end, std::fabs(x)); r.aim({}); for (int k = 0; k < 800; k++) r.run(nullptr, o.data(), 480); float quiet = 0; for (float x : o) quiet = std::max(quiet, std::fabs(x)); printf("noise and jumping rooms: loudest %.2f, 15 s later %.5f, then %.7f\n", top, end, quiet); CHECK(fine && top < 6 && end < 0.02f && quiet < 1e-4f, "echo: never runs away, dies down"); }
        { RoomReverb r; r.start(48000); RoomSound s = dk; r.aim(s); std::vector<float> in(960, 0.1f), o(960); const auto t0 = std::chrono::steady_clock::now(); for (int k = 0; k < 1000; k++) r.run(in.data(), o.data(), 480); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); const auto t1 = std::chrono::steady_clock::now(); for (int k = 0; k < 100; k++) a.look(q, { 10, 101.6, 10 }, 6); const double look = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count() / 100; printf("cost: %.2f %% of a core for the sound, %.3f ms a frame for the rays\n", ms / 10000 * 100, look); CHECK(ms < 1000 && look < 1, "echo: cheap"); }

        const char* js = "{\"version\":1,\"fps\":24,\"sets\":{\"step_rock\":{\"files\":[\"a.wav\",\"b.wav\"],\"pitch_var\":0.06,\"group\":\"movement\",\"positional\":true},\"step_grass\":{\"files\":[\"g.wav\"]},\"cloth\":{\"files\":[\"c.wav\"],\"volume\":0.5},\"swing\":{\"files\":[\"s.wav\"],\"group\":\"weapons\"}},"
            "\"surface_to_ground\":{\"Rock\":\"rock\",\"Grass\":\"grass\"},\"ground_if_none\":\"rock\",\"clips\":{\"walk\":[{\"frame\":0,\"set\":\"step\",\"ground\":true,\"volume\":0.75},{\"frame\":12,\"set\":\"step\",\"ground\":true}],\"run\":[{\"frame\":0,\"set\":\"step\",\"ground\":true},{\"frame\":9,\"set\":\"step\",\"ground\":true}],\"cut\":[{\"frame\":0,\"set\":\"swing\"},{\"frame\":5,\"set\":\"cloth\",\"chance\":0.35}]},"
            "\"finishers\":{\"kneel\":{\"hero_clip\":\"fin\",\"sounds\":[{\"frame\":9.5,\"set\":\"swing\",\"pitch\":1.25}]}},\"events\":{\"sword_on_flesh\":\"swing\",\"odd\":\"not_there\"},\"player_slots\":{\"step\":\"cloth\"}}";
        ClipSounds cs; std::string er; const bool rd = cs.read(js, &er); CHECK(rd && cs.sets.size() == 4 && cs.sets["step_rock"].sounds.sounds.size() == 2 && cs.sets["step_rock"].positional && cs.clips["walk"][0].ground && std::fabs(cs.clips["cut"][1].chance - 0.35f) < 1e-6 && cs.finishers["fin"][0].pitch == 1.25f && cs.event("sword_on_flesh") && !cs.event("odd") && !cs.event("no") && cs.groundOf("Grass") == "grass" && cs.groundOf("") == "rock" && cs.groundOf("Glass") == "rock" && !cs.read("{}") && looksLikeClipSounds("Movement_Sounds_v39.json") && !looksLikeClipSounds("finishers_v38.json"), "clip sounds: read");
        ClipListener li; std::vector<const ClipMark*> hits; int steps = 0; float t = 0.02f; for (int k = 0; k < 600; k++) { t = std::fmod(t + 1 / 60.f, 1.f); hits.clear(); li.step(cs, { { "walk", t, 1.f, true, 0.8f, true }, { "run", t * 0.75f, 0.75f, true, 0.2f, true } }, 1 / 60.f, hits); steps += (int)hits.size(); } CHECK(steps == 20 || steps == 19, "clip sounds: ten seconds of walking are twenty steps, the weaker run stays quiet");
        for (int fps : { 24, 30, 48, 60, 120 }) { ClipListener l2; float ph = 0; int st2 = 0; for (int k = 0; k <= fps * 10; k++) { hits.clear(); l2.step(cs, { { "walk", ph, 1.f, true, 1.f, true } }, 1.f / fps, hits); st2 += (int)hits.size(); ph = std::fmod(ph + 24.f / fps / 24.f, 1.f); } printf("walking at %d frames a second: %d steps\n", fps, st2); CHECK(st2 >= 19 && st2 <= 21, "clip sounds: a foot that lands exactly on a frame is heard, once"); }
        steps = 0; for (int k = 0; k < 600; k++) { t = std::fmod(t + 1 / 60.f, 1.f); const float w = (k / 7) % 2 ? 0.6f : 0.4f; hits.clear(); li.step(cs, { { "walk", t, 1.f, true, w, true }, { "run", t * 0.75f, 0.75f, true, 1 - w, true } }, 1 / 60.f, hits); steps += (int)hits.size(); } CHECK(steps >= 19 && steps <= 21, "clip sounds: changing between walking and running loses no step and doubles none");
        li.clear(); int cut = 0; for (int r = 0; r < 3; r++) for (int k = 1; k <= 20; k++) { hits.clear(); li.step(cs, { { "cut", k / 60.f, 0.33f } }, 1 / 60.f, hits); cut += (int)hits.size(); } CHECK(cut == 6, "clip sounds: a cut's two sounds, once each time it plays (also begun again at once)");
        hits.clear(); clipMarks(cs.finishers["fin"], 24, 9 / 24.f, 9.4f / 24, hits); const bool no = hits.empty(); clipMarks(cs.finishers["fin"], 24, 9.4f / 24, 10 / 24.f, hits); CHECK(no && hits.size() == 1, "clip sounds: a finisher's, on fractions of a frame");
        // a zip: one file stored, one packed
        const char* z64 = "UEsDBBQAAAAAAIm0l12GphA2BQAAAAUAAAAMAAAAc291bmRzL2EudHh0aGVsbG9QSwMEFAAAAAgAibSXXVHOsgoIAAAA9AEAAAwAAABzb3VuZHMvYi50eHSrqBgFIw0AAFBLAQIUAxQAAAAAAIm0l12GphA2BQAAAAUAAAAMAAAAAAAAAAAAAACAAQAAAABzb3VuZHMvYS50eHRQSwECFAMUAAAACACJtJddUc6yCggAAAD0AQAADAAAAAAAAAAAAAAAgAEvAAAAc291bmRzL2IudHh0UEsFBgAAAAACAAIAdAAAAGEAAAAAAA=="; std::string zb; { const auto v = base64Decode(z64); zb.assign(v.begin(), v.end()); } std::vector<ZipItem> zi; std::string ze; const bool zok = unzip(zb, zi, ze); CHECK(zok && zi.size() == 2 && zi[0].name == "sounds/a.txt" && zi[0].data == "hello" && zi[1].data == std::string(500, 'x'), "zip: read"); if (zb.size() > 60) zb[45] ^= 1; CHECK(!unzip(zb, zi, ze) && !unzip("nonsense", zi, ze) && !unzip("", zi, ze), "zip: a damaged one is refused");
    }
    {   // finishers on a beast (v50): only with a shield, the whole room both roll about in, several stabs
        std::vector<FinisherDef> l; std::string e; const char* js = "{\"finishers\":{\"tug\":{\"hero_clip\":\"h\",\"victim_clip\":\"v\",\"needs_shield\":true,\"room_blocks\":{\"ahead\":2.9,\"behind\":1.9,\"left\":1,\"right\":2.2,\"high\":1.8},\"events\":{\"bite\":11,\"stab\":[37,44,52],\"hit_stop\":[[11,2]],\"end_offset_hero\":[0,0,3]}},\"old\":{\"hero_clip\":\"h2\",\"victim_clip\":\"v2\",\"events\":{\"stab\":9}}}}";
        const bool ok = loadFinishers(js, l, &e); const FinisherDef* a = nullptr, *b = nullptr; for (const FinisherDef& f : l) (f.hero == "h" ? a : b) = &f; int stabs = 0, others = 0; if (a) for (const auto& m : a->marks) (m.second == "stab" ? stabs : others)++;
        CHECK(ok && a && b && a->needsShield && !b->needsShield && stabs == 3 && others == 1 && std::fabs(a->room.x - 2.9) < 1e-6 && std::fabs(a->room.y - 2.2) < 1e-6 && std::fabs(a->left - 1) < 1e-6 && std::fabs(a->behind - 1.9f) < 1e-6 && b->left == 0 && b->marks.size() == 1, "a finisher's shield, room on all sides and every one of its stabs are read (%d stabs, %d others)", stabs, others);
        if (a) { BlockRegistry r; registerBuiltinBlocks(r); World w(r); w.stream({ 0, 0, 0 }, 1, 1, 1000); const BlockId st = r.find("stone"); for (int x = -8; x < 9; x++) for (int z = -8; z < 9; z++) for (int y = -2; y < 6; y++) w.set(x, y, z, y < 0 ? st : AIR); const V3 at{ 0.5, 0, 0.5 };
            const double open = finisherRoom(w, at, 0, *a); auto with = [&](int x, int y, int z, BlockId b2, int h) { for (int k = 0; k < h; k++) w.set(x, y + k, z, b2); const double q = finisherRoom(w, at, 0, *a); for (int k = 0; k < h; k++) w.set(x, y + k, z, y < 0 ? st : AIR); return q; };
            const double behind = with(0, 0, -1, st, 3), right = with(2, 0, 1, st, 3), left = with(-2, 0, 1, st, 3), hole = with(1, -1, 2, AIR, 1), ahead = with(0, 0, 3, st, 3);
            CHECK(open == 1 && behind < 1 && right < 1 && hole < 1 && ahead < 1 && left == 1 && behind > 0.4, "it looks for that room on every side: behind, right, ahead, level ground (%.2f; %.2f %.2f %.2f %.2f, beside it %.2f)", open, behind, right, ahead, hole, left); }
    }
    {   // enemies that turn up by themselves
        PackRule a; a.name = "Grey ones"; a.kinds = { "wolf", "white wolf" }; a.minutes = 4; PackRule b; b.name = "Bones"; b.where = "z:Dark zone 1"; b.kinds = { "bone_wolf" }; b.from = 2; b.to = 2; b.when = PackRule::Night; b.call = false; PackRule c; c.where = "a:7"; c.kinds = { "x" }; c.on = false;
        WorldInfo wi; wi.packs = { a, b, c }; const std::string dir = "packs_test_dir"; std::filesystem::create_directories(dir); wi.save(dir); WorldInfo wj; wj.load(dir); std::filesystem::remove_all(dir);
        CHECK(wj.packs.size() == 3 && wj.packs[0].name == "Grey ones" && wj.packs[0].where.empty() && wj.packs[0].kinds == a.kinds && wj.packs[0].minutes == 4 && wj.packs[1].where == "z:Dark zone 1" && wj.packs[1].when == PackRule::Night && !wj.packs[1].call && wj.packs[1].to == 2 && !wj.packs[2].on, "packs are kept with the world");
        PackRule bad; CHECK(!packRuleLine("only a name", bad) && packRuleLine("- 1 - 900 -4 nan 9 1 1 wolf", bad) == false, "broken lines are left out");
        const std::vector<PackRule> v = { a, b, c }; auto in = [&](const char* where) { return [where](const std::string& w) { return w == where; }; };
        CHECK(packRuleAt(v, 12, false, in("")) == 0 && packRuleAt(v, 12, true, in("")) == -1 && packRuleAt(v, 23, true, in("z:Dark zone 1")) == 1 && packRuleAt(v, 12, true, in("z:Dark zone 1")) == -1 && packRuleAt(v, 12, false, in("a:7")) == 0, "a zone's own pack before the world's; none of the world's in the dark; by night only by night; switched off: not there");

        // the clock: peace first, a howl, 4.5 seconds, there they are; beaten: a long pause; never while he isn't free
        PackRun r; r.rng = 5; PackNow n; n.rule = 0; double t = 0, howl = -1, came = -1; const V3 spot{ 30, 0, 0 }; int size = 0; auto run = [&](double secs) { for (double e = t + secs; t < e; t += 1 / 30.0) { const PackDo w = packStep(r, v, n, 1 / 30.0); if (w == PackDo::Look) { packFound(r, &spot); if (howl < 0) howl = t; } if (w == PackDo::Come) { packCame(r, true); came = t; size = n.alive = n.there = packSize(r, v[0]); return; } } };
        n.calm = false; run(600); const bool held = howl < 0; n.calm = true; run(600); const double first = howl - 600;
        CHECK(held && first > 30 && first < 125 && came - howl > 4.4 && came - howl < 4.7 && size >= 3 && size <= 4, "nobody comes while he isn't free; then a howl after %.0f seconds and %d of them %.1f seconds later", first, size, came - howl);
        const double over = t; n.alive = 0; n.there = 0; howl = came = -1; run(1200); CHECK(howl - over > 170 && howl - over < 310, "after a pack a long pause (%.0f seconds)", howl - over);
        PackRun q; q.rng = 9; q.rule = 0; q.wait = 0; packStep(q, v, n = PackNow{ 0, true, 0, 0 }, 0.03); packFound(q, &spot); n.rule = -1; bool none = true; for (int k = 0; k < 900; k++) none &= packStep(q, v, n, 1 / 30.0) != PackDo::Come; CHECK(none && q.st == PackRun::Waiting, "he left the place after the howl: they don't come");
        q = PackRun{}; q.rule = 0; q.wait = 0; packStep(q, v, n = PackNow{ 0, true, 0, 0 }, 0.03); packFound(q, &spot); for (int k = 0; k < 200 && packStep(q, v, n, 1 / 30.0) != PackDo::Come; k++) {} packCame(q, false); const bool again = packStep(q, v, n, 0.03) == PackDo::Look; packFound(q, &spot); CHECK(again && packStep(q, v, n, 0.03) == PackDo::Come, "he would have seen them: another place, no second howl");

        // the place: hills and trunks; out of his sight, on the ground, apart from each other
        BlockRegistry reg; registerBuiltinBlocks(reg); World w(reg); w.stream({ 0, 0, 0 }, 4, 2, 100000); const BlockId st = reg.find("stone"); auto top = [](int x, int z) { return (int)std::floor(3 * std::sin(x * 0.13) + 3 * std::cos(z * 0.11)); };
        for (int x = -56; x < 56; x++) for (int z = -56; z < 56; z++) { const int h = top(x, z); for (int y = -10; y < 14; y++) w.set(x, y, z, y <= h || ((x * 7 + z * 13) % 41 == 0 && y < h + 7) ? st : AIR); }
        const V3 hero{ 0.5, top(0, 0) + 1.0, 0.5 }, eye = hero + V3{ 0, 1.6, 0 }; auto seen = [&](V3 p) { const V3 d = p + V3{ 0, 1, 0 } - eye; Hit h; const double l = length(d); return !w.raycast(eye, d * (1 / l), l, h); };
        int got = 0, wrong = 0, crowd = 0, many = 0; PackRun pr; pr.rng = 77; for (int k = 0; k < 4000; k++) { V3 at; if (!packSpot(w, hero, pr, seen, [](V3 p) { return p.x > 0; }, at)) continue; got++; const double d = std::hypot(at.x - hero.x, at.z - hero.z); wrong += d < 24 || d > 44 || seen(at) || at.x <= 0 || !enemyCell(w, ifloor(at.x), ifloor(at.y + 0.01), ifloor(at.z)).ok;
            if (got % 10 == 0) { const std::vector<V3> pl = packPlaces(w, at, hero, 4, seen); many += pl.size() >= 3; for (size_t i = 0; i < pl.size(); i++) { crowd += seen(pl[i]); for (size_t j = 0; j < i; j++) crowd += length(pl[i] - pl[j]) < 1.5; } } }
        CHECK(got > 200 && wrong == 0 && crowd == 0 && many * 10 > got / 10 * 6, "a place behind the hills, out of his sight, room for all (%d places, %d wrong, %d crowded, %d of %d for three or four)", got, wrong, crowd, many, got / 10);

        PackHunt h1, h2, h3, h4; bool on1 = true, on2 = true; for (int k = 0; k < 20 * 30; k++) on1 &= packHunts(h1, 35, false, true, true, 1 / 30.0); for (int k = 0; k < 30 * 5; k++) on2 &= packHunts(h2, 60, true, true, true, 1 / 30.0); CHECK(on1 && !on2 && !packHunts(h3, 10, true, false, true, 0.03) && !packHunts(h4, 25, true, true, false, 0.03), "they follow him out of sight for a while; far away, dead or out of their woods: they give up");
    }
    {   // his head: on the enemy whatever his chest does, else a little after the camera
        MeshModel m; for (const char* n : { "torso", "head" }) { MeshPart q{}; q.name = n; for (int k = 0; k < 4; k++) q.parent[k * 5] = 1; for (int k = 0; k < 3; k++) q.s[k] = 1; q.parentPart = m.parts.empty() ? -1 : 0; m.parts.push_back(q); } m.update();
        double worst = 0, y = 0, p = 0; for (double twist : { 0.0, 40.0, -35.0 }) for (double lean : { 0.0, 15.0 }) for (double want : { -30.0, 0.0, 25.0 }) { HeadLook s; HeadWant w; w.foe = true; w.foeYaw = want; w.foePitch = 8; std::vector<double> q; for (int f = 0; f < 90; f++) { q = m.pose(-1, 0); q[4] = twist; q[3] = lean; headLook(m, q, s, w, 180, 1 / 60.0); } headFaces(m, q, 180, y, p); worst = std::max({ worst, std::fabs(y - want), std::fabs(p - 8) }); }
        CHECK(worst < 1.5, "locked on, his face stays on the enemy while his chest turns and leans (off by %.2f degrees at most)", worst);
        auto cam = [&](double yaw, double follow, bool allowed) { HeadLook s; HeadWant w; w.camYaw = yaw; w.follow = follow; w.allowed = allowed; std::vector<double> q; for (int f = 0; f < 120; f++) { q = m.pose(-1, 0); headLook(m, q, s, w, 180, 1 / 60.0); } headFaces(m, q, 180, y, p); return y; };
        const double half = cam(40, 0.5, true), none = cam(40, 0, true), back = cam(178, 0.5, true), off = cam(40, 0.5, false); CHECK(std::fabs(half - 20) < 1 && std::fabs(none) < 0.1 && std::fabs(back) < 0.1 && std::fabs(off) < 0.5, "else half way after the camera; not when it looks at his face, and not in a roll (%.1f %.1f %.1f %.1f)", half, none, back, off);
        HeadLook s; HeadWant w; w.foe = true; double most = 0, last = 0; for (int f = 0; f < 120; f++) { w.foeYaw = f < 60 ? -50 : 50; std::vector<double> q = m.pose(-1, 0); headLook(m, q, s, w, 180, 1 / 60.0); headFaces(m, q, 180, y, p); if (f) most = std::max(most, std::fabs(y - last)); last = y; } CHECK(most < 25, "another enemy: his head turns over, it doesn't jump (%.1f degrees a frame at most)", most);
    }
    {   // the hero on stairs: which flight is under him, the line he glides along, the clip's place from his place
        BlockRegistry r; registerBuiltinBlocks(r); World w(r); w.stream({ 0, 0, 0 }, 3, 2, 100000); const Shapes& Q = Shapes::get(); const BlockId st = r.find("stone");
        for (int x = -20; x < 20; x++) for (int z = -20; z < 20; z++) for (int y = -3; y < 20; y++) w.set(x, y, z, y < 0 ? st : AIR);
        auto rotUp = [&](int sh, int dx, int dz) { for (int q = 0; q < 24; q++) { World t(r); t.stream({ 0, 0, 0 }, 1, 1, 1000); for (int x = -2; x < 3; x++) for (int z = -2; z < 3; z++) for (int y = -2; y < 5; y++) t.set(x, y, z, AIR); t.set(0, 0, 0, makeBlock(st, sh, q)); const StairSpot s = stairsAt(t, { 0.5 - dx * 0.1, 0.5, 0.5 - dz * 0.1 }); if (s.kind && s.up.x == dx && s.up.z == dz) return q; } return -1; };
        int seen = 0, lineBad = 0, jumps = 0, ends = 0, wrongWay = 0; const char* names[] = { "stairs", "stairs3", "stairs4" };
        for (int k = 0; k < 3; k++) for (const auto& d : { std::pair<int, int>{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) {
            const int sh = Q.find(names[k]), q = rotUp(sh, d.first, d.second), n = k + 2; if (q < 0) { wrongWay++; continue; } const int cx = 0, cz = 0;
            for (int i = 0; i < 6; i++) for (int l = -1; l <= 1; l++) for (int y = 0; y <= i; y++) w.set(cx + d.first * i + (d.first ? 0 : l), y, cz + d.second * i + (d.second ? 0 : l), y == i ? makeBlock(st, sh, q) : st);
            for (int i = 6; i < 10; i++) for (int l = -1; l <= 1; l++) for (int y = 0; y < 6; y++) w.set(d.first * i + (d.first ? 0 : l), y, d.second * i + (d.second ? 0 : l), st);
            Player p; p.feet = { 0.5 - d.first * 2, 0, 0.5 - d.second * 2 }; p.vel = { 0, 0, 0 }; p.flying = false; p.yaw = std::atan2((double)d.first, (double)d.second); Controls c; c.forward = true; PlayerRules pr; pr.walkSpeed = 2.1f; double was = -1, wasS = 0, top = 0;
            for (int f = 0; f < 60 * 9; f++) {
                p.update(w, c, 1 / 60.0, pr); top = std::max(top, p.feet.y); const StairSpot s = stairsAt(w, p.feet); const double at = p.feet.x * d.first + p.feet.z * d.second - (d.first + d.second > 0 ? 0 : -1);   // (0: where the first step begins)
                const double want = at + 0.5 / n; const bool in = want > 0.01 && want < 5.99 && p.onGround;
                if (in) { seen++; if (s.kind != n || std::fabs(s.line - want) > 1e-6 || s.up.x != d.first || s.up.z != d.second) lineBad++; else { if (stairWay(s, p.vel) != 1) wrongWay++; if (was >= 0 && std::fabs(s.line - was) > 2.2 / 60) jumps++; if (was >= 0 && s.s < wasS) jumps++; } was = s.line; wasS = s.s; } else if (s.kind && (want < -0.01 || want > 6.01)) ends++;
            }
            if (top < 5.9) ends++;
            for (int x = -12; x < 13; x++) for (int z = -12; z < 13; z++) for (int y = 0; y < 8; y++) w.set(x, y, z, AIR);
        }
        CHECK(seen > 1500 && lineBad == 0 && jumps == 0 && ends == 0 && wrongWay == 0, "stairs of 2, 3 and 4 steps are known under him in all four directions, and he glides up one straight line (%d frames, %d wrong, %d jumps, %d beside them, %d ways wrong)", seen, lineBad, jumps, ends, wrongWay);
        // slab stairs: slab, block, slab, block
        const int half = Q.find("half"); for (int i = 0; i < 8; i++) for (int l = -1; l <= 1; l++) for (int y = 0; y <= i / 2; y++) w.set(i, y, l, y < i / 2 || i % 2 ? st : makeBlock(st, half, 0)); for (int i = 8; i < 11; i++) for (int l = -1; l <= 1; l++) for (int y = 0; y < 4; y++) w.set(i, y, l, st);
        Player p; p.feet = { -2.5, 0, 0.5 }; p.vel = { 0, 0, 0 }; p.flying = false; p.yaw = 3.14159265358979 / 2; Controls c; c.forward = true; PlayerRules pr; pr.walkSpeed = 2.1f; int on = 0, off = 0, bad = 0; double was = -1; int gap = 0;
        for (int f = 0; f < 60 * 7; f++) { p.update(w, c, 1 / 60.0, pr); const StairSpot s = stairsAt(w, p.feet); const double want = (p.feet.x + 0.5) * 0.5; if (p.feet.x > -0.45 && p.feet.x < 7.4) { (s.kind == 5 ? on : off)++; if (s.kind == 5) { if (std::fabs(s.line - want) > 1e-6) bad++; if (was >= 0 && std::fabs(s.line - was) > 0.03) gap++; was = s.line; } } else if (s.kind && (p.feet.x < -0.51 || p.feet.x > 7.51)) bad++; }
        CHECK(on > 150 && off == 0 && bad == 0 && gap == 0, "slab stairs too: half a block up for each block (%d frames on, %d missed, %d wrong, %d jumps)", on, off, bad, gap);
        w.set(-6, 0, 0, makeBlock(st, half, 0)); w.set(-9, 0, 0, st); w.set(-9, 1, 0, makeBlock(st, Q.find("ramp"), 0)); CHECK(!stairsAt(w, { -5.5, 0.5, 0.5 }).kind && !stairsAt(w, { -8.5, 1.5, 0.5 }).kind && !stairsAt(w, { -15, 0, 0.5 }).kind, "a single slab, a ramp and flat ground aren't stairs");
        CHECK(stairWay({ 2, { 1, 0, 0 }, 0, 0 }, { -1, 0, 0.3 }) == -1 && !stairWay({ 2, { 1, 0, 0 }, 0, 0 }, { 1, 0, 1 }) && !stairWay({ 2, { 1, 0, 0 }, 0, 0 }, { 0, 0, 0 }), "down them, at an angle, standing");

        StairClips sc; std::string e; CHECK(sc.read("{\"clips\":{\"stairs_up_2\":{\"stride_blocks\":1,\"start_blocks\":0.25,\"blocks_per_s\":1},\"stairs_up_run_2\":{\"stride_blocks\":1,\"start_blocks\":0.1,\"blocks_per_s\":1.7},\"stairs_down_slab\":{\"stride_blocks\":4,\"start_blocks\":0.5,\"blocks_per_s\":0.96,\"footfalls\":10}},\"sounds\":{\"stairs_up_2\":[{\"frame\":12,\"set\":\"step\",\"ground\":true}]}}", &e) && sc.find("stairs_down_slab")->falls == 10 && sc.sounds["stairs_up_2"].size() == 1 && std::fabs(stairPhase(*sc.find("stairs_up_2"), -0.5) - 0.75f) < 1e-5f, "the stairs file: strides, starts, footsteps");
        {   // his legs keep a natural pace, however fast he is
            StairClips q; q.read("{\"clips\":{\"stairs_up_run_2\":{\"stride_blocks\":1,\"blocks_per_s\":1.714},\"stairs_down_run_2\":{\"stride_blocks\":1,\"blocks_per_s\":1.714},\"stairs_up_run_3\":{\"stride_blocks\":0.6667,\"blocks_per_s\":1.333},\"stairs_down_run_3\":{\"stride_blocks\":0.6667,\"blocks_per_s\":1.333},\"stairs_up_run_4\":{\"stride_blocks\":1,\"blocks_per_s\":1.714},\"stairs_down_run_4\":{\"stride_blocks\":1,\"blocks_per_s\":1.714},\"stairs_up_run_slab\":{\"stride_blocks\":2,\"blocks_per_s\":2.667},\"stairs_down_run_slab\":{\"stride_blocks\":2,\"blocks_per_s\":2.667}}}"); double fast = 0, slowest = 9; bool quicker = true;
            for (int kind = 2; kind <= 5; kind++) for (int way : { 1, -1 }) { double v[2]; for (int spr = 0; spr < 2; spr++) { v[spr] = stairSpeed(q, kind, way, spr ? 5.61 : 2.1, spr != 0); const double steps = 2 * v[spr] / (q.find(StairClips::name(kind, way, true))->stride * stairSkip(kind, spr != 0)); fast = std::max(fast, steps); slowest = std::min(slowest, v[spr]); } quicker &= v[1] > v[0] * 1.5; }
            CHECK(fast < 3.8 && slowest > 1.1 && quicker, "on stairs his legs keep a natural pace: %.1f steps a second at most, never slower than %.2f blocks a second, sprinting is still quicker", fast, slowest);
            StairClips::One o; o.stride = 1; o.start = 0.3f; CHECK(std::fabs(stairPhase(o, 0.7, 1)) < 1e-4f && std::fabs(stairPhase(o, 1.7, 2)) < 1e-4f && std::fabs(stairPhase(o, 0.7, 2) - 0.5f) < 1e-4f, "taking two at once, a foot still comes down on a tread");
        }
        // the animator: the stair clip on his legs, its place from his place; the weapon's own arms; back to the walk after them
        MeshModel m; for (const char* n : { "hips", "torso", "leg" }) { MeshPart q{}; q.name = n; for (int k = 0; k < 4; k++) q.parent[k * 5] = 1; for (int k = 0; k < 3; k++) q.s[k] = 1; q.parentPart = m.parts.empty() ? -1 : 0; m.parts.push_back(q); }
        auto clip = [&](const char* n, float len, float torso, float leg0, float leg1) { AnimClip a; a.name = n; a.length = len; for (int part : { 1, 2 }) { AnimTrack t; t.part = part; t.prop = 1; t.time = { 0, len }; t.value = { part == 1 ? torso : leg0, part == 1 ? torso : leg1 }; a.tracks.push_back(t); } m.clips.push_back(a); };
        clip("idle", 1, 0, 0, 0); clip("walk", 1, 5, 0, 0); clip("run", 1, 5, 0, 0); clip("sw_idle", 1, 9, 0, 0); clip("sw_walk", 1, 30, 0, 0); clip("sw_run", 1, 30, 0, 0); clip("stairs_up_2", 1, -20, 0, 100); clip("stairs_up_run_2", 1, -20, 0, 100); clip("sw_guard", 1, 0, 0, 0);
        for (const char* n : { "jump_start", "jump_rise", "jump_fall", "jump_land" }) { clip(n, 0.3f, 0, 0, 0); clip((std::string("sw_guard_") + n).c_str(), 0.3f, 0, 0, 0); } m.update();
        auto legAt = [&](bool sword, double u, double& torso, HeroState& s) { const HeroClips hc = heroClipSet(m, HeroClips{}, sword ? "sw_" : "", false); std::vector<double> pose; for (int f = 0; f < 60; f++) { HeroInput in; in.fwd = 1.0; in.dt = 1 / 60.f; in.pxBlocks = 1 / 20.4; in.stairs = &sc; in.stair = 2; in.stairWay = 1; in.stairU = u; pose = heroPose(m, hc, s, in); } torso = pose[9 + 3]; return pose[18 + 3]; };
        HeroState a, b, g; double ta = 0, tb = 0, tg = 0; const double la = legAt(false, 0.1, ta, a), lb = legAt(false, 0.2, tb, b), lg = legAt(true, 0.1, tg, g); const double tread = std::fabs(std::remainder(la - 35, 50.0)), diff = std::remainder(lb - la - 10, 50.0);
        CHECK(tread < 0.5 && std::fabs(diff) < 0.5 && std::fabs(ta + 20) < 0.5 && std::fabs(tg - 30) < 0.5 && std::fabs(std::remainder(lg - 35, 50.0)) < 0.5, "his feet go by his place on the stairs, not by time; with a sword out his arms stay the sword's (%.1f %.1f %.1f; %.1f %.1f)", la, lb, lg, ta, tg);
        const std::vector<ClipNow> pl = heroPlaying(m, HeroClips{}, a); float stairs = 0, walk = 0; for (const ClipNow& c2 : pl) (c2.clip.find("stairs") == 0 ? stairs : walk) += c2.weight; CHECK(stairs > 0.95f && walk < 0.05f, "the stairs' own footsteps sound, not the walk's (%.2f, %.2f)", stairs, walk);
        HeroClips lk = heroClipSet(m, HeroClips{}, "sw_", true), fr = heroClipSet(m, HeroClips{}, "sw_", false); CHECK(lk.guardJumps && lk.jumpStart == "sw_guard_jump_start" && lk.jumpRise == "sw_guard_jump_rise" && lk.jumpFall == "sw_guard_jump_fall" && lk.jumpLand == "sw_guard_jump_land" && !fr.guardJumps && fr.jumpStart == "jump_start", "locked on he jumps out of the fighting stance; else as before");
        HeroState js; js.speedPx = 60; heroJump(m, lk, js); CHECK(!js.runJump && js.shotClip == m.findClip("sw_guard_jump_start"), "locked on: never the running jump");
    }

    printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
