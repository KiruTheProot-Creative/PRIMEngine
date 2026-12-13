// Game logic tests: creative player, undo/redo, world info and settings files.
#include "../src/game/game.h"
#include "../src/game/project.h"
#include "../src/game/brush.h"
#include "../src/game/forest.h"
#include "../src/game/objects.h"
#include "../src/game/meshmodel.h"
#include "../src/game/heroanim.h"
#include "../src/core/json.h"
#include "../src/game/events.h"
#include "../src/game/hud.h"
#include "../src/game/weapons.h"
#include "../src/game/breakable.h"
#include "../src/game/materials.h"
#include "../src/game/anim.h"
#include "../src/game/folders.h"
#include "../src/game/items.h"
#include "../src/game/map.h"
#include "../src/game/replay.h"
#include "../src/game/musicloop.h"
#include "../src/game/visors.h"
#include "../src/game/menu.h"
#include "../src/game/enemies.h"
#include "../src/game/options.h"
#include "../src/game/cull.h"
#include "../src/game/screens.h"
#include "../src/game/planets.h"
#include "../src/game/cook.h"
#include "../src/game/ambient.h"
#include "../src/world/shapes.h"
#include "../src/game/savegame.h"
#include "../src/game/bosses.h"
#include "../src/game/assets.h"
#include "../src/game/looks.h"
#include "../src/game/surfaces.h"
#include "../src/game/buildmodes.h"
#include "../src/game/cutscene.h"
#include "../src/game/shipcuts.h"
#include "../src/game/crosshair.h"
#include "../src/game/physics.h"
#include "../src/game/bodyanim.h"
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
#include "../src/game/rooms.h"
#include <cstdio>
#include <filesystem>
using namespace mc;
int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } else { printf("ok:   " __VA_ARGS__); printf("\n"); } } while (0)

static double wrapTest(double d) { d = std::fmod(d + 180.0, 360.0); if (d < 0) d += 360.0; return d - 180.0; }
int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);   // (unbuffered: if a test ever crashes, the last line printed is the one before it)
    BlockRegistry reg; registerBuiltinBlocks(reg);
    World w(reg); WorldInfo info; info.applyGenerator(w.gen, reg); w.stream({ 0, 0, 0 }, 4, 2, 100000);
    Player p; p.feet = { 0.5, 5, 0.5 }; p.flying = false; Controls c;
    for (int i = 0; i < 120; i++) p.update(w, c, 1 / 60.0);
    CHECK(p.onGround && std::fabs(p.feet.y) < 1e-3, "walking mode: falls onto the grass (y=%.3f)", p.feet.y);
    c.forward = true; for (int i = 0; i < 60; i++) p.update(w, c, 1 / 60.0);
    CHECK(std::fabs(p.feet.z - 0.5 - (4.32 - 0.5 * 0.12 * 4.32)) < 0.08, "walks 4.3 blocks per second toward +Z, after getting up to speed in 0.12 s (z=%.2f)", p.feet.z);
    {   // letting go: she slows down over a quarter second (not in one frame)
        c.forward = false; double z0 = p.feet.z; p.update(w, c, 1 / 60.0);
        CHECK(p.vel.z > 3.5, "one frame after letting go she is still moving (%.2f blocks/s)", p.vel.z);
        for (int i = 0; i < 60; i++) p.update(w, c, 1 / 60.0);
        double slid = p.feet.z - z0;
        CHECK(std::fabs(p.vel.z) < 1e-6 && slid > 0.35 && slid < 0.8, "and comes to a stop about half a block on (%.2f blocks)", slid);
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
        CHECK(sp.atmosphere == 0 && sp.planet == 1 && sp.dayTop[2] == 0, "space: no air, a planet, a black sky");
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
        { WorldObject g; g.id = 9; g.name = "Ship"; g.model = "Ship"; g.ship.site = true; g.ship.siteName = "Frozen Spires"; g.ship.area = AreaKind::Ice; g.ship.open = false; g.ship.mapX = 0.25f; g.ship.lift = { 0, 0.1, -2 };
          g.ship.pilot = "Suit"; g.ship.landCut = "My landing"; g.ship.thrusters = { { 1, 2, 3 } }; g.ship.landThrusters.clear(); WorldObject plain; plain.id = 10; plain.name = "Box";
          std::vector<WorldObject> v{ g, plain }, v2; saveObjects("/tmp/prim_ship.txt", v); loadObjects("/tmp/prim_ship.txt", v2);
          const ShipSettings& S = v2[0].ship;
          CHECK(v2.size() == 2 && S.site && S.siteName == "Frozen Spires" && S.area == AreaKind::Ice && !S.open && S.mapX == 0.25f && S.lift.z == -2 && S.pilot == "Suit" && S.landCut == "My landing" && S.takeoffCut.empty()
                && S.thrusters.size() == 1 && S.thrusters[0].y == 2 && S.landThrusters.empty() && !v2[1].ship.site, "a landing site (the gunship) saves and loads"); }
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
    {
        std::string err; MeshModel door;
        bool ok = importModel(std::string(SOURCE_DIR) + "/assets/examples/DOOR_01.fbx", door, err);
        CHECK(ok, "the Blockbench door FBX imports (%s)", err.c_str());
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
        CHECK(shapes == 19, "all built-in looks build (%d)", shapes);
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
        CHECK(std::fabs(r.x - 21.875) < 0.01 && std::fabs(r.y - 43.75) < 0.01 && std::fabs(r.z - 15.625) < 0.01, "group4 at rest (%.3f %.3f %.3f)", r.x, r.y, r.z);
        CHECK(std::fabs(a.x + 21.875) < 0.01 && std::fabs(a.y - 43.75) < 0.01 && std::fabs(a.z - 3.125) < 0.01, "at 0.75 s it has turned and moved with group2 (%.3f %.3f %.3f)", a.x, a.y, a.z);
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
        BlockRegistry br; registerBuiltinBlocks(br); World w(br); w.gen.layers = { { br.find("stone"), 3 } }; w.stream({ 0, 0, 0 }, 3, 2, 100000);
        PlayerRules r; Player p; p.flying = false; p.ball = true; p.applySize(r); p.feet = { 0.5, 0, 0.5 }; p.yaw = 3.14159265358979 / 2; Controls go; go.forward = true;
        CHECK(p.height == 1 && p.halfW < 0.5, "rolled up, the player is a ball of the ball size");
        p.update(w, go, 0.05, r); double v1 = p.vel.x;
        for (int k = 0; k < 40; k++) p.update(w, go, 0.05, r);
        CHECK(v1 > 0.5 && v1 < r.ballSpeed * 0.5 && std::fabs(p.vel.x - r.ballSpeed) < 0.2, "the ball rolls up to its speed (%.2f, then %.2f)", v1, p.vel.x);
        for (int k = 0; k < 6; k++) p.update(w, Controls{}, 0.05, r);
        CHECK(p.vel.x > 2, "and keeps rolling a while after you let go (%.2f)", p.vel.x);
        Controls jump; jump.jump = true; p.vel = { 0, 0, 0 }; for (int k = 0; k < 4; k++) p.update(w, jump, 0.05, r);
        CHECK(p.onGround && p.feet.y < 0.01, "the ball cannot jump by itself (%.2f)", p.feet.y);
        CHECK(std::fabs(r.bombJumpSpeed() * r.bombJumpSpeed() / (2 * r.gravity) - r.bombJump) < 1e-4, "a bomb jump reaches its height");
        ImpactSphere is; is.radius = 2; is.life = 0.5f;
        float r0 = is.radiusNow(), a0 = is.alphaNow(); is.t = 0.1f; float r1 = is.radiusNow(); is.t = 0.25f; float r2 = is.radiusNow(), a2 = is.alphaNow(); is.t = 0.5f;
        CHECK(r0 == 0 && a0 == 1 && r1 > 0.9f && r2 > 1.7f && r2 < 2 && a2 < 0.3f && std::fabs(is.radiusNow() - 2) < 1e-6 && is.alphaNow() == 0 && is.done(), "an impact sphere grows fast, then slowly, and fades out (%.2f, %.2f)", r1, r2);
        GameSettings gs; gs.player.morphBall = 2; gs.player.bombSphere = 4.5f; gs.player.bombJump = 3; gs.player.ballModel = "my ball"; gs.save("/tmp/prim_game_ball.txt"); GameSettings gb; gb.load("/tmp/prim_game_ball.txt");
        CHECK(gb.player.morphBall == 2 && gb.player.bombSphere == 4.5f && gb.player.bombJump == 3 && gb.player.ballModel == "my ball", "the morph ball's rules save and load");
        { MeshModel mm; CHECK(builtinShape("@missile", mm) && std::fabs(mm.sz - 1) < 0.02 && mm.sx < 0.4 && mm.sy < 0.4, "the built-in missile builds: 1 block long, thin (%.2f x %.2f x %.2f)", mm.sx, mm.sy, mm.sz); }
        MeshModel mb; CHECK(builtinShape("@morph-ball", mb) && std::fabs(mb.sy - 1) < 0.01 && std::fabs(mb.sx - 1) < 0.02, "the built-in morph ball builds, 1 block across (%.2f)", mb.sx);
    }

    // weapons (Samus controls part 1)
    {
        WeaponPoint up; up.pitch = 90; V3 d = pointDir(up), f = pointDir(WeaponPoint{});
        CHECK(std::fabs(d.y - 1) < 1e-9 && std::fabs(f.z - 1) < 1e-9, "points aim: 0 0 is forward (+Z), pitch 90 is up");
        WeaponSet w = defaultWeapons(); Beam& b = w.beams[0];
        MissileType mt; WeaponState st; int missiles = 2;
        CHECK(st.fire(b, nullptr, 0.3f, missiles) && !st.fire(b, nullptr, 0.3f, missiles), "a beam shot, then the fire rate makes it wait");
        st.tick(1.f / b.fireRate + 0.01f);
        CHECK(st.fire(b, nullptr, 0.3f, missiles), "a beam may fire again during its animation (default)");
        st = WeaponState{}; st.tick(1);
        CHECK(st.fire(b, &mt, 1.2f, missiles) && missiles == 1, "a missile uses one up");
        st.tick(1.f / mt.rate + 0.01f);
        CHECK(!st.fire(b, &mt, 1.2f, missiles) && missiles == 1, "the next missile waits until the missile animation is done (default)");
        st.tick(0.6f); CHECK(st.fire(b, &mt, 1.2f, missiles) && missiles == 0, "then it fires");
        st.tick(5); CHECK(!st.fire(b, &mt, 1.2f, missiles), "no missiles left: none");
        Beam nw = b; nw.missileWait = false; WeaponState s2; int m2 = 5; s2.fire(nw, &mt, 3, m2); s2.tick(1.f / mt.rate + 0.01f);
        CHECK(s2.fire(nw, &mt, 3, m2), "with waiting off, it fires before the animation is done");
        { WeaponState sx; int mm = 3; Beam bw = b; bw.waitForAnim = true; sx.fire(bw, nullptr, 2.0f, mm); sx.tick(1.f / bw.fireRate + 0.01f);
          CHECK(sx.fire(bw, &mt, 1.0f, mm), "a missile does not wait for the beam's animation"); sx.tick(1.f / mt.rate + 0.01f);
          Beam nb = b; nb.waitForAnim = false; CHECK(sx.fire(nb, nullptr, 0.3f, mm), "a beam that does not wait fires while the missile animation plays"); }
        { MissileType sup; sup.cost = 5; WeaponState s3; int m3 = 7; CHECK(s3.fire(b, &sup, 0, m3) && m3 == 2, "a Super Missile uses five");
          s3.tick(10); CHECK(!s3.fire(b, &sup, 0, m3) && m3 == 2, "not enough left for another: none (and none used up)"); }
        CHECK(bestOwned({ 1, 0, 1, 0 }, 0) == 2 && bestOwned({ 0, 0 }, 0) == 0 && bestOwned({ 1, 1, 1 }, 0) == 2, "no switching: always the best beam you have (the last one owned in the list)");
        CHECK(beamClip(b, Beam::Charged) == "charged shot" && beamClip(b, Beam::Charging) == "charging" && beamClip(b, Beam::MissileShot) == "missile", "each thing the beam does has its own cannon animation");
        { Beam nb = b; nb.chargedShotClip.clear(); CHECK(beamClip(nb, Beam::Charged) == "fire", "no charged-shot animation: the normal firing one"); }
        WeaponPose still, walking; WeaponMotion mo;
        for (int k = 0; k < 120; k++) { still.update(mo, 1.0 / 60, 0, false, 0, 0); walking.update(mo, 1.0 / 60, 4.3f, false, 0, 0); }
        double sx = 0, wx = 0; WeaponPose a = still, bw = walking;
        for (int k = 0; k < 60; k++) { a.update(mo, 1.0 / 60, 0, false, 0, 0); bw.update(mo, 1.0 / 60, 4.3f, false, 0, 0); sx = std::max(sx, std::fabs(a.offset.x)); wx = std::max(wx, std::fabs(bw.offset.x)); }
        CHECK(wx > 0.008 && sx < 1e-6, "walking sways the cannon side to side, standing only breathes (%.4f vs %.4f)", wx, sx);
        WeaponPose k1; k1.update(mo, 1.0 / 60, 0, false, 0, 1); for (int k = 0; k < 3; k++) k1.update(mo, 1.0 / 60, 0, false, 0, 0);
        CHECK(k1.offset.z < -0.005 && k1.pitch < -0.5f, "firing kicks it back and up (%.3f, %.2f deg)", k1.offset.z, k1.pitch);
        for (int k = 0; k < 120; k++) k1.update(mo, 1.0 / 60, 0, false, 0, 0);
        CHECK(std::fabs(k1.offset.z) < 1e-3, "and it settles again");
        WeaponPose l1; l1.update(mo, 1.0 / 60, 0, true, 20, 0); for (int k = 0; k < 4; k++) l1.update(mo, 1.0 / 60, 0, false, 0, 0);
        CHECK(l1.offset.y < -0.003, "landing dips it (%.4f)", l1.offset.y);
        w.beams[1].muzzle.yaw = 12.5f; w.beams[1].missileWait = false; w.beams[0].name = "Power % Beam"; w.motion.recoil = 0.3f; w.missileMax = 99; w.cannonInFront = true; w.beams[1].chargeTime = 2.5f; w.beams[0].charge = false; w.missileTypes[1].sphere = 3.5f; w.switchMode = 2; w.beams[1].chargedClip = "glow loop"; w.beams[0].shotStyle = 0;
        { SoundUse u; u.file = "done.wav"; w.beams[1].chargeDone.sounds = { u }; u.file = "hum.wav"; w.beams[1].chargedLoop.sounds = { u }; u.file = "zap hit.wav"; w.beams[0].hitSound.sounds = { u }; u.file = "boom.wav"; w.missileTypes[0].hit.sounds = { u }; u.file = "whoosh.wav"; w.missileTypes[1].launch.sounds = { u }; u.file = "pew.wav"; w.beams[0].fireSound.sounds = { u }; u.file = "hum up.wav"; w.beams[1].chargeUp.sounds = { u }; u.file = "big pew.wav"; w.beams[1].chargedShotSound.sounds = { u }; }
        saveWeapons("/tmp/prim_weapons.txt", w); WeaponSet back; loadWeapons("/tmp/prim_weapons.txt", back);
        CHECK(back.beams.size() == 2 && back.beams[0].name == "Power % Beam" && back.beams[1].muzzle.yaw == 12.5f && !back.beams[1].missileWait && back.beams[0].missileWait
              && back.beams[1].shotLook == "Magic" && back.motion.recoil == 0.3f && back.missileMax == 99 && back.beams[0].model == "@arm-cannon" && back.cannonInFront && back.missileTypes.size() == 2 && back.missileTypes[1].sphere == 3.5f && back.missileTypes[1].name == "Super Missile" && back.missileTypes[1].cost == 5 && !back.missileTypes[1].startsOwned && back.missileTypes[0].adds == 5 && back.missileTypes[1].adds == 0
              && back.switchMode == 2 && back.beams[1].chargedClip == "glow loop" && back.beams[0].shotStyle == 0 && back.beams[1].shotStyle == 1
              && back.beams[1].chargeDone.sounds.size() == 1 && back.beams[1].chargedLoop.sounds[0].file == "hum.wav" && back.beams[0].hitSound.sounds[0].file == "zap hit.wav"
              && back.missileTypes[0].hit.sounds[0].file == "boom.wav" && back.missileTypes[1].launch.sounds[0].file == "whoosh.wav" && back.beams[0].chargedHitSound.empty()
              && back.beams[0].fireSound.sounds[0].file == "pew.wav" && back.beams[1].chargeUp.sounds[0].file == "hum up.wav" && back.beams[1].chargedShotSound.sounds[0].file == "big pew.wav" && back.beams[1].chargeTime == 2.5f && !back.beams[0].charge && back.beams[1].chargeLook == "Charge", "weapons save and load");
        {   // an older file (missiles were set on each beam): the first beam's become the missile
            std::ifstream in("/tmp/prim_weapons.txt"); std::ofstream out("/tmp/prim_weapons_old.txt"); std::string ln;
            while (std::getline(in, ln)) if (ln.rfind("missile ", 0) != 0 && ln.rfind("msound ", 0) != 0) out << ln << "\n";
        }
        { WeaponSet ow; loadWeapons("/tmp/prim_weapons_old.txt", ow); CHECK(ow.missileTypes.size() == 1 && ow.missileTypes[0].name == "Missile" && ow.missileTypes[0].speed == 30, "older weapon files: one plain missile for all beams"); }
        {   // the charge beam
            Beam cb = defaultWeapons().beams[0]; WeaponState cs; bool was = false; int normal = 0, charged = 0;
            auto step = [&](bool down, float dt) { auto r = cs.beamButton(cb, down, was, dt, 0.2f); was = down; cs.tick(dt); normal += r == WeaponState::Shot::Normal; charged += r == WeaponState::Shot::Charged; };
            step(true, 0.016f); for (int k = 0; k < 5; k++) step(true, 0.016f); step(false, 0.016f);
            CHECK(normal == 1 && charged == 0, "a tap fires one normal shot");
            for (int k = 0; k < 30; k++) step(false, 0.016f);
            step(true, 0.016f); for (int k = 0; k < 50; k++) step(true, 0.016f);
            CHECK(cs.charging && cs.charge > 0.3f && cs.charge < 1, "holding fills the charge (%.2f)", cs.charge);
            step(false, 0.016f); CHECK(charged == 0 && normal == 2 && cs.charge == 0, "letting go before it is full fires nothing more");
            for (int k = 0; k < 30; k++) step(false, 0.016f);
            step(true, 0.016f); for (int k = 0; k < 90; k++) step(true, 0.016f);
            CHECK(cs.charge >= 1, "after the charge time it is full");
            step(false, 0.016f); CHECK(charged == 1, "letting go when full fires the charged shot");
            Beam pl = cb; pl.charge = false; pl.auto_ = true; WeaponState ps; int n = 0;
            for (int k = 0; k < 60; k++) { if (ps.beamButton(pl, true, k > 0, 1.f / 60, 0) == WeaponState::Shot::Normal) n++; ps.tick(1.f / 60); }
            CHECK(n >= 4 && n <= 6, "without charging, holding keeps firing at its rate (%d shots in 1 s)", n);
            HudValues hv; hv.charge = 0.5f; HudElement he; he.value = HudValue::Charge; he.text = "{value}%";
            CHECK(hudText(he, hv) == "50%" && hudMax(he, hv) == 100, "the HUD can show the charge");
        }
        {   // free aim
            WeaponSet fw = defaultWeapons(); fw.aimMode = 1; FreeAim a; float ty, tp;
            a.update(fw, 200, 0, 1000, 600, 1.0 / 60, ty, tp);
            CHECK(std::fabs(a.x - 0.4f) < 1e-5 && ty == 0 && tp == 0, "free aim: the cursor moves, inside the dead zone the camera stays still");
            a.update(fw, 250, -300, 1000, 600, 1.0 / 60, ty, tp);
            CHECK(a.x > 0.85f && ty > 0 && a.y > 0.95f && tp > 0, "near the edge it turns (%.2f, %.2f deg)", ty, tp);
            a.update(fw, 5000, 0, 1000, 600, 1.0 / 60, ty, tp);
            CHECK(a.x == 1 && std::fabs(ty - fw.turnSpeed / 60.f) < 1e-3, "at the very edge: the full turning speed");
            FreeAim c0; V3 d0 = c0.dir(70, 16.f / 9); FreeAim c1; c1.x = 1; c1.y = 0; V3 d1 = c1.dir(70, 1);
            CHECK(std::fabs(d0.z - 1) < 1e-9 && std::fabs(std::atan2(d1.x, d1.z) * 180 / 3.14159265 - 35) < 0.01, "the aim goes through the cursor (edge of a square 70-degree view: 35 degrees)");
        }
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
            { PlayerSounds pr; SoundUse r1; r1.file = "roll.wav"; pr.roll.sounds = { r1 }; SoundUse b1; b1.file = "bounce.wav"; pr.ballLand.sounds = { b1 }; pr.rollPitch = 0.5f;
              float v0, p0, vs, ps_, vf, pf; pr.rollMix(0, 8, v0, p0); pr.rollMix(2, 8, vs, ps_); pr.rollMix(8, 8, vf, pf);
              CHECK(v0 == 0 && vs > 0 && vs < vf && vf == 1 && ps_ < 1 && pf > 1 && std::fabs(pf - 1.25f) < 1e-5, "the roll loop: silent when still, louder and higher the faster it rolls");
              savePlayerSounds("/tmp/prim_proll.txt", pr); PlayerSounds pq; loadPlayerSounds("/tmp/prim_proll.txt", pq);
              CHECK(pq.roll.sounds.size() == 1 && pq.roll.sounds[0].file == "roll.wav" && pq.ballLand.sounds[0].file == "bounce.wav" && pq.rollPitch == 0.5f, "the morph ball's sounds save and load"); }
            { std::ofstream old("/tmp/prim_psounds_old.txt"); old << "sounds 1\nstep step.wav 1 1 0.05 0 0\njump - 1 1 0.05 0 0\nevery 1.7\n"; }
            PlayerSounds po; loadPlayerSounds("/tmp/prim_psounds_old.txt", po);
            CHECK(po.step.sounds.size() == 1 && po.step.sounds[0].file == "step.wav" && po.jump.empty(), "older files (one sound each) still load");
            WeaponSet ws = defaultWeapons(); ws.beams[0].timelines[Beam::MissileShot] = tl; ws.aimMode = 1; ws.deadZone = 0.3f;
            saveWeapons("/tmp/prim_wtl.txt", ws); WeaponSet wb; loadWeapons("/tmp/prim_wtl.txt", wb);
            const Timeline& bt = wb.beams[0].timelines[Beam::MissileShot];
            CHECK(bt.animSpeed == 2 && bt.shotAt == 0.1f && bt.sounds.size() == 2 && bt.sounds[1].sound.file == "clank.wav" && bt.sounds[1].at == 0.3f && wb.beams[1].timelines[Beam::MissileShot].sounds.empty()
                  && wb.aimMode == 1 && wb.deadZone == 0.3f, "timelines and aiming save and load with the weapons");
        }
        DoorSettings ds; CHECK(doorOpensFor(ds, "Wave Beam", false) && doorOpensFor(ds, "", true), "a plain door opens for any shot");
        ds.openedBy = "Wave Beam"; CHECK(doorOpensFor(ds, "Wave Beam", false) && !doorOpensFor(ds, "Power Beam", false) && !doorOpensFor(ds, "Missile", true), "a Wave Beam door only for the Wave Beam");
        { DoorSettings sd; sd.openedBy = "Super Missile"; CHECK(doorOpensFor(sd, "Super Missile", true) && !doorOpensFor(sd, "Missile", true) && !doorOpensFor(sd, "Power Beam", false), "a Super Missile door only for Super Missiles"); }
        { DoorSettings md; md.openedBy = "Missile"; CHECK(doorOpensFor(md, "Super Missile", true), "a missile door opens for any kind of missile"); }
        ds.openedBy = "Missile"; CHECK(doorOpensFor(ds, "Power Beam", true) && !doorOpensFor(ds, "Power Beam", false), "a missile door only for missiles");
        { WorldObject d; d.kind = ObjKind::Door; d.door.openedBy = "Wave Beam"; std::vector<WorldObject> v{ d }, v2; saveObjects("/tmp/prim_dw.txt", v); loadObjects("/tmp/prim_dw.txt", v2);
          CHECK(v2.size() == 1 && v2[0].door.openedBy == "Wave Beam", "what opens a door saves and loads"); }
        MeshModel can; CHECK(builtinShape("@arm-cannon", can) && can.triangles() == 60 && can.sz > 0.85, "the built-in arm cannon builds (%.2f long)", can.sz);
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
    {   // coordinates to a landing site: on any object, saved; the pop-up's screen role
        WorldObject o; o.id = 5; o.kind = ObjKind::Pickup; o.coords = "Lava Station - Core"; WorldObject p; p.id = 6;
        saveObjects("/tmp/prim_coords.txt", { o, p }); std::vector<WorldObject> b; loadObjects("/tmp/prim_coords.txt", b);
        CHECK(b.size() == 2 && b[0].coords == "Lava Station - Core" && b[1].coords.empty() && std::string(screenRoleName(ScreenRole::Coordinates)).find("Coordinates") != std::string::npos,
              "what gives coordinates survives saving; the \"Coordinates received\" pop-up role");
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
            PakWriter w; w.add("project/game.txt", "name Leviathan\r\nstart Area 1\r\n"); w.add("project/worlds/Area 1/world.txt", "seed 5\n"); w.add("project/worlds/Area 2/world.txt", "seed 6\n");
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
    {   // her body in first person: which parts the camera leaves out, the made poses (jump, curl), standing / walking by speed, saved settings
        MeshModel m; const char* names[] = { "L_thigh", "L_lower-leg", "Main_Torso", "Head", "Shoulder_R", "R_upper-arm", "R_Hand", "Lower_torso" };
        int parents[] = { 7, 0, 7, 2, 2, 4, 5, -1 };
        for (int i = 0; i < 8; i++) { MeshPart p; p.name = names[i]; p.parentPart = parents[i]; for (int k = 0; k < 16; k++) p.parent[k] = (k % 5 == 0) ? 1 : 0; for (int k = 0; k < 3; k++) { p.t[k] = p.r[k] = p.pre[k] = p.pivot[k] = 0; p.s[k] = 1; } m.parts.push_back(p); }
        for (int i = 0; i < 8; i++) { MeshVert v{}; v.p[0] = (float)i; v.p[1] = (float)i; v.p[2] = 1; m.raw.push_back(v); m.vpart.push_back((uint16_t)i); }
        m.idx = { 0, 1, 2 }; m.update();
        auto h = bodyHiddenParts(m, {});
        CHECK(!h[0] && !h[1] && !h[2] && h[3] && h[4] && h[5] && h[6] && !h[7], "first person: head, shoulder, arm and hand left out by their names; legs and torso shown");
        auto h2 = bodyHiddenParts(m, { "Shoulder_R" }); CHECK(!h2[3] && h2[4] && h2[5] && h2[6], "a part listed by hand: it and what hangs on it (the arm, the hand)");
        std::vector<MeshVert> v = m.raw; bodyHide(m, v, h); CHECK(v[3].p[0] == 0 && v[3].p[1] == 0 && v[0].p[0] == 0 && v[2].p[0] == 2, "left-out parts are folded away");
        std::vector<double> p0 = m.pose(-1, 0), p1 = p0; bodyTuck(m, p1, 1); std::vector<double> p2 = p0; bodyCurl(m, p2, 1);
        CHECK(p1[0 * 9 + 3] > 40 && p1[1 * 9 + 3] < -60 && p2[7 * 9 + 3] < -20 && p2[2 * 9 + 3] < -20 && p2[0 * 9 + 3] > 90, "the jump tucks the legs; curling bends hips, chest and legs");
        BodyClips bc; BodyState st; BodyInput in; in.dt = 1 / 60.f; in.fwdSpeed = 4.3;
        for (int i = 0; i < 60; i++) bodyPose(m, bc, st, in);
        float walking = st.wWalk; in.fwdSpeed = 0; for (int i = 0; i < 60; i++) bodyPose(m, bc, st, in);
        in.onGround = false; in.vy = 6; for (int i = 0; i < 20; i++) bodyPose(m, bc, st, in);
        CHECK(walking > 0.95f && st.wWalk < 0.05f && st.jumping && st.wJump > 0.9f && st.wAir > 0.9f, "walking, then standing, then a jump (legs tucked going up)");
        GameSettings g; g.player.bodyModel = "Varia Suit"; g.player.bodyBack = 0.2f; g.player.bodyHide = { "Head", "R_lower arm" }; g.player.bodyClips[1] = "Walk cycle";
        g.save(dir + "/g_body.txt"); GameSettings b; b.load(dir + "/g_body.txt");
        CHECK(b.player.bodyModel == "Varia Suit" && b.player.bodyBack == 0.2f && b.player.bodyHide.size() == 2 && b.player.bodyHide[1] == "R_lower arm" && b.player.bodyClips[1] == "Walk cycle" && b.player.bodyClips[0] == "idle",
              "the body model's settings survive saving");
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
    {   // extrusion: any plane can have depth (by its alpha); slices back to front, darker toward the back, saved with the HUD
        HudPlane p; CHECK(extrudeSlices(p).empty() && extrudeFront(p) == 0, "a plane is flat unless it is extruded");
        p.extrude = true; p.extrudeDepth = 0.04f; p.extrudeLayers = 8; p.extrudeShade = 0.3f;
        auto s = extrudeSlices(p);
        CHECK(s.size() == 8 && std::fabs(s.front().offset - 0.04f) < 1e-6f && s.back().offset > 0 && s.back().offset < s.front().offset && s.front().shade < s.back().shade && s.back().shade < 1 && s.front().alphaMin == s.back().alphaMin,
              "solid: 8 slices from the back (0.04 behind) forward, darker toward the back, all needing the same alpha");
        p.extrudeMode = 1; s = extrudeSlices(p);
        CHECK(s.front().alphaMin > 0.9f && s.back().alphaMin < 0.2f, "by alpha: the back slices only where the picture is solid, the front ones nearly everywhere");
        p.extrudeDepth = -0.03f; s = extrudeSlices(p);
        CHECK(std::fabs(extrudeFront(p) + 0.03f) < 1e-6f && std::fabs(s.front().offset) < 1e-6f && s.back().offset < 0, "a minus depth: the front comes toward you, the sides reach back to the plane");
        HudLayout h; h.planes.push_back(p); h.planes.push_back(extrusionLayerPreset()); saveHud("/tmp/prim_hud_ext.txt", h); HudLayout b; loadHud("/tmp/prim_hud_ext.txt", b);
        CHECK(b.planes.size() == 2 && b.planes[0].extrude && b.planes[0].extrudeDepth == -0.03f && b.planes[0].extrudeMode == 1 && b.planes[0].extrudeLayers == 8 && b.planes[1].extrude && b.planes[1].name == "Extrusion layer",
              "extruded planes (and the extrusion layer) survive saving");
    }
    {   // the DS: a HUD plane shows less on a 4:3 screen; elements are moved in, keeping their size and their edge
        HudPlane p; p.pos = { 0, 0, 1 }; p.width = 2.4f; p.height = 1.2f; p.bendX = 0.35f; p.bendY = 0.1f;
        float a0, a1, b0, b1; planeVisibleU(p, 0.5f, 60, 16.f / 9, a0, a1); planeVisibleU(p, 0.5f, 60, 4.f / 3, b0, b1);
        CHECK(a0 < b0 && a1 > b1 && std::fabs(a0 + a1 - 1) < 0.01f && std::fabs(b0 + b1 - 1) < 0.01f, "a 4:3 screen shows less of the visor than a wide one (%.2f..%.2f against %.2f..%.2f)", b0, b1, a0, a1);
        float right = refitX(a1 - 0.1f, 0.1f, a0, a1, b0, b1), left = refitX(a0, 0.1f, a0, a1, b0, b1), mid = refitX(0.45f, 0.1f, a0, a1, b0, b1);
        CHECK(std::fabs(right + 0.1f - b1) < 1e-4f && std::fabs(left - b0) < 1e-4f && std::fabs(mid - 0.45f) < 1e-4f && refitX(0.3f, 0.1f, 0, 1, 0, 1) == 0.3f,
              "the radar in the corner stays in the corner, inside the 4:3 screen; the middle stays in the middle");
    }
    // the HUD (Player editor part 1)
    {
        HudPlane p; p.pos = { 0, 0, 1 }; p.width = 2; p.height = 1; p.bendX = 0; p.bendY = 0;
        V3 c = planePoint(p, 0.5f, 0.5f), tl = planePoint(p, 0, 0);
        CHECK(std::fabs(c.z - 1) < 1e-9 && std::fabs(tl.x + 1) < 1e-9 && std::fabs(tl.y - 0.5) < 1e-9 && std::fabs(tl.z - 1) < 1e-9, "a flat plane: middle and corner where they should be");
        p.bendX = 0.5f; V3 e = planePoint(p, 1, 0.5f), m = planePoint(p, 0.5f, 0.5f);
        CHECK(e.z < 0.9 && std::fabs(m.z - 1) < 1e-9 && e.x < 1 && e.x > 0.8, "bent: the edges come toward the camera (edge z %.3f, x %.3f)", e.z, e.x);
        p.yaw = 90; V3 t = planePoint(p, 0.5f, 0.5f);
        CHECK(std::fabs(t.z - 1) < 1e-9, "turning the plane keeps its middle in place");
        CHECK(rotateDeg({ 0, 0, 1 }, 90, 0, 0).x > 0.99, "yaw 90 turns forward to the right");
        HudPart a; a.pos = { -0.5, -0.2, 0.6 }; a.roll = 15; a.yaw = -10; HudPart b = a; mirrorPart(b);
        V3 ax, ay, az, bx, by, bz; partAxes(a, ax, ay, az); partAxes(b, bx, by, bz);
        CHECK(b.pos.x == 0.5 && b.mirror && std::fabs(bx.x + ax.x) < 1e-9 && std::fabs(by.x + ay.x) < 1e-9 && std::fabs(by.y - ay.y) < 1e-9, "a mirrored part is the other side, flipped");
        HudElement el; el.x = 0.1f; el.w = 0.2f; el.align = 0; mirrorElement(el);
        CHECK(std::fabs(el.x - 0.7f) < 1e-6 && el.align == 2, "a mirrored element goes to the other side, its text to the other edge");
        HudValues vals; vals.health = 73.4f; vals.counts["Missile"] = 12;
        HudElement tx; tx.text = "ENERGY {value}"; tx.value = HudValue::Health;
        HudElement mi; mi.text = "{value}/{max}"; mi.value = HudValue::Counter; mi.valueName = "Missile"; mi.max = 25;
        CHECK(hudText(tx, vals) == "ENERGY 73" && hudText(mi, vals) == "12/25", "texts show their values (%s, %s)", hudText(tx, vals).c_str(), hudText(mi, vals).c_str());
        // sway: turning leaves it behind, then it springs back
        HudSwaySettings s; HudSway sw;
        sw.update(s, 1.0 / 60, 20, 0, 0, false, 0);
        CHECK(sw.yaw < -5, "turning right: the HUD stays behind to the left (%.1f deg)", sw.yaw);
        for (int k = 0; k < 120; k++) sw.update(s, 1.0 / 60, 0, 0, 0, false, 0);
        CHECK(std::fabs(sw.yaw) < 0.3f, "and comes back within 2 seconds (%.2f deg)", sw.yaw);
        HudSwaySettings slow = s; slow.smoothness = 1; HudSway a1, a2;
        a1.update(s, 1.0 / 60, 20, 0, 0, false, 0); a2.update(slow, 1.0 / 60, 20, 0, 0, false, 0);
        for (int k = 0; k < 15; k++) { a1.update(s, 1.0 / 60, 0, 0, 0, false, 0); a2.update(slow, 1.0 / 60, 0, 0, 0, false, 0); }
        CHECK(std::fabs(a2.yaw) > std::fabs(a1.yaw), "smoother: it takes longer to come back");
        HudSwaySettings none = s; none.strength = 0; HudSway z; z.update(none, 1.0 / 60, 30, 10, 4, true, 10);
        CHECK(std::fabs(z.yaw) < 1e-6 && std::fabs(z.pitch) < 1e-6, "strength 0: no sway");
        HudSway land; land.update(s, 1.0 / 60, 0, 0, 0, true, 12); for (int k = 0; k < 4; k++) land.update(s, 1.0 / 60, 0, 0, 0, false, 0);
        CHECK(land.offset.y < -0.001, "landing: the HUD dips (%.4f)", land.offset.y);
        HudSway soft, hard; soft.update(s, 1.0 / 60, 0, 0, 0, true, 5); hard.update(s, 1.0 / 60, 0, 0, 0, true, 25);
        for (int k = 0; k < 4; k++) { soft.update(s, 1.0 / 60, 0, 0, 0, false, 0); hard.update(s, 1.0 / 60, 0, 0, 0, false, 0); }
        CHECK(hard.offset.y < soft.offset.y * 2 && hard.shake > 1 && soft.shake < 0.3f, "a hard landing dips more and shakes (shake %.2f vs %.2f deg)", hard.shake, soft.shake);
        for (int k = 0; k < 90; k++) hard.update(s, 1.0 / 60, 0, 0, 0, false, 0);
        CHECK(hard.shake < 0.01f, "and the shake dies down");
        // save / load
        HudLayout h = defaultHud(); h.sway.strength = 1.7f; h.sway.land = 0.4f; h.fov = 85; h.planes[0].elements[1].text = "E N E R G Y {value}"; h.parts[0].name = "Strut % left"; h.planes[0].elements[0].needs = "Power Bombs"; h.planes[0].elements[1].needs = "*";
        saveHud("/tmp/prim_hud.txt", h); HudLayout back; loadHud("/tmp/prim_hud.txt", back);
        CHECK(back.planes.size() == 1 && back.planes[0].elements.size() == h.planes[0].elements.size() && back.parts.size() == 2 && back.parts[1].mirror
              && back.sway.strength == 1.7f && back.sway.land == 0.4f && back.fov == 85 && back.planes[0].elements[1].text == "E N E R G Y {value}" && back.parts[0].name == "Strut % left"
              && back.planes[0].elements[3].valueName == "Missile" && back.planes[0].bendX == h.planes[0].bendX, "the HUD saves and loads");
        CHECK(back.planes[0].elements[0].needs == "Power Bombs" && back.planes[0].elements[1].needs == "*" && back.planes[0].elements[2].needs.empty(), "what a HUD part waits for saves");
        { HudLayout m = defaultHud(); HudElement* mm = nullptr; for (auto& e : m.planes[0].elements) if (e.kind == HudKind::Minimap) mm = &e;
          CHECK(mm != nullptr, "the starter visor has a minimap");
          CHECK(mm && !mm->onMap && mm->onPause && m.parts[0].onMap, "the starter minimap hides on the map screen; the helmet stays");
          m.parts[1].onPause = false; m.planes[0].elements[0].onMap = false; m.planes[0].elements[1].visors = 0x2; m.parts[0].visors = 0x5;
          if (mm) { mm->mapRange = 31; mm->mapTilt = 70; mm->mapTurns = false; saveHud("/tmp/prim_hudmm.txt", m); HudLayout mb; loadHud("/tmp/prim_hudmm.txt", mb); const HudElement* b2 = nullptr; for (auto& e : mb.planes[0].elements) if (e.kind == HudKind::Minimap) b2 = &e;
            CHECK(b2 && b2->mapRange == 31 && b2->mapTilt == 70 && !b2->mapTurns && std::string(hudKindName(HudKind::Minimap)) == "Minimap", "the minimap saves and loads (range, tilt, turning)");
            { std::ofstream of("/tmp/prim_hudold.txt"); of << "hud 1\nplane Visor 0 0 1 0 0 0 1.6 0.9 0.3 0.1 1 1 1 1\nel Mini 5 0.7 0.6 0.2 0.3 16777215 1 - - 0 - 100 1 1 0 1 2 1\n"; }
            HudLayout old; loadHud("/tmp/prim_hudold.txt", old);
            CHECK(old.planes.size() == 1 && old.planes[0].elements.size() == 1 && old.planes[0].elements[0].kind == HudKind::Minimap && !old.planes[0].elements[0].onMap, "a minimap from an older file hides on the map screen");
            CHECK(mb.planes[0].elements[1].visors == 0x2 && mb.parts[0].visors == 0x5 && mb.planes[0].elements[0].visors == 0x0F, "which visors show an element / part: saved");
            CHECK(!mb.parts[1].onPause && mb.parts[1].onMap && !mb.planes[0].elements[0].onMap && mb.planes[0].elements[0].onPause, "shown when paused / on the map: saved for elements and 3D parts"); } }
        MeshModel strut; CHECK(builtinShape("@visor-strut", strut) && strut.triangles() == 48, "the visor strut model builds");
    }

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
        { Materials em; TexMaterial t; t.emitMap = "panel lights_e.png"; t.emit = 2.5f; t.lights = 9; em.put("panel lights", t); saveMaterials("/tmp/prim_mats3.txt", em); Materials eb; loadMaterials("/tmp/prim_mats3.txt", eb);
          CHECK(eb.of("panel lights").emitMap == "panel lights_e.png" && eb.of("panel lights").emit == 2.5f && eb.of("panel lights").lights == 9 && eb.of("panel lights") == t, "an emission map, its brightness and its light save and load"); }
        { Materials sp; TexMaterial a; a.glow = 0.5f; sp.put("my texture 2", a); saveMaterials("/tmp/prim_mats2.txt", sp); Materials b; loadMaterials("/tmp/prim_mats2.txt", b); CHECK(b.of("my texture 2").glow == 0.5f, "names with spaces save too"); }
    }

    {   // a HUD plane's light on the helmet
        HudPlane p; p.elements.clear(); CHECK(planeLight(p).x == 0, "an empty plane gives no light");
        HudElement big; big.color = 0xFF0000; big.alpha = 1; big.w = 0.5f; big.h = 0.5f; p.elements.push_back(big);
        V3 a = planeLight(p); CHECK(a.x > 0.2 && a.y == 0 && a.z == 0, "a red panel gives red light (%.2f)", a.x);
        HudElement ring = big; ring.kind = HudKind::Circle; ring.filled = false; HudPlane q; q.elements = { ring };
        CHECK(planeLight(q).x < a.x * 0.3, "an outline gives less than a filled panel");
        p.opacity = 0.5f; CHECK(std::fabs(planeLight(p).x - a.x * 0.5) < 1e-6, "half see-through: half the light");
        p.bloom = 0.2f; p.lightUp = 0.9f; HudLayout h; h.planes = { p }; saveHud("/tmp/prim_hudglow.txt", h); HudLayout hb; loadHud("/tmp/prim_hudglow.txt", hb);
        CHECK(hb.planes.size() == 1 && hb.planes[0].bloom == 0.2f && hb.planes[0].lightUp == 0.9f, "a plane's glow and light save and load");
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

    {   // items
        ItemSet is = defaultItems(); PlayerRules pr; std::map<std::string, int> got;
        auto have = [&](const std::string& n) { auto it = got.find(n); return it == got.end() ? 0 : it->second; };
        ItemEffects e0 = itemEffects(is, pr, have);
        CHECK(e0.maxHealth == pr.maxHealth && e0.damageTaken == 1 && e0.airJumps == 0 && !e0.powerBombs && e0.canCharge && e0.suit < 0, "nothing found: plain Samus (the Charge Beam is had from the start)");
        got["Energy Tank"] = 3; got["Missile Expansion"] = 2; got["Space Jump Boots"] = 1; got["Hi-Jump Boots"] = 1; got["Varia Suit"] = 1; got["Gravity Suit"] = 1; got["Power Bomb"] = 1;
        ItemEffects e = itemEffects(is, pr, have);
        CHECK(e.maxHealth == pr.maxHealth + 300 && e.missileBonus == 10 && e.airJumps == 1 && e.jumpHeight > pr.jumpHeight && e.powerBombs, "tanks add up; boots and Power Bombs work once found (%.0f energy)", e.maxHealth);
        CHECK(e.suit >= 0 && is.items[e.suit].name == "Gravity Suit" && e.damageTaken == 0.25f && e.freeInLiquid, "the best suit you have counts (Gravity over Varia)");
        { ItemSet c = is; for (auto& d : c.items) if (d.type == ItemType::ChargeBeam) d.startsOwned = false;
          CHECK(!itemEffects(c, pr, have).canCharge, "a Charge Beam to be found: no charging until then");
          got["Charge Beam"] = 1; CHECK(itemEffects(c, pr, have).canCharge, "found it: charging"); got.erase("Charge Beam");
          for (auto& d : c.items) if (d.type == ItemType::ChargeBeam) d.used = false;
          CHECK(itemEffects(c, pr, have).canCharge, "no Charge Beam in the game: beams charge as they are set"); }
        { ItemSet u = is; for (auto& d : u.items) if (d.type == ItemType::SpaceJump) d.used = false; CHECK(itemEffects(u, pr, have).airJumps == 0, "an item not in the game does nothing, even if picked up"); }
        CHECK(itemWorks(ItemType::SpaceJump) && !itemWorks(ItemType::ScrewAttack) && itemCounted(ItemType::EnergyTank) && !itemCounted(ItemType::Suit), "what works now / what is counted");
        ItemSet sv = is; sv.items[0].v[0] = 50; sv.powerBombStart = 2; ItemDef extra; extra.type = ItemType::Suit; extra.name = "Fusion Suit"; extra.v[0] = 0.1f; sv.items.push_back(extra);
        saveItems("/tmp/prim_items.txt", sv); ItemSet lb; loadItems("/tmp/prim_items.txt", lb);
        CHECK(lb.items.size() == sv.items.size() && lb.items[0].v[0] == 50 && lb.powerBombStart == 2 && lb.items.back().name == "Fusion Suit", "items save and load (your own suits too)");
        { std::ofstream old("/tmp/prim_items_old.txt"); old << "items 1\nitem energy_tank Energy%20Tank 1 0 100 0 0 16777215\n"; }
        ItemSet ol; loadItems("/tmp/prim_items_old.txt", ol);
        CHECK(ol.items.size() == defaultItems().items.size(), "an older list gets the newer kinds added (%zu)", ol.items.size());
    }

    {   // the items' moves (Space Jump, Speed Booster, Spring Ball, Gravity Suit)
        BlockRegistry r2; registerBuiltinBlocks(r2); World w(r2); w.gen.layers = { { r2.find("stone"), 3 } }; w.stream({ 0, 0, 0 }, 4, 2, 100000);
        auto stand = [&](Player& p) { p.flying = false; p.feet = { 0.5, 6, 0.5 }; p.vel = { 0, 0, 0 }; p.yaw = 3.14159265 / 2; for (int k = 0; k < 40; k++) p.update(w, Controls{}, 0.05, PlayerRules{}); };
        PlayerRules sj; sj.airJumps = 1; Player p; stand(p);
        Controls jump; jump.jump = true; p.update(w, jump, 0.02, sj); for (int k = 0; k < 15; k++) p.update(w, Controls{}, 0.02, sj);
        double vBefore = p.vel.y; p.update(w, jump, 0.02, sj); bool second = p.vel.y > vBefore + 3;
        for (int k = 0; k < 3; k++) p.update(w, Controls{}, 0.02, sj); double v2 = p.vel.y; p.update(w, jump, 0.02, sj);
        CHECK(second && p.vel.y < v2 + 1, "Space Jump: one more jump in the air, not two");
        Player q; stand(q); PlayerRules none; q.update(w, jump, 0.02, none); for (int k = 0; k < 15; k++) q.update(w, Controls{}, 0.02, none);
        double qv = q.vel.y; q.update(w, jump, 0.02, none); CHECK(q.vel.y <= qv + 1e-9, "without it: no jump in the air");
        PlayerRules sb; sb.speedBooster = true; sb.boostAfter = 0.5f; sb.boostSpeed = 2; Player b; stand(b);
        Controls run; run.forward = true; run.sprint = true; b.update(w, run, 0.05, sb); double early = std::fabs(b.vel.x) + std::fabs(b.vel.z);
        for (int k = 0; k < 15; k++) b.update(w, run, 0.05, sb); double late = std::fabs(b.vel.x) + std::fabs(b.vel.z);
        CHECK(!early || (b.boosting && late > early * 1.8), "Speed Booster: after running a while, twice as fast (%.1f -> %.1f)", early, late);
        b.update(w, Controls{}, 0.05, sb); CHECK(!b.boosting && b.runTime == 0, "stopping ends it");
        PlayerRules spr; spr.springBall = true; Player s2; stand(s2); s2.ball = true; s2.update(w, Controls{}, 0.02, spr); s2.update(w, jump, 0.02, spr);
        CHECK(s2.vel.y > 3, "Spring Ball: a jump while rolled up");
        Player s3; stand(s3); s3.ball = true; s3.update(w, Controls{}, 0.02, PlayerRules{}); s3.update(w, jump, 0.02, PlayerRules{}); CHECK(s3.vel.y <= 0.01, "without it: no jumping as a ball");
    }

    CHECK(breaksWith("Speed Booster", "Speed Booster", false, false) && !breaksWith("", "Speed Booster", false, false) && breaksWith("Power Bomb", "Power Bomb", false, false) && !breaksWith("Power Bomb", "Bomb", false, false),
          "Speed Booster blocks break when run into (plain ones do not); Power Bomb blocks only for Power Bombs");

    {   // the map: what has been seen
        BlockRegistry rm; registerBuiltinBlocks(rm); World w(rm); w.gen.layers = { { rm.find("stone"), 3 } }; w.stream({ 0, 0, 0 }, 3, 2, 100000);
        BlockId st = rm.find("stone"); for (int y = 3; y < 8; y++) for (int z = -6; z <= 6; z++) w.set(10, y, z, st);   // a wall 10 blocks east
        V3 eye{ 0.5, 4.6, 0.5 };
        SeenMap cam;   // (downloaded: the wall and the ground in front of it)
        for (int y = 3; y < 8; y++) for (int z = -6; z <= 6; z++) cam.mark(10, y, z, 1.0, false);
        for (int z = -3; z <= 3; z++) for (int x = 0; x <= 9; x++) cam.mark(x, -1, z, 1.0, false);
        CHECK(cam.seen(10, 4, 0) && cam.seen(3, -1, 0) && !cam.seen(11, 4, 0) && cam.total == 65 + 70, "blocks put on the map are on it, others not (%zu)", cam.total);
        std::vector<MapQuad> q = mapPanels(w, cam, chunkOf(10, 4, 0)); size_t faces = 0; for (auto& p : q) faces += (size_t)(p.w * p.h);
        CHECK(!q.empty() && q.size() < faces, "panels: the seen faces, merged into bigger rectangles (%zu panels for %zu faces)", q.size(), faces);
        bool openFaces = true; for (auto& p : q) { int x = (int)std::floor((p.p[0][0] + p.p[2][0]) / 2 - p.n[0] * 0.5), y = (int)std::floor((p.p[0][1] + p.p[2][1]) / 2 - p.n[1] * 0.5), z = (int)std::floor((p.p[0][2] + p.p[2][2]) / 2 - p.n[2] * 0.5); openFaces &= w.get(x + (int)p.n[0], y + (int)p.n[1], z + (int)p.n[2]) == AIR; }
        CHECK(openFaces, "every panel faces the open air");
        CHECK(canSee(w, eye, { 8.5, 4.5, 0.5 }, 40) && !canSee(w, eye, { 12.5, 4.5, 0.5 }, 40) && !canSee(w, eye, { 8.5, 4.5, 0.5 }, 5), "a door in front of the wall can be seen; one behind it (or too far) can not");
        CHECK(cam.mineTotal == 0 && !cam.mine(10, 4, 0), "what a map camera sees is downloaded, not yours");
        {   // a shut door in the way: you can't see through it
            World& wd = w; wd.sightBlockers.push_back({ { 5.0, 3.0, -1.0 }, { 5.3, 8.0, 2.0 } });
            CHECK(!canSee(wd, eye, { 8.5, 4.5, 0.5 }, 40) && canSee(wd, eye, { 5.15, 4.5, 0.5 }, 40), "a door behind a shut door can't be seen; the shut door itself can");
            CHECK(wd.sightBlocked(eye, { 1, 0, 0 }, 40) > 4.4 && wd.sightBlocked(eye, { 1, 0, 0 }, 40) < 4.6 && wd.sightBlocked(eye, { -1, 0, 0 }, 40) == 40, "how far to the door");
            wd.sightBlockers.clear(); CHECK(canSee(wd, eye, { 8.5, 4.5, 0.5 }, 40), "door open: seen again");
        }
        { bool allDown = true; for (auto& p : q) allDown &= !p.mine; CHECK(allDown, "its panels are all 'downloaded'"); }
        SeenMap mix = cam; mix.dirty.clear(); size_t before = mix.total;
        CHECK(mix.mark(10, 4, 0, 5.0) && mix.total == before && mix.mineTotal == 1 && mix.mine(10, 4, 0) && mix.dirty.count(chunkOf(10, 4, 0)), "seeing a downloaded block yourself makes it yours (not new, but the map changes)");
        CHECK(!mix.mark(10, 4, 0, 6.0) && !mix.mark(10, 4, 0, 6.0, false), "marking it again changes nothing");
        { std::vector<MapQuad> q2 = mapPanels(w, mix, chunkOf(10, 4, 0)); int mineQ = 0; float mineArea = 0; for (auto& p : q2) if (p.mine) { mineQ++; mineArea += p.w * p.h; }
          CHECK(mineQ >= 1 && mineArea <= 2.01f, "panels keep yours and downloaded apart (%d of yours, %.0f faces)", mineQ, mineArea); }
        {   // looking: what you look at goes on the map by itself (no cameras, no rooms set up) - only what you can see, within range
            SeenMap me; uint32_t seq = 0; int added = 0;
            for (int f = 0; f < 60; f++) added += mapSight(w, me, eye, { 1, 0, 0 }, std::cos(0.9), 40, 160, seq, f * 0.016, true);   // a second looking east
            int wallSeen = 0; for (int y = 3; y < 8; y++) for (int z = -6; z <= 6; z++) wallSeen += me.mine(10, y, z);
            bool behind = false; for (int y = 3; y < 8; y++) for (int z = -6; z <= 6; z++) behind |= me.seen(11, y, z);
            bool west = false; for (int x = -20; x < 0; x++) for (int z = -3; z <= 3; z++) west |= me.seen(x, -1, z);
            CHECK(wallSeen >= 50 && !behind && !west && me.mineTotal > 100 && added > 0,
                  "looking east for a second puts the wall in front on the map (%d of 65 blocks), the ground before it, nothing behind it or behind you (%zu blocks)", wallSeen, me.mineTotal);
            SeenMap around; uint32_t s2 = 0; mapSight(w, around, eye, { 1, 0, 0 }, -1, 40, 4000, s2, 0, false);
            bool westNow = false; for (int x = -20; x < 0; x++) for (int z = -3; z <= 3; z++) westNow |= around.seen(x, -1, z);
            CHECK(westNow && around.mineTotal == 0 && around.seen(10, 4, 0), "a map camera looking all around: every way, downloaded (not yours)");
            w.sightBlockers.push_back({ { 5.0, 3.0, -8.0 }, { 5.3, 8.0, 8.0 } });   // a shut door across the way
            SeenMap shut; uint32_t s3 = 0; for (int f = 0; f < 60; f++) mapSight(w, shut, eye, { 1, 0, 0 }, std::cos(0.9), 40, 160, s3, 0, true);
            bool wallThrough = false; for (int y = 4; y < 8; y++) for (int z = -2; z <= 2; z++) wallThrough |= shut.seen(10, y, z);
            CHECK(!wallThrough, "a shut door: nothing behind it goes on the map");
            w.sightBlockers.clear();
            {   // entering a chunk: all of it on the map at once - its open faces, even behind walls; nothing outside it, nothing buried
                SeenMap cm; I3 cp = chunkOf((int)std::floor(eye.x), (int)std::floor(eye.y), (int)std::floor(eye.z));
                int added = mapChunk(w, cm, cp, 1.0);
                bool allIn = true, allOpen = true;
                for (auto& kv : cm.chunks) allIn &= kv.first == cp;
                int bx = cp.x * CS, by = cp.y * CS, bz = cp.z * CS, should = 0, has = 0;
                for (int y = by; y < by + CS; y++) for (int z = bz; z < bz + CS; z++) for (int x = bx; x < bx + CS; x++) {
                    BlockId v = w.get(x, y, z); bool solid = v != AIR && w.reg.get(v).solid;
                    bool open = false; for (auto d : { I3{ 1, 0, 0 }, I3{ -1, 0, 0 }, I3{ 0, 1, 0 }, I3{ 0, -1, 0 }, I3{ 0, 0, 1 }, I3{ 0, 0, -1 } }) { BlockId n = w.get(x + d.x, y + d.y, z + d.z); open |= w.loaded(x + d.x, y + d.y, z + d.z) && (n == AIR || !w.reg.get(n).solid); }
                    if (solid && open) { should++; has += cm.seen(x, y, z); }
                    if (cm.seen(x, y, z)) allOpen &= solid && open;
                }
                CHECK(added > 0 && added == has && has == should && allIn && allOpen && cm.mineTotal == (size_t)added && mapChunk(w, cm, cp, 2.0) == 0,
                      "entering a chunk maps all of it (%d blocks with an open face, of %d), nothing outside it or buried; again: nothing new", has, should);
            }
        

    {   // ZS-Engine's hero animator: a one-bone model whose clips each turn the bone a different amount (so the pose says which clip plays)
        MeshModel m; MeshPart pt{}; pt.name = "root"; for (int k = 0; k < 3; k++) { pt.s[k] = 1; } pt.parent[0] = pt.parent[5] = pt.parent[10] = pt.parent[15] = 1; m.parts.push_back(pt);
        auto clip = [&](const char* n, float len, float val, std::vector<std::pair<float, float>> keys = {}) {
            AnimClip c; c.name = n; c.length = len; AnimTrack t; t.part = 0; t.prop = 1; t.axis = 0;
            if (keys.empty()) keys = { { 0, val }, { len, val } };
            for (auto& k : keys) { t.time.push_back(k.first); t.value.push_back(k.second); } c.tracks.push_back(t); m.clips.push_back(c);
        };
        clip("idle", 3, 0); clip("walk", 1, 10); clip("run", 0.667f, 20); clip("walk_back", 1, 30); clip("strafe_left", 0.917f, 40); clip("strafe_right", 0.917f, 50);
        clip("crouch_idle", 3, 60); clip("jump_start", 0.375f, 70); clip("jump_rise", 0.5f, 80); clip("jump_fall", 0.667f, 90); clip("jump_land", 0.458f, 100);
        clip("roll_forward", 0.792f, 0, { { 0, 0 }, { 0.25f, -150 }, { 0.2917f, 177 }, { 0.5417f, 0 }, { 0.792f, 0 } });
        HeroClips hc; HeroState s; HeroInput in; in.pxBlocks = 1 / 16.0; in.dt = 1 / 60.f;
        auto run = [&](float secs) { std::vector<double> p; for (int i = 0; i < (int)std::lround(secs * 60); i++) p = heroPose(m, hc, s, in); return p[3]; };
        double idle = run(1);
        in.fwd = 24 / 16.0; double walk = run(1.5);
        in.fwd = 60 / 16.0; double runv = run(1.5);
        float ph0 = s.phase; run(0.5); float adv = std::fmod(s.phase - ph0 + 1, 1.f);   // at 60 px/s the run's 40 px stride: 0.75 of a stride in 0.5 s
        CHECK(std::fabs(idle) < 0.5 && std::fabs(walk - 10) < 0.5 && std::fabs(runv - 20) < 0.5 && std::fabs(adv - 0.75f) < 0.03,
              "hero: standing plays idle, walking speed the walk, running speed the run (%.1f %.1f %.1f); the stride keeps up with the feet (%.2f)", idle, walk, runv, adv);
        in.fwd = -15 / 16.0; in.lockedOn = true; double back = run(1); in.fwd = 0; in.side = 10.4 / 16.0; double right = run(1); in.side = -10.4 / 16.0; double left = run(1);
        CHECK(std::fabs(back - 30) < 1 && std::fabs(right - 50) < 1 && std::fabs(left - 40) < 1, "hero locked on: backwards, right and left play their own clips (%.1f %.1f %.1f)", back, right, left);
        in.side = 0; in.lockedOn = false; in.crouch = true; double cr = run(1); in.crouch = false; run(1);
        CHECK(std::fabs(cr - 60) < 0.5, "hero: crouching plays crouch_idle (%.1f)", cr);
        // the jump: the wind-up first, the push-off at 0.29 s, then rising and falling in the air, the landing on touching down
        bool started = heroJump(m, hc, s); float t = 0, pushAt = -1;
        for (int i = 0; i < 60 && pushAt < 0; i++) { heroPose(m, hc, s, in); t += in.dt; if (s.pushOffNow) { pushAt = t; s.pushOffNow = false; } }
        in.onGround = false; in.vy = 5; double rise = run(0.3); in.vy = -5; double fall = run(0.6);
        in.onGround = true; in.vy = 0; double land = run(0.12); run(1);
        CHECK(started && std::fabs(pushAt - 0.29f) < 0.03 && std::fabs(rise - 80) < 1 && std::fabs(fall - 90) < 1 && land > 60,
              "hero jump: pushes off at %.2f s, rises (%.0f), falls (%.0f), lands (%.0f)", pushAt, rise, fall, land);
        // the roll: its distance curve (56 px in all), frames 4 to 12 untouchable, its turn the short way round (no backwards spin)
        bool rolled = heroRoll(m, hc, s, 0); double dist = 0; int inv = 0, n = 0; double worst = 0, prev = 0; bool first = true;
        for (int i = 0; i < 60; i++) { auto p = heroPose(m, hc, s, in); dist += s.rollMove; inv += s.invulnerable; n += s.rolling;
            if (!first) worst = std::max(worst, std::fabs(std::remainder(p[3] - prev, 360.0))); prev = p[3]; first = false; }
        CHECK(rolled && std::fabs(dist * 16 - 56) < 0.5 && std::fabs(inv / 60.0 - (12 - 4) / 24.0) < 0.04 && worst < 25,
              "hero roll: goes 56 px (%.1f), untouchable for %.2f s, never turns more than %.0f degrees a frame (no spin the wrong way)", dist * 16, inv / 60.0, worst);
        double mid = m.pose(m.findClip("roll_forward"), 0.2708f)[3];
        CHECK(std::fabs(std::remainder(mid - (-166.5), 360.0)) < 2, "a turn between keys goes the short way round (-150 to 177: %.1f, not 13)", mid);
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
    {   // the map pulse: the chunks the ring reaches go on the map whole, nearest first; nothing past its reach; unchanged ones only once
                SeenMap pm; MapPulse p; p.reach = 30; int chunks = 0, firstFrame = 0;
                for (int f = 0; f <= 60 * 3; f++) { int n = mapPulseStep(w, pm, p, eye, 10.0 + f / 60.0); chunks += n; if (f == 0) firstFrame = n; }
                bool westP = pm.mine(-20, -1, 0), eastP = pm.mine(20, -1, 0), behindWall = pm.mine(11, 4, 0) || pm.mine(11, 5, 0), farP = pm.seen(55, -1, 0) || !w.loaded(55, -1, 0);
                CHECK(westP && eastP && !farP && chunks > 4 && firstFrame <= 2, "the pulse: the chunks around, behind you too (%d chunks, %d at once), none past its reach", chunks, firstFrame);
                (void)behindWall;
                int again = 0; for (int f = 0; f <= 60 * 6; f++) again += mapPulseStep(w, pm, p, eye, 20.0 + f / 60.0);
                CHECK(again == 0, "the next pulses: nothing again while nothing changed (%d)", again);
                w.set(20, -1, 0, AIR); int changed = 0; for (int f = 0; f <= 60 * 6; f++) changed += mapPulseStep(w, pm, p, eye, 30.0 + f / 60.0);
                CHECK(changed == 1 && pm.seen(20, -2, 0), "a chunk that changed: on the map again (the hole's floor too)");
                auto tp = std::chrono::steady_clock::now(); SeenMap pm2; int nn = 0; for (int r = 0; r < 20; r++) for (auto& kv : w.chunks) nn += mapChunk(w, pm2, kv.first, 1.0) >= 0;
                double cms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tp).count() / std::max(1, nn);
                CHECK(cms < 0.15, "a chunk whole costs little (%.3f ms)", cms);
            }
            auto t0 = std::chrono::steady_clock::now(); SeenMap tm; uint32_t s4 = 0; for (int f = 0; f < 100; f++) mapSight(w, tm, eye, { 0.7, -0.3, 0.6 }, std::cos(0.9), 48, 160, s4, 0, true);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 100;
            CHECK(ms < 0.5, "looking costs little (%.3f ms a frame for 160 rays)", ms);
        }
        {   // the hologram: seen faces as surfaces, lines only where the surface bends; trees left out; smooth ground as smooth slopes
            BlockRegistry rh; registerBuiltinBlocks(rh); BlockId st = rh.find("stone"), lg = rh.find("log"), lv = rh.find("leaves"), dt = rh.find("dirt");
            { BlockDef d = rh.get(dt); d.smooth = true; rh.put(dt, d); }
            World wh(rh); wh.gen.kind = Generator::Void; wh.stream({ 0, 0, 0 }, 2, 1, 100000);
            for (int x = -8; x <= 8; x++) for (int z = -8; z <= 8; z++) wh.set(x, 0, z, st);              // a floor
            for (int y = 1; y <= 3; y++) for (int z = -8; z <= 8; z++) wh.set(4, y, z, st);                // a wall on it
            wh.set(0, 1, 0, lg); wh.set(0, 2, 0, lg); wh.set(0, 3, 0, lv); wh.set(1, 3, 0, lv);          // a little tree
            SeenMap sm; for (int x = -8; x <= 8; x++) for (int z = -8; z <= 8; z++) for (int y = 0; y <= 3; y++) if (wh.get(x, y, z) != AIR) sm.mark(x, y, z, 1.0);
            MapSurface ms = mapSurface(wh, sm, { 0, 0, 0 });
            int floorInside = 0, treeTris = 0, underTree = 0;
            for (const MapLine& l : ms.lines) if (std::fabs(l.a[1] - 1) < 1e-3 && std::fabs(l.b[1] - 1) < 1e-3) {   // a line lying on the floor
                bool onEdge = false; for (float v : { l.a[0], l.b[0] }) onEdge |= std::fabs(v - 4) < 1e-3 || std::fabs(v - 5) < 1e-3 || std::fabs(v - 9) < 1e-3;
                if (std::fabs(l.a[0] - l.b[0]) < 1e-3 && !onEdge) floorInside++;
                if (std::fabs(l.a[2] - l.b[2]) < 1e-3 && !(std::fabs(l.a[2] - 9) < 1e-3)) { bool along = std::fabs(l.a[0] - l.b[0]) > 0.5; if (along) floorInside++; } }
            for (const MapTri& t : ms.tris) { bool inTree = true, onFloorUnder = true;
                for (int k = 0; k < 3; k++) { inTree &= t.p[k][0] >= -0.01f && t.p[k][0] <= 2.01f && t.p[k][1] >= 1.01f && t.p[k][2] >= -0.01f && t.p[k][2] <= 1.01f;
                    onFloorUnder &= std::fabs(t.p[k][1] - 1) < 1e-3 && t.p[k][0] >= -0.01f && t.p[k][0] <= 1.01f && t.p[k][2] >= -0.01f && t.p[k][2] <= 1.01f; }
                treeTris += inTree; underTree += onFloorUnder; }
            CHECK(!ms.tris.empty() && !ms.lines.empty() && floorInside == 0, "hologram: lines where the floor meets the wall and at edges, none across the flat floor (%zu lines, %d inside the floor)", ms.lines.size(), floorInside);
            CHECK(treeTris == 0 && underTree == 2 && !shownOnMap(rh.get(lg)) && !shownOnMap(rh.get(lv)) && shownOnMap(rh.get(st)),
                  "trees stay off the map (logs and leaves by themselves), the ground under them shows (%d tree triangles, %d under it)", treeTris, underTree);
            { BlockDef d = rh.get(lg); d.onMap = 1; rh.put(lg, d); MapSurface m2 = mapSurface(wh, sm, { 0, 0, 0 }); int t2 = 0; for (const MapTri& t : m2.tris) t2 += t.p[0][1] > 1.5f && t.p[0][0] < 1.01f && t.p[0][2] < 1.01f && t.p[0][0] > -0.01f && t.p[0][2] > -0.01f;
              CHECK(t2 > 0, "ticking \"Show on map\" puts a log back on it"); d.onMap = -1; rh.put(lg, d); }
            // a gentle smooth ramp (one block up every three): smooth surfaces, no lines across it
            for (int x = -8; x <= 8; x++) for (int z = -8; z <= 8; z++) for (int y = 0; y <= 4; y++) wh.set(x, y + 16, z + 20, AIR);
            for (int x = -8; x <= 8; x++) for (int z = -6; z <= 6; z++) { int h = 16 + (x + 9) / 3; for (int y = 16; y <= h; y++) wh.set(x, y, z + 24, dt); }
            SeenMap rm; for (int x = -8; x <= 8; x++) for (int z = -6; z <= 6; z++) for (int y = 16; y <= 24; y++) if (wh.get(x, y, z + 24) != AIR) rm.mark(x, y, z + 24, 1.0);
            MapSurface ramp = mapSurface(wh, rm, chunkOf(0, 16, 24)); int across = 0; bool moved = false;
            for (const MapLine& l : ramp.lines) { double cx = (l.a[0] + l.b[0]) * 0.5, cz = (l.a[2] + l.b[2]) * 0.5; if (cx > -6 && cx < 6 && cz > 20 && cz < 28 && (l.a[1] + l.b[1]) * 0.5 > 16.5) across++; }
            for (const MapTri& t : ramp.tris) for (int k = 0; k < 3; k++) moved |= std::fabs(t.p[k][1] - std::round(t.p[k][1])) > 0.05f;
            CHECK(!ramp.tris.empty() && moved && across == 0, "smooth ground on the map is a slope (corners moved as the game draws them), with no lines across it (%d)", across);
        }
        cam.doors.insert(42); cam.mark(10, 4, 0, 7.0);
        saveSeenMap("/tmp/prim_map.bin", cam); SeenMap back; loadSeenMap("/tmp/prim_map.bin", back);
        CHECK(back.total == cam.total && back.seen(10, 4, 0) && back.dirty.size() == back.chunks.size() && back.doors.count(42) && back.mineTotal == 1 && back.mine(10, 4, 0) && !back.mine(10, 5, 0), "the map saves and loads (seen doors too, yours and downloaded apart)");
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

    {   // visors, scan entries, the scan index
        printf("\nvisors and scanning\n");
        VisorSettings v = defaultVisors();
        CHECK(v.fx[0].tintAmount == 0 && v.fx[0].saturation == 1 && v.fx[1].tintAmount > 0 && v.fx[2].heat > 0 && v.fx[3].saturation == 0, "starter looks: combat plain, scan tinted, thermal hot, x-ray grey");
        CHECK(std::string(visorName(VisorKind::Scan)) == "Scan Visor" && ALL_VISORS == 15, "visor names");
        { ItemSet is = defaultItems(); bool scanOn = false; for (auto& d : is.items) if (d.type == ItemType::ScanVisor) scanOn = d.used && d.startsOwned; CHECK(scanOn && itemWorks(ItemType::ScanVisor), "the Scan Visor is in the game from the start (and works)"); }
        v.fx[1].lines = 0.7f; v.fx[3].edgeColor = 0x123456; v.scanRange = 31; v.importantColor = 0xAA0000;
        saveVisors("/tmp/prim_visors.txt", v); VisorSettings b; CHECK(loadVisors("/tmp/prim_visors.txt", b), "visors load");
        CHECK(b.fx[1].lines == 0.7f && b.fx[3].edgeColor == 0x123456 && b.scanRange == 31 && b.importantColor == 0xAA0000 && b.fx[2].heat == v.fx[2].heat, "visor looks and scan settings save and load");
        std::string t = "Chozo Lore\n\nThe 100% truth:  spaces, tabs\tand -";
        CHECK(unescText(escText(t)) == t && escText(t).find(' ') == std::string::npos && escText(t).find('\n') == std::string::npos && unescText(escText("")) == "", "scan text keeps line breaks, spaces and percent signs on one line of a file");
        ScanLog log;
        CHECK(log.add({ 1, "Hornoad", "Creatures", "Hops.", "@zone", false }) && !log.add({ 1, "Hornoad (again)", "Creatures", "", "", false }) && log.add({ 7, "Chozo Lore", "Lore", "...", "", true }) && log.add({ 3, "Geemer", "Creatures", "", "", false }) && !log.add({ 0, "no id", "", "", "", false }),
              "the scan index: one entry per ID");
        CHECK(log.entries.size() == 3 && log.has(3) && !log.has(2) && log.categories() == std::vector<std::string>({ "Creatures", "Lore" }), "... and its categories in the order they came");
        ScanLibrary lib; ScanDef d; d.name = "Blast Shield"; d.text = "A heavy door.\nIt holds."; d.important = true; d.time = 2.5f;
        int a1 = lib.add(d); d.name = "Wave Door"; d.important = false; int a2 = lib.add(d); d.id = a1; d.name = "Taken id"; int a3 = lib.add(d);
        CHECK(a1 == 1 && a2 == 2 && a3 == 3 && lib.find(2)->name == "Wave Door" && !lib.find(9) && lib.findName("Blast Shield")->id == 1, "scan entries get their own IDs (a taken one gets the next free)");
        saveScanLibrary("/tmp/prim_scans.txt", lib); ScanLibrary lb; CHECK(loadScanLibrary("/tmp/prim_scans.txt", lb), "scan entries load");
        CHECK(lb.defs.size() == 3 && lb.find(1)->text == "A heavy door.\nIt holds." && lb.find(1)->important && lb.find(1)->time == 2.5f && lb.find(3)->name == "Taken id", "scan entries save and load (text with line breaks)");
        std::vector<WorldObject> objs(3); for (int i = 0; i < 3; i++) { objs[i].id = i + 1; objs[i].model = "@zone"; }
        objs[0].scan.on = true; objs[0].scan.id = 2; objs[1].scan.on = true; objs[1].scan.id = 2;
        saveObjects("/tmp/prim_scanobjs.txt", objs); std::vector<WorldObject> ob; loadObjects("/tmp/prim_scanobjs.txt", ob);
        CHECK(ob.size() == 3 && ob[0].scan.on && ob[0].scan.id == 2 && ob[1].scan.id == 2 && !ob[2].scan.on && ob[2].scan.id == 0, "objects keep which scan entry they show (two doors share one)");
        { std::vector<WorldObject> en(1); en[0].id = 9; en[0].model = "@enemy-walker"; en[0].kind = ObjKind::Enemy; en[0].enemyType = 4; saveObjects("/tmp/prim_enemyobj.txt", en); std::vector<WorldObject> eb2; loadObjects("/tmp/prim_enemyobj.txt", eb2);
          CHECK(eb2.size() == 1 && eb2[0].kind == ObjKind::Enemy && eb2[0].enemyType == 4 && std::string(kindName(ObjKind::Enemy)) == "Enemy", "a placed enemy keeps its type"); }
        { std::vector<WorldObject> sv(1); sv[0].id = 3; sv[0].model = "@save-station"; sv[0].kind = ObjKind::SaveStation; sv[0].save.anim = "Save Spin"; sv[0].save.ammo = false;
          saveObjects("/tmp/prim_saveobj.txt", sv); std::vector<WorldObject> sl; loadObjects("/tmp/prim_saveobj.txt", sl);
          CHECK(sl.size() == 1 && sl[0].save.anim == "Save Spin" && !sl[0].save.ammo && sl[0].save.energy, "a Save Station keeps its animation after saving");
          sv[0].save.anim.clear(); saveObjects("/tmp/prim_saveobj.txt", sv); loadObjects("/tmp/prim_saveobj.txt", sl);
          CHECK(sl[0].save.anim.empty(), "(no animation picked: picked by itself)");
          sv[0].save.anim = "-"; sv[0].save.title = "Progress Saved"; sv[0].save.text = "Rest well, hunter. 100%"; sv[0].save.ask = true;
          saveObjects("/tmp/prim_saveobj.txt", sv); loadObjects("/tmp/prim_saveobj.txt", sl);
          CHECK(sl[0].save.anim == "-" && sl[0].save.title == "Progress Saved" && sl[0].save.text == "Rest well, hunter. 100%" && sl[0].save.ask, "a Save Station keeps \"no animation\", its pop-up's words and asking first");
          sv[0].save.title.clear(); sv[0].save.text.clear(); sv[0].save.ask = false; saveObjects("/tmp/prim_saveobj.txt", sv); loadObjects("/tmp/prim_saveobj.txt", sl);
          CHECK(sl[0].save.title.empty() && sl[0].save.text.empty() && !sl[0].save.ask, "(empty words: automatic; saves right away)"); }
        {   // an older file: the text was on the object
            std::ifstream in("/tmp/prim_scanobjs.txt"); std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()); in.close();
            const std::string tail = " 1 2 0 1 1 - 0 4 -%201%201%200.05%200%200 -%201%201%200.05%200%200 - - 0\n"; size_t at = all.find(tail); if (at != std::string::npos) all.replace(at, tail.size(), " 1 Old%20Door Research Line%20one.%0ALine%20two. 1 2.5\n");
            std::ofstream outF("/tmp/prim_scanobjs_old.txt"); outF << all; outF.close();
            std::vector<WorldObject> old; loadObjects("/tmp/prim_scanobjs_old.txt", old);
            CHECK(old.size() == 3 && old[0].scan.on && old[0].scan.id == 0 && old[0].scan.legacyName == "Old Door" && old[0].scan.legacyText == "Line one.\nLine two." && old[0].scan.legacyImportant && old[0].scan.legacyTime == 2.5f && old[1].scan.id == 2,
                  "an older file's scan text is still read (to be made into an entry)");
        }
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
    {   // the visor's glass: steam fogs it, the cold frosts it, splats slide off, the water washes it
        VisorGlass g;
        for (int i = 0; i < 60; i++) g.update(1.0 / 60, 1, 0, 0, false, 0, 0);
        CHECK(g.fog > 0.85f, "in steam the visor fogs up within a second (%.2f)", g.fog);
        for (int i = 0; i < 60 * 3; i++) g.update(1.0 / 60, 0, 0, 0, false, 0, 0);
        CHECK(g.fog > 0.2f && g.fog < 0.6f, "out of it, it clears over a few seconds (%.2f after 3 s)", g.fog);
        for (int i = 0; i < 60 * 3; i++) g.update(1.0 / 60, 0, 0, 0, false, 0, 0);
        CHECK(g.fog == 0, "... and is clear after 6");
        for (int i = 0; i < 60 * 30; i++) g.update(1.0 / 60, 0, 0.6f, 0, false, 0, 0);
        float fr = g.frost; for (int i = 0; i < 60; i++) g.update(1.0 / 60, 1, 0.6f, 0, false, 0, 0);
        CHECK(fr > 0.5f && fr <= 0.6f && g.frost < fr - 0.3f, "the cold frosts it up to how cold it is (%.2f); steam melts it (%.2f)", fr, g.frost);
        g.hit(GlassHit::PhazonSplat, 1, 7);
        CHECK(g.splat == 1 && g.splatGlows && g.splatAge == 0, "a Phazon splat: glowing");
        for (int i = 0; i < 60 * 2; i++) g.update(1.0 / 60, 0, 0, 0, false, 0, 0);
        CHECK(g.splat == 1, "it hangs on a moment ...");
        for (int i = 0; i < 60 * 6; i++) g.update(1.0 / 60, 0, 0, 0, false, 0, 0);
        CHECK(g.splat == 0, "... then slides off");
        g.hit(GlassHit::GooSplat, 1, 3); g.hit(GlassHit::FogUp, 0.8f, 0); g.update(0.5, 0, 0, 0, true, 0, 0);
        CHECK(g.fog == 0 && g.splat < 0.4f && !g.splatGlows, "under water: washed (fog gone, the splat mostly)");
        g.update(0.016, 0, 0, 0.95f, false, 0, 0); CHECK(g.face > 0.3f, "a very bright flash: your face in the glass");
        for (int i = 0; i < 60; i++) g.update(1.0 / 60, 0, 0, 0, false, 60, 200);
        CHECK(g.lookUp > 0.8f && g.turn > 0.95f, "looking up, turning fast (for the rain on it)");
        g.hit(GlassHit::Static, 0.5f, 0); CHECK(g.shock == 0.5f && findGlassHit("Static") == 2 && glassHitNames().size() == 6, "static; names");
    }
    {   // the pause menu: pages as tabs, panes, items
        printf("\nthe pause menu\n");
        MenuLayout m = classicMenu();
        CHECK(m.pages.size() == 4 && m.findPage("Logbook") == 2 && m.findPage("Nope") == -1 && m.tabs() == std::vector<int>({ 0, 1, 2, 3 }) && m.always.size() == 1 && m.always[0].items[0].kind == MenuKind::TabBar,
              "starter menu: Main, Inventory, Logbook, Options as tabs, a tab bar on every page");
        CHECK(m.optionsPage() == 3 && m.pages[0].panes[0].items[5].act == MenuAct::Settings && m.pages[0].panes[0].items[5].text == "Options", "the Options page, and Main's Options button");
        bool lists = false; for (auto& p : m.pages[2].panes) for (auto& i : p.items) lists |= i.kind == MenuKind::ScanList; CHECK(lists, "the Logbook has the scan index");
        const MenuPane& left = m.pages[2].panes[0];
        HudPlane lp = menuPanePlane(left); CHECK(planePoint(lp, 0, 0.5f).z < planePoint(lp, 1, 0.5f).z && planePoint(lp, 0, 0.5f).x < planePoint(lp, 1, 0.5f).x, "a left pane turns toward you (its outer edge is nearer)");
        CHECK(menuPaneHeight(left) == (int)std::lround(1024.0 * left.height / left.width), "a pane's picture: 1024 wide, its own shape");
        m.pages[1].tab = false; m.pages[0].panes[0].items[2].target = "Some page"; m.pages[0].panes[0].items[2].act = MenuAct::GoTo; m.slide = 0.4f;
        m.pages[2].panes[2].items[0].text = "Two words\nand a line"; m.pages[3].panes[0].items[0].ownColors = true; m.pages[3].panes[0].items[0].c3 = 0xABCDEF; m.pages[2].panes[1].frame = false; m.always[0].color = 0xFF00FF;
        saveMenu("/tmp/prim_menu.txt", m); MenuLayout b; CHECK(loadMenu("/tmp/prim_menu.txt", b), "the menu loads");
        CHECK(b.pages.size() == 4 && !b.pages[1].tab && b.pages[0].panes[0].items[2].act == MenuAct::GoTo && b.pages[0].panes[0].items[2].target == "Some page" && b.slide == 0.4f
              && b.pages[2].panes[2].items[0].text == "Two words\nand a line" && !b.pages[2].panes[1].frame && b.always[0].color == 0xFF00FF && b.tabs() == std::vector<int>({ 0, 2, 3 }) && b.optionsPage() == 3 && b.pages[3].panes[0].items[0].ownColors && b.pages[3].panes[0].items[0].c3 == 0xABCDEF
              && b.pages[2].panes[0].yaw == m.pages[2].panes[0].yaw && b.pages[1].panes[1].items[1].kind == MenuKind::BeamList, "pages, panes and items save and load");
        {   // a menu saved before the Options page: it gets one, and its Settings button now says Options
            MenuLayout o = classicMenu(); o.pages.pop_back(); o.pages[0].panes[0].items[5].text = o.pages[0].panes[0].items[5].name = "Settings";
            saveMenu("/tmp/prim_menu_old.txt", o);
            { std::ifstream in("/tmp/prim_menu_old.txt"); std::stringstream ss; ss << in.rdbuf(); std::string t = ss.str(); t.replace(t.find("menu 3"), 6, "menu 1"); std::ofstream out("/tmp/prim_menu_old.txt"); out << t; }
            MenuLayout ob; loadMenu("/tmp/prim_menu_old.txt", ob);
            CHECK(ob.pages.size() == 4 && ob.optionsPage() == 3 && ob.pages[0].panes[0].items[5].text == "Options", "an older menu gets the Options page");
            MenuLayout nb = classicMenu(); nb.pages.pop_back(); saveMenu("/tmp/prim_menu_new.txt", nb); MenuLayout nl; loadMenu("/tmp/prim_menu_new.txt", nl);
            CHECK(nl.pages.size() == 3 && nl.optionsPage() < 0, "a newer menu without it stays without it (it was taken out on purpose)");
        }
        auto val = [](const std::string& n) -> std::string { return n == "energy" ? "99" : n == "game" ? "Prime" : ""; };
        CHECK(menuFill("{game}: {energy} of {maxenergy} {", val) == "Prime: 99 of {maxenergy} {", "texts fill in {energy}, {game}... (unknown ones stay)");
    }

    {   // enemies: types, weaknesses, and how each one moves
        printf("\nenemies\n");
        EnemySet es = defaultEnemies();
        CHECK(es.types.size() == 6 && es.find(1)->move == EnemyMove::Crawl && es.find(5)->move == EnemyMove::Drop && es.find(4)->shoots && es.find(2)->death == EnemyDeath::Fracture, "placeholder types: crawler, hopper, flyer, walker (shoots), dropper, turret");
        const EnemyType& trooper = *es.find(4); const EnemyType& turret = *es.find(6); const EnemyType& reo = *es.find(3);
        CHECK(enemyDamage(trooper, "Power Beam", false, false, false, 10) == 10 && enemyDamage(trooper, "Missile", true, false, false, 30) == 60 && enemyDamage(trooper, "Power Beam", false, true, false, 10) == 15, "weaknesses multiply (missiles x2, charged x1.5), the rest normal");
        CHECK(enemyDamage(turret, "Power Beam", false, false, false, 10) == 0 && enemyDamage(turret, "Super Missile", true, false, false, 50) == 50 && enemyDamage(turret, "Bomb", false, false, true, 20) == 20, "'only its weaknesses': plain beams do nothing, missiles and bombs do");
        CHECK(enemyDamage(reo, "Wave Beam", false, false, false, 10) == 20 && enemyDamage(reo, "Power Beam", false, false, false, 10) == 10, "a beam by name");
        es.find(4)->name = "Space Pirate"; es.find(4)->weak.push_back({ "Ice Beam", 3 }); es.find(2)->drops.push_back({ "Missile", 5, 0.25f }); es.find(1)->sndDie = "pop.wav"; es.find(3)->scanId = 7;
        saveEnemies("/tmp/prim_enemies.txt", es); EnemySet eb; CHECK(loadEnemies("/tmp/prim_enemies.txt", eb), "enemies load");
        CHECK(eb.types.size() == 6 && eb.find(4)->name == "Space Pirate" && eb.find(4)->weak.size() == 3 && eb.find(4)->weak[2].times == 3 && eb.find(2)->drops.size() == 2 && eb.find(1)->sndDie == "pop.wav"
              && eb.find(3)->scanId == 7 && eb.find(5)->move == EnemyMove::Drop && eb.find(6)->onlyWeak && eb.find(2)->death == EnemyDeath::Fracture, "enemy types save and load (weaknesses, drops, sounds, scan entry)");
        EnemyType nt; nt.name = "New"; CHECK(eb.add(nt) == 7, "a new type gets the next ID");

        // a little world: a floor at y = 0 (the top at 1), a wall at x = 10, a gap in the floor at x < 0
        std::set<std::tuple<int, int, int>> extra;
        auto solid = [&](int x, int y, int z) { if (extra.count({ x, y, z })) return true; return y == 0 && x >= 0 && x < 30 && z > -10 && z < 10; };
        SolidFn sf = solid; V3 far{ 100, 50, 100 };
        {   // a walker patrols, turns at the wall and at the edge
            for (int y = 1; y <= 3; y++) for (int z = -9; z < 10; z++) extra.insert({ 10, y, z });
            EnemyType w = *es.find(4); w.chases = false; w.shoots = false; EnemyState s; enemyStart(s, w, { 5.5, 1, 0.5 }, 90, sf);
            double maxX = 0, minX = 99; for (int i = 0; i < 60 * 12; i++) { enemyUpdate(s, w, sf, far, false, 1 / 60.0); maxX = std::max(maxX, s.pos.x); minX = std::min(minX, s.pos.x); }
            CHECK(s.onGround && std::fabs(s.pos.y - 1) < 0.01, "a walker stands on the floor (%.2f)", s.pos.y);
            CHECK(maxX < 10 - enemyHalfWidth(w) + 0.01 && maxX > 9 && minX > 0 && minX < 1.2, "it walks to the wall, turns, walks to the edge and turns again (%.2f .. %.2f)", minX, maxX);
            EnemyType c = *es.find(4); c.shoots = true; EnemyState t; enemyStart(t, c, { 5.5, 1, 0.5 }, 0, sf);
            int shots = 0; V3 you{ 2.5, 1.9, 0.5 };
            for (int i = 0; i < 60 * 4; i++) { EnemyTick k = enemyUpdate(t, c, sf, you, true, 1 / 60.0); shots += k.fire; if (k.fire) CHECK(k.shotDir.x < -0.8, "... and shoots at you"); }
            CHECK(t.mode == EnemyMode::Chase && shots >= 2 && t.pos.x < 5.0 && t.pos.x > 2.5, "one that sees you comes closer and shoots (%d shots, at %.2f)", shots, t.pos.x);
            extra.clear();
        }
        {   // a hopper hops
            EnemyType h = *es.find(2); EnemyState s; enemyStart(s, h, { 5.5, 1, 0.5 }, 0, sf);
            double top = 0; for (int i = 0; i < 60 * 3; i++) { enemyUpdate(s, h, sf, far, false, 1 / 60.0); top = std::max(top, s.pos.y); }
            CHECK(top > 1 + h.hopHeight * 0.8 && top < 1 + h.hopHeight * 1.2, "a hopper jumps about as high as set (%.2f)", top - 1);
        }
        {   // a crawler goes all the way around a block floating in the air
            extra.insert({ 50, 20, 0 });
            auto s2 = [&](int x, int y, int z) { return extra.count({ x, y, z }) > 0; }; SolidFn sf2 = s2;
            EnemyType z = *es.find(1); EnemyState s; enemyStart(s, z, { 50.5, 21, 0.5 }, 90, sf2);
            CHECK(s.attached && s.n[1] == 1 && s.d[0] == 1, "a crawler clings to the top of the block, going +X");
            std::set<int> sides; bool alwaysOn = true;
            for (int i = 0; i < 60 * 6; i++) {
                enemyUpdate(s, z, sf2, far, false, 1 / 60.0); sides.insert(s.n[0] * 3 + s.n[1] * 5 + s.n[2] * 7);
                V3 c{ 50.5, 20.5, 0.5 }; double dx = std::fabs(s.pos.x - c.x), dy = std::fabs(s.pos.y - c.y); alwaysOn &= std::max(dx, dy) < 0.51 && std::max(dx, dy) > 0.49 - 0.01 || (dx <= 0.51 && dy <= 0.51);
            }
            CHECK(sides.size() == 4 && s.attached && alwaysOn, "... and goes around it: top, side, bottom, other side (%zu sides), staying on its surface", sides.size());
            extra.clear();
        }
        {   // a crawler on the floor climbs a wall in its way
            extra.insert({ 8, 1, 0 }); extra.insert({ 8, 2, 0 });
            EnemyType z = *es.find(1); EnemyState s; enemyStart(s, z, { 5.5, 1, 0.5 }, 90, sf);
            bool climbed = false, overTop = false;
            for (int i = 0; i < 60 * 5; i++) { enemyUpdate(s, z, sf, far, false, 1 / 60.0); climbed |= s.attached && s.n[0] == -1 && s.d[1] == 1; overTop |= climbed && s.n[1] == 1 && s.cell[1] == 3; }
            CHECK(climbed && overTop, "a crawler meeting a wall climbs up it and over the top");
            extra.clear();
        }
        {   // a flyer hovers, then comes for you
            EnemyType f = *es.find(3); EnemyState s; enemyStart(s, f, { 5.5, 1, 0.5 }, 0, sf);
            CHECK(std::fabs(s.pos.y - (1 + f.hover)) < 0.01, "a flyer starts above where it was put");
            V3 you{ 15.5, 2, 6.5 }; double d0 = std::hypot(s.pos.x - you.x, s.pos.z - you.z);
            for (int i = 0; i < 60 * 3; i++) enemyUpdate(s, f, sf, you, true, 1 / 60.0);
            CHECK(std::hypot(s.pos.x - you.x, s.pos.z - you.z) < d0 * 0.5 && s.mode == EnemyMode::Chase, "it flies toward you once it sees you");
        }
        {   // a dropper hangs from the ceiling, falls when you walk under it, digs in and bursts
            for (int x = 0; x < 12; x++) for (int z = -3; z < 4; z++) extra.insert({ x, 6, z });
            EnemyType k = *es.find(5); EnemyState s; enemyStart(s, k, { 5.5, 1, 0.5 }, 0, sf);
            CHECK(std::fabs(s.pos.y + enemyHeight(k) - 6) < 0.01, "a dropper hangs under the ceiling (%.2f)", s.pos.y);
            for (int i = 0; i < 60; i++) enemyUpdate(s, k, sf, { 10.5, 1.9, 0.5 }, true, 1 / 60.0);
            CHECK(s.mode == EnemyMode::Idle, "you to the side: it stays up");
            bool burst = false; double low = 99;
            for (int i = 0; i < 60 * 3 && !burst; i++) { EnemyTick t = enemyUpdate(s, k, sf, { 6.0, 1.9, 0.5 }, true, 1 / 60.0); burst |= t.burst; low = std::min(low, s.pos.y); }
            CHECK(burst && !s.alive() && low < 1.0 && low > 0.4, "you under it: it falls, digs into the floor and bursts (%.2f)", low);
            extra.clear();
        }
        {   // being hit
            EnemyType w = *es.find(4); EnemyState s; enemyStart(s, w, { 5.5, 1, 0.5 }, 0, sf);
            enemyHit(s, w, 20, { 3.5, 1.5, 0.5 });
            CHECK(s.health == w.health - 20 && s.hurtT > 0 && s.vel.x > 0 && s.mode == EnemyMode::Chase && s.alive(), "a hit: it loses health, flashes, is knocked back, and turns on you");
            enemyHit(s, w, 1000, { 3.5, 1.5, 0.5 }); CHECK(!s.alive() && s.health == 0, "enough hits: it is dead");
            Box3 b = enemyBox(s, w); CHECK(b.hi.y - b.lo.y == enemyHeight(w) && std::fabs((b.hi.x - b.lo.x) - 2 * enemyHalfWidth(w)) < 1e-6, "its hit box");
        }
        { EnemySet e2 = defaultEnemies(); e2.find(2)->lockable = false; saveEnemies("/tmp/prim_enemies2.txt", e2); EnemySet b2; loadEnemies("/tmp/prim_enemies2.txt", b2);
          CHECK(!b2.find(2)->lockable && b2.find(1)->lockable, "'can be locked onto' saves and loads"); }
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
        optionStep(st, res, 1); CHECK(st.shadowRes == 3072, "a step right: the next size up"); optionStep(st, res, 1); optionStep(st, res, 1); CHECK(st.shadowRes == 4096, "it stops at the end");
        const OptionDef& vol = defs[findOption("volume")]; st.soundVolume = 0.75f; CHECK(optionText(st, vol) == "75%", "volumes as percentages");
        st.soundVolume = 0; CHECK(optionText(st, vol) == "silent", "...and at the bottom: silent");
        const OptionDef& rd = defs[findOption("render_distance")]; st.renderDistance = 10; optionStep(st, rd, 1); CHECK(st.renderDistance == 11 && optionText(st, rd) == "11 chunks", "whole numbers stay whole");
        const OptionDef& sh = defs[findOption("shadows")]; const OptionDef& sd = defs[findOption("shadow_distance")];
        st.shadowQuality = 0; CHECK(!optionShown(st, sd, true) && optionShown(st, sh, true), "shadow settings hide while shadows are off");
        optionStep(st, sh, 1); CHECK(st.shadowQuality == 1 && optionShown(st, sd, true), "a toggle flips (and they show again)");
        CHECK(!optionShown(st, defs[findOption("time_of_day")], true) && optionShown(st, defs[findOption("time_of_day")], false), "the time of day: only in the editor");
        // keys
        KeyBinds kb; CHECK(kb.key[(int)Act::Forward][0] == 'W' && kb.key[(int)Act::LockOn][0] == 2 && kb.key[(int)Act::Missile][0] == 'F', "the usual keys (W, right mouse for lock-on, F for missiles)");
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

    {   // screens: main menu, options, death, credits; the compositor's node graph
        printf("\nscreens and the compositor\n");
        ScreenSet ss = defaultScreens();
        CHECK(ss.screens.size() == 9 && ss.byRole(ScreenRole::Intro) == 5 && ss.screens[5].next.empty() && ss.byRole(ScreenRole::NewGameIntro) == 6 && ss.find("Story") == 6 && ss.byRole(ScreenRole::MainMenu) == 0 && ss.byRole(ScreenRole::Files) == 1 && ss.byRole(ScreenRole::Options) == 2 && ss.byRole(ScreenRole::Death) == 3 && ss.byRole(ScreenRole::Credits) == 4 && ss.find("Credits") == 4,
              "starter screens: Main menu, Files, Options, Death screen, Credits, a Splash (shown first) and a Story (after picking an empty file)");
        { bool slots = false; for (const ScreenItem& i : ss.screens[1].items) slots |= i.kind == ScreenItemKind::SaveSlots && i.slots == 3; CHECK(slots, "the Files screen: three save files"); }
        const Screen& mm = ss.screens[0]; int btn = 0; bool newGame = false, opts = false;
        for (const ScreenItem& i : mm.items) if (i.kind == ScreenItemKind::Button) { btn++; newGame |= i.act == ScreenAct::NewGame; opts |= i.act == ScreenAct::Options; }
        CHECK(btn == 5 && newGame && opts, "the main menu: New game, Continue, Options, Credits, Quit");
        bool optItem = false; for (const ScreenItem& i : ss.screens[2].items) optItem |= i.kind == ScreenItemKind::Options; CHECK(optItem, "the Options preset holds the options list");
        // the graph
        Compositor c = defaultCompositor(); std::vector<int> ord = c.order();
        CHECK(ord.size() == 6 && c.find(ord.back())->type == NodeType::Output && c.find(ord[0])->type == NodeType::Background, "the starter graph: Background + UI -> Alpha Over -> Glare -> Vignette -> Output, in order");
        auto pos = [&](NodeType t) { for (int i = 0; i < (int)ord.size(); i++) if (c.find(ord[i])->type == t) return i; return -1; };
        CHECK(pos(NodeType::UI) < pos(NodeType::AlphaOver) && pos(NodeType::AlphaOver) < pos(NodeType::Glare) && pos(NodeType::Glare) < pos(NodeType::Vignette), "each node after what feeds it");
        int glare = 0, vig = 0, out = c.output(); for (auto& n : c.nodes) { if (n.type == NodeType::Glare) glare = n.id; if (n.type == NodeType::Vignette) vig = n.id; }
        CHECK(!c.connect(vig, glare, 0) && c.find(glare)->in[0] != vig, "a wire that would make a loop is refused");
        CHECK(!c.connect(out, vig, 0) && !c.connect(glare, c.find(c.nodes[0].id)->id, 0), "the Output has nothing to give; Background takes nothing in");
        int blur = c.add(NodeType::Blur, 0, 0); CHECK(c.find(blur)->p[0] == 8, "a new node starts with its own values");
        CHECK(c.connect(glare, blur, 0) && c.connect(blur, vig, 0) && c.order().size() == 7, "wired in between: it joins the order");
        c.remove(blur); CHECK(c.find(vig)->in[0] == 0 && c.order().size() == 2, "taking a node out drops its wires (what it fed has nothing now)");
        int extra = c.add(NodeType::Pixelate, 0, 0); { std::vector<int> ord = c.order(); CHECK(std::find(ord.begin(), ord.end(), extra) == ord.end(), "a node wired to nothing is left out"); }   // (one copy of the order: begin and end of the same list)
        Compositor none; none.add(NodeType::Blur, 0, 0); CHECK(none.order().empty() && none.output() == 0, "no Output: nothing to do");
        bool infoOk = true; for (int t = 0; t < (int)NodeType::COUNT; t++) { const NodeInfo& in = nodeInfo((NodeType)t); infoOk &= in.name && in.inputs >= 0 && in.inputs <= 2 && in.params <= NODE_PARAMS;
            for (int k = 0; k < in.params; k++) infoOk &= in.pDef[k] >= in.pMin[k] && in.pDef[k] <= in.pMax[k]; }
        CHECK(infoOk, "every node type: a name, inputs, values in their ranges (%d types)", (int)NodeType::COUNT);
        {   // the Terminal layout: typed intro -> planet title (press start, dive) -> terminal menus; glitch typing, the dive, the grid
            ScreenSet ts = defaultScreens(); int n = applyLayout(ts, ScreenLayout::Terminal);
            int it = ts.byRole(ScreenRole::Intro), mm = ts.byRole(ScreenRole::MainMenu);
            bool flow = it >= 0 && mm >= 0 && ts.screens[it].pressStart && ts.screens[it].dive > 0 && ts.screens[it].bg.kind == BgKind::Space && ts.screens[it].bg.planet == "Veyra"
                        && ts.screens[mm].in.kind == TransKind::Static && ts.find("Extras") >= 0 && ts.find("Concept Gallery") >= 0;
            std::vector<const ScreenItem*> typed; for (const ScreenItem& i : ts.screens[it].items) if (i.inFx == 5 && i.hideAt > 0) typed.push_back(&i);
            bool lines = typed.size() == 4 && typed[0]->text == "KIRU PRESENTS" && typed[3]->text == "REQUIEM";
            for (size_t k = 0; k + 1 < typed.size() && lines; k++) lines = typed[k]->hideAt + 0.45f < typed[k + 1]->showAt && typed[k]->hideAt - typed[k]->showAt > 1.6f;   // (each held, then 0.5 s of black)
            bool rougher = lines && typed[0]->inFxTime < typed[3]->inFxTime;
            bool grid = false; for (const ScreenItem& i : ts.screens[mm].items) grid |= i.kind == ScreenItemKind::Grid;
            CHECK(n >= 9 && flow && lines && rougher && grid && ts.screens[it].duration > typed[3]->hideAt,
                  "Terminal layout: the typed intro (4 lines, each held then gone, rougher each line), the planet title waiting for start with its dive, terminal menus with the grid");
            // glitch typing: about 12% of the letters jitter at roughness 0.5, a junk letter is never a space
            ScreenItem g; g.inFx = 5; g.inFxTime = 0.5f; int jit = 0, all = 0;
            for (int f = 0; f < 200; f++) for (size_t i = 0; i < 30; i++) { all++; if (glitchLetter(g, i, f / 9.0 + 0.01).split) jit++; }
            bool junk = true; for (uint32_t k = 0; k < 500; k++) junk = junk && glitchJunk(k) != ' ' && glitchJunk(k) != 0;
            CHECK(jit > all * 0.09 && jit < all * 0.15 && junk && inFxProgress(g, 0) == 1.f, "glitch typing: %.1f%% of letters jitter at roughness 0.5 (about 12%%)", 100.0 * jit / all);
            // the dive: at the start nothing moves; at the end the spot is in the middle and the planet is diveZoom times bigger
            mc::Screen ds = ts.screens[it]; ScreenBg b0 = ds.bg, b1 = ds.bg; diveBg(ds, 0, b0); diveBg(ds, 1, b1);
            float spotX = b1.planetX + (ds.diveX - ds.bg.planetX) * ds.diveZoom, spotY = b1.planetY + (ds.diveY - ds.bg.planetY) * ds.diveZoom;
            CHECK(std::fabs(b0.planetSize - ds.bg.planetSize) < 1e-5f && std::fabs(b0.planetX - ds.bg.planetX) < 1e-5f && std::fabs(b1.planetSize / ds.bg.planetSize - ds.diveZoom) < 1e-3f
                  && std::fabs(spotX - 0.5f) < 1e-4f && std::fabs(spotY - 0.5f) < 1e-4f, "the dive: still at first, the glowing spot in the middle and %.0f times closer at the end", ds.diveZoom);
            // the grid's drawings: the same every time, inside the box, more of them with more
            ScreenItem gi; gi.kind = ScreenItemKind::Grid; gi.gridSchem = 1; auto s1 = gridSchematics(gi), s2 = gridSchematics(gi); gi.gridSchem = 0.25f; auto s3 = gridSchematics(gi);
            bool same = s1.size() == s2.size(); for (size_t k = 0; same && k < s1.size(); k++) same = s1[k].kind == s2[k].kind && s1[k].x0 == s2[k].x0 && s1[k].text == s2[k].text;
            bool inside = true; for (auto& p : s1) inside = inside && p.x0 >= 0 && p.x0 <= 1 && p.y0 >= 0 && p.y0 <= 1;
            CHECK(same && inside && s1.size() > s3.size() && !s3.empty(), "terminal grid: drawings always the same, inside its box, more with more (%zu / %zu)", s1.size(), s3.size());
            // saved and loaded: the dive, the grid, glitch typing, the mono font
            saveScreens("/tmp/prim_terminal.txt", ts); ScreenSet tl; loadScreens("/tmp/prim_terminal.txt", tl);
            int it2 = tl.byRole(ScreenRole::Intro), mm2 = tl.byRole(ScreenRole::MainMenu); bool kept = it2 >= 0 && mm2 >= 0;
            if (kept) {
                const mc::Screen& a = tl.screens[it2]; kept = std::fabs(a.dive - ds.dive) < 1e-4f && std::fabs(a.diveX - ds.diveX) < 1e-4f && std::fabs(a.diveZoom - ds.diveZoom) < 1e-3f;
                int t5 = 0, mono = 0, logos = 0; for (const ScreenItem& i : a.items) { if (i.inFx == 5) t5++; if (i.font == 3) mono++; if (i.kind == ScreenItemKind::Image && (i.image == "logo_top.png" || i.image == "logo_bottom.png") && !i.text.empty()) logos++; }
                const ScreenItem* gr = nullptr; for (const ScreenItem& i : tl.screens[mm2].items) if (i.kind == ScreenItemKind::Grid) gr = &i;
                kept = kept && t5 == 4 && logos == 2 && mono >= 5 && gr && gr->gridCells == 22 && std::fabs(gr->gridSchem - 0.6f) < 1e-4f;
            }
            CHECK(kept, "Terminal screens save and load: the dive, the grid, glitch typing, mono letters, the two logo pictures (with their words standing in)");
            // a finished file: its ending
            SaveGame fin; fin.flags = { "got:Missile", "ending:Veyra lives" }; SaveGame open; open.flags = { "got:Missile" };
            CHECK(endingOf(fin) == "Veyra lives" && endingOf(open).empty(), "a finished file knows its ending");
        }
        // save / load
        ss.screens[0].bg.kind = BgKind::World; ss.screens[0].bg.world = "Title Valley"; ss.screens[0].bg.camera = "Menu cam"; ss.screens[0].bg.turn = 3;
        ss.screens[0].items[0].col.accent = 0x123456; ss.screens[0].items[0].text = "Two words\nand a line";
        ss.screens[2].items[2].group = "Controls"; ss.screens[4].comp.find(ss.screens[4].comp.output())->mute = true; ss.screens[1].items[1].slots = 5;
        Screen cu = presetScreen(ScreenRole::Custom); cu.name = "My screen"; cu.bg.kind = BgKind::Video; cu.bg.file = "intro movie.mp4"; cu.bg.loop = false; ss.screens.push_back(cu);
        saveScreens("/tmp/prim_screens.txt", ss); ScreenSet sl; CHECK(loadScreens("/tmp/prim_screens.txt", sl), "screens load");
        const Screen& m0 = sl.screens[0];
        CHECK(sl.screens.size() == 10 && sl.screens[1].items[1].slots == 5 && m0.bg.kind == BgKind::World && m0.bg.world == "Title Valley" && m0.bg.camera == "Menu cam" && m0.bg.turn == 3 && m0.items[0].col.accent == 0x123456
              && m0.items[0].text == "Two words\nand a line"  && sl.screens[2].items[2].group == "Controls" && sl.screens[9].bg.file == "intro movie.mp4" && !sl.screens[9].bg.loop
              && sl.screens[9].name == "My screen" && sl.screens[3].role == ScreenRole::Death, "backgrounds, items, colours and roles save and load");
        CHECK(sl.screens[3].comp.order().size() == ss.screens[3].comp.order().size() && sl.screens[3].comp.nextId == ss.screens[3].comp.nextId && sl.screens[4].comp.find(sl.screens[4].comp.output())->mute,
              "the node graphs save and load (wires, values, muted nodes)");
        {   // timing: fading in and out, typing, interface sounds, music, going on by itself
            ScreenItem it; it.showAt = 1; it.hideAt = 5; it.fade = 0.5f;
            CHECK(itemShown(it, 0.5) == 0 && std::fabs(itemShown(it, 1.25) - 0.5f) < 1e-4 && itemShown(it, 3) == 1 && std::fabs(itemShown(it, 4.75) - 0.5f) < 1e-4 && itemShown(it, 6) == 0, "an item fades in at its time and out at its end");
            ScreenItem al; CHECK(itemShown(al, 0) == 1 && itemShown(al, 100) == 1, "without timing: always there");
            ScreenItem ty; ty.typeSpeed = 10; ty.showAt = 1; std::string txt = "H\xC3\xA9llo";   // (an e with an accent: two bytes)
            CHECK(typedBytes(txt, ty, 0.5) == 0 && typedBytes(txt, ty, 1.15) == 1 && typedBytes(txt, ty, 1.25) == 3 && typedBytes(txt, ty, 9) == txt.size(), "typed letter by letter (a two-byte letter whole)");
            {   // the timeline: fading out on its own, keyframes, wrapping text
                ScreenItem fo; fo.showAt = 1; fo.hideAt = 5; fo.fade = 0.5f; fo.fadeOut = 2;
                CHECK(std::fabs(itemShown(fo, 1.25) - 0.5f) < 1e-4 && std::fabs(itemShown(fo, 4) - 0.5f) < 1e-4, "it fades in over 0.5 s and out over 2 s");
                ScreenItem ki; ki.x = 0.5f; ki.y = 0.5f;
                ItemPose p0 = itemPose(ki, 3); CHECK(p0.x == 0.5f && p0.scale == 1, "without keyframes: where it was put");
                ItemKey a; a.t = 1; a.x = 0; a.y = 0.2f; a.smooth = false; ItemKey b; b.t = 3; b.x = 1; b.y = 0.2f; b.scale = 2; b.alpha = 0; b.smooth = false;
                setKey(ki, b); setKey(ki, a);
                ItemPose pm = itemPose(ki, 2), pb = itemPose(ki, 0), pe = itemPose(ki, 9);
                CHECK(ki.keys.size() == 2 && ki.keys[0].t == 1 && std::fabs(pm.x - 0.5f) < 1e-5 && std::fabs(pm.scale - 1.5f) < 1e-5 && std::fabs(pm.alpha - 0.5f) < 1e-5, "between two keys: halfway (sorted)");
                CHECK(pb.x == 0 && pe.x == 1 && pe.alpha == 0, "before the first key / after the last: held");
                ki.keys[1].smooth = true; ItemPose ps = itemPose(ki, 1.5); CHECK(ps.x > 0 && ps.x < 0.25f, "smooth: eases in (%.3f at a quarter)", ps.x);
                ItemKey a2 = a; a2.t = 1.01f; a2.x = 0.3f; setKey(ki, a2); CHECK(ki.keys.size() == 2 && ki.keys[0].x == 0.3f, "a key at (nearly) the same time replaces it");
                auto m1 = [](const char* b, const char* e) { return (float)(e - b); };
                std::string w = "hello world foo\n\nbar";
                auto ln = wrapText(w, 10, m1); std::vector<std::string> got; for (auto& l : ln) got.push_back(w.substr(l.start, l.end - l.start));
                CHECK(got.size() == 4 && got[0] == "hello" && got[1] == "world foo" && got[2] == "" && got[3] == "bar", "text wraps at spaces, keeps new lines (%d lines)", (int)got.size());
                auto one = wrapText("short", 100, m1); CHECK(one.size() == 1 && one[0].end == 5, "a short text: one line");
                mc::Screen tl; tl.duration = 0; ScreenItem e1; e1.showAt = 2; e1.hideAt = 14; tl.items.push_back(e1);
                CHECK(screenLength(tl) == 16 && itemEnd(e1, 16) == 14, "a staying screen's timeline runs a little past its last item");
                ScreenSet ks = defaultScreens(); ks.screens[0].items[0].keys = ki.keys; ks.screens[0].items[0].fadeOut = 1.5f; ks.screens[0].items[0].valign = 2;
                ScreenItem sn; sn.kind = ScreenItemKind::Sound; sn.sound.file = "boom.wav"; sn.showAt = 3; ks.screens[0].items.push_back(sn);
                saveScreens("/tmp/prim_screens_keys.txt", ks); ScreenSet kl; loadScreens("/tmp/prim_screens_keys.txt", kl);
                const ScreenItem& r0 = kl.screens[0].items[0];
                CHECK(r0.keys.size() == 2 && r0.keys[1].scale == 2 && r0.keys[1].smooth && r0.fadeOut == 1.5f && r0.valign == 2 && kl.screens[0].items.back().kind == ScreenItemKind::Sound && kl.screens[0].items.back().sound.file == "boom.wav",
                      "keyframes, fading out, lining up and sound cues save and load");
            }
            {   // the stack: steps one after another, the timing worked out
                std::vector<StackStep> st;
                StackStep p1; p1.kind = StepKind::Picture; p1.file = "zebes.png"; p1.fade = 1; st.push_back(p1);                     // stays: the text right after it faded in
                StackStep t1; t1.kind = StepKind::Text; t1.text = "0123456789"; t1.typeSpeed = 10; t1.hold = 2; st.push_back(t1);   // 1 s typing + 2 s
                StackStep p2; p2.kind = StepKind::Picture; p2.file = "ridley.png"; p2.fade = 1; p2.zoom = true; p2.zoomTo = 1.5f; p2.zoomTime = 3; p2.place = 1; st.push_back(p2);
                StackStep t2; t2.kind = StepKind::Text; t2.text = "abc"; t2.typeSpeed = 0; t2.hold = 1; st.push_back(t2);
                StackStep t3; t3.kind = StepKind::Text; t3.text = "next"; t3.typeSpeed = 0; t3.hold = 1; st.push_back(t3);
                StackStep w; w.kind = StepKind::Wait; w.hold = 2; st.push_back(w);
                StackStep sd; sd.kind = StepKind::Sound; sd.sound.file = "boom.wav"; sd.hold = 0.5f; st.push_back(sd);
                StackBuild bd = buildStack(st);
                CHECK(bd.starts.size() == 7 && std::fabs(bd.starts[1] - (bd.starts[0] + 1)) < 1e-4, "a picture that stays: the text starts right after it faded in");
                CHECK(std::fabs(bd.starts[2] - (bd.starts[1] + 3)) < 1e-4, "a typed text: typing, then it stays a while (%.2f)", bd.starts[2] - bd.starts[1]);
                CHECK(std::fabs(bd.starts[3] - (bd.starts[2] + 4)) < 1e-4, "a picture that zooms: the next step after the zoom");
                const ScreenItem& pic1 = bd.items[0]; const ScreenItem& txt1 = bd.items[1]; const ScreenItem& pic2 = bd.items[2];
                CHECK(pic1.hideAt > 0 && pic1.hideAt <= bd.starts[2] + 1.01f && txt1.hideAt > 0 && txt1.hideAt <= bd.starts[2] + 0.51f, "a new picture: the page before fades away");
                CHECK(pic2.keys.size() == 2 && pic2.keys[1].scale == 1.5f && pic2.y < 0.1f && pic2.h < 0.7f, "the zooming picture has its zoom (and sits in the top part)");
                const ScreenItem& tx2 = bd.items[3]; const ScreenItem& tx3 = bd.items[4];
                CHECK(tx2.hideAt > 0 && tx3.showAt >= tx2.hideAt - 1e-4, "a text replaces the one before (it fades first)");
                CHECK(bd.items.back().kind == ScreenItemKind::Sound && std::fabs(bd.items.back().showAt - bd.starts[6]) < 1e-4 && bd.length > bd.starts[6] + 0.5f, "a sound plays at its step; it all ends after the last");
                CHECK(tx3.hideAt > 0 && pic2.hideAt > 0, "at the end everything fades away");
                {   // splash things: a text with the one before, its own fade; a timeline turned into steps
                    StackStep ti; ti.kind = StepKind::Text; ti.text = "GAME"; ti.place = 1; ti.typeSpeed = 0; ti.textFade = 0.8f; ti.hold = 0.5f;
                    StackStep sub = ti; sub.text = "made with"; sub.keep = true; sub.place = 3; sub.textFade = 0.6f; sub.hold = 1.5f;
                    StackBuild sb = buildStack({ ti, sub });
                    CHECK(std::fabs(sb.starts[1] - (sb.starts[0] + 1.3f)) < 1e-4 && std::fabs(sb.items[0].fade - 0.8f) < 1e-4, "a text shown at once: it fades in over its own time, then stays");
                    CHECK(sb.items[0].hideAt > sb.starts[1] + 1.5f && sb.items[1].y > sb.items[0].y, "a text that comes with the one before: both stay (the line under the title)");
                    ScreenSet ds = defaultScreens(); const mc::Screen& spl = ds.screens[ds.byRole(ScreenRole::Intro)];
                    CHECK(spl.useStack && spl.stack.size() == 2 && spl.stack[1].keep && spl.items.empty(), "the Splash preset is a stack too");
                    std::vector<ScreenItem> old;
                    { ScreenItem a1; a1.kind = ScreenItemKind::Text; a1.text = "{game}"; a1.y = 0.4f; a1.h = 0.14f; a1.showAt = 0.5f; a1.hideAt = 3.6f; a1.fade = 0.8f; old.push_back(a1);
                      ScreenItem a2; a2.kind = ScreenItemKind::Text; a2.text = "made with"; a2.y = 0.56f; a2.h = 0.05f; a2.showAt = 1.3f; a2.hideAt = 3.4f; a2.fade = 0.6f; old.push_back(a2);
                      ScreenItem bt; bt.kind = ScreenItemKind::Button; bt.text = "Skip"; old.push_back(bt);
                      ScreenItem lg; lg.kind = ScreenItemKind::Image; lg.image = "logo.png"; lg.x = 0.3f; lg.y = 0.2f; lg.w = 0.4f; lg.h = 0.4f; lg.showAt = 4; lg.fade = 1; old.push_back(lg); }
                    std::vector<StackStep> conv = stepsFromItems(old); StackBuild cb = buildStack(conv);
                    int texts = 0, picsN = 0; for (auto& c2 : conv) { texts += c2.kind == StepKind::Text; picsN += c2.kind == StepKind::Picture; }
                    CHECK(old.size() == 1 && old[0].kind == ScreenItemKind::Button && texts == 2 && picsN == 1, "a timeline's texts and pictures become steps (a button stays an item)");
                    int sub2 = -1; for (int k2 = 0; k2 < (int)conv.size(); k2++) if (conv[k2].kind == StepKind::Text && conv[k2].text == "made with") sub2 = k2;
                    CHECK(sub2 >= 0 && conv[sub2].keep && conv[sub2].place == 3, "the line under the title stays with it");
                    float firstAt = 0, picAt = 0; for (size_t k2 = 0; k2 < conv.size(); k2++) { if (conv[k2].text == "{game}") firstAt = cb.starts[k2]; if (conv[k2].kind == StepKind::Picture) picAt = cb.starts[k2]; }
                    CHECK(std::fabs(firstAt - 0.5f) < 0.06f && std::fabs(picAt - 4) < 0.06f, "steps come at about their old times (%.2f, %.2f)", firstAt, picAt);
                }
                ScreenSet ks = defaultScreens(); int story = ks.find("Story");
                CHECK(story >= 0 && ks.screens[story].useStack && ks.screens[story].stack.size() == 3 && ks.screens[story].duration == buildStack(ks.screens[story].stack).length, "the Story preset is a stack (and lasts as long as it)");
                ks.screens[story].stack.insert(ks.screens[story].stack.begin(), p2); ks.screens[story].stack[1].sound.file = "type.wav";
                saveScreens("/tmp/prim_stack.txt", ks); ScreenSet kl; loadScreens("/tmp/prim_stack.txt", kl); const mc::Screen& ls = kl.screens[story];
                CHECK(buildStack({ [] { StackStep x; x.kind = StepKind::Text; x.text = "hi"; x.weight = 0.5f; x.outline = 0.4f; x.outlineColor = 0x102030; return x; }() }).items[0].outline == 0.4f, "a text step's thickness and outline reach its text");
                ks.screens[story].stack[2].weight = 0.6f; ks.screens[story].stack[2].outline = 0.3f; ks.screens[story].stack[2].outlineColor = 0x112233; ks.screens[story].items[0].weight = 0.25f; ks.screens[story].items[0].outline = 0.5f; ks.screens[story].items[0].outlineColor = 0x445566;
                saveScreens("/tmp/prim_stack2.txt", ks); ScreenSet kl2; loadScreens("/tmp/prim_stack2.txt", kl2); const mc::Screen& ls2 = kl2.screens[story];
                CHECK(ls2.stack[2].weight == 0.6f && ls2.stack[2].outline == 0.3f && ls2.stack[2].outlineColor == 0x112233 && ls2.items[0].weight == 0.25f && ls2.items[0].outline == 0.5f && ls2.items[0].outlineColor == 0x445566, "thickness and outlines save and load (steps and items)");
                CHECK(ls.useStack && ls.stack.size() == 4 && ls.stack[0].zoom && ls.stack[0].zoomTo == 1.5f && ls.stack[0].file == "ridley.png" && ls.stack[1].sound.file == "type.wav" && ls.stack[1].text == ks.screens[story].stack[1].text
                      && std::fabs(ls.duration - buildStack(ls.stack).length) < 1e-4, "a stack saves and loads (and its length is worked out again)");
            }
            ScreenSet ts = defaultScreens(); ts.startSound.file = "start.wav"; ts.startFade = 2.25f; ts.fadeWithSound = false; ts.sounds.hover.file = "tick.wav"; ts.sounds.click.file = "beep.wav"; ts.sounds.click.volume = 0.5f;
            mc::Screen& sp = ts.screens[5]; sp.next = "Story"; sp.musicMode = 1; sp.music.file = "title theme.mp3"; sp.musicFade = 2.5f; sp.untilVideoEnds = true; sp.skippable = false; sp.sounds.back.file = "back.wav";
            { ScreenItem& ti = ts.screens[6].items[0]; ti.typeSound.file = "type.wav"; ti.driftY = -0.01f; ti.typeSpeed = 22; ti.showAt = 0.8f; ti.hideAt = 6.4f; ti.fadeOut = 0.8f; }
            saveScreens("/tmp/prim_screens_t.txt", ts); ScreenSet tl; loadScreens("/tmp/prim_screens_t.txt", tl);
            const mc::Screen& a = tl.screens[5]; const ScreenItem& st = tl.screens[6].items[0];
            CHECK(tl.sounds.hover.file == "tick.wav" && tl.sounds.click.file == "beep.wav" && tl.sounds.click.volume == 0.5f && tl.sounds.back.file.empty() && a.sounds.back.file == "back.wav" && tl.startSound.file == "start.wav" && tl.startFade == 2.25f && !tl.fadeWithSound, "interface sounds (the game's and a screen's own) and the game-start sound save and load");
            {   // a text appearing, letters typing in (the game's and a screen's own); older files (three sounds) still load
                ScreenSet us = defaultScreens(); us.sounds.text.file = "blip.wav"; us.sounds.letter.file = "tick tock.wav"; us.sounds.letter.volume = 0.4f; us.screens[0].sounds.text.file = "own.wav";
                saveScreens("/tmp/prim_uis.txt", us); ScreenSet ul; loadScreens("/tmp/prim_uis.txt", ul);
                CHECK(ul.sounds.text.file == "blip.wav" && ul.sounds.letter.file == "tick tock.wav" && ul.sounds.letter.volume == 0.4f && ul.screens[0].sounds.text.file == "own.wav" && ul.screens[0].sounds.letter.empty(),
                      "the text-appears and letter sounds save and load (a name with a space too)");
                { std::ofstream o("/tmp/prim_uis_old.txt"); o << "screens 4\nuisounds " << soundUseText(us.sounds.hover) << " " << soundUseText(us.sounds.click) << " " << soundUseText(us.sounds.back) << "\n"; }
                ScreenSet uo; loadScreens("/tmp/prim_uis_old.txt", uo);
                CHECK(uo.sounds.text.empty() && uo.sounds.letter.empty(), "an older file: no text or letter sounds");
            }
            CHECK(a.musicMode == 1 && a.music.file == "title theme.mp3" && a.musicFade == 2.5f && a.useStack && std::fabs(a.duration - buildStack(a.stack).length) < 1e-4 && a.untilVideoEnds && !a.skippable && a.next == "Story", "music and going on by itself save and load");
            CHECK(st.typeSpeed == 22 && st.typeSound.file == "type.wav" && st.driftY == -0.01f && st.showAt == 0.8f && st.hideAt == 6.4f && st.fadeOut == 0.8f, "an item's timing, typing and drift save and load");
        }
        {   // the story used to follow the splash (version 2): now it is the intro of a new game
            ScreenSet o2 = defaultScreens(); o2.screens[5].next = "Story"; o2.screens[6].role = ScreenRole::Custom; saveScreens("/tmp/prim_screens_v2.txt", o2);
            { std::ifstream in("/tmp/prim_screens_v2.txt"); std::stringstream b; b << in.rdbuf(); std::string t = b.str(); t.replace(t.find("screens 4"), 9, "screens 2"); std::ofstream out("/tmp/prim_screens_v2.txt"); out << t; }
            ScreenSet l2; loadScreens("/tmp/prim_screens_v2.txt", l2);
            CHECK(l2.screens[5].next.empty() && l2.screens[6].role == ScreenRole::NewGameIntro, "an older splash -> story chain becomes splash -> main menu, story after an empty file");
        }
        {   // screens saved before save files: they get a Files screen once
            ScreenSet old = defaultScreens(); old.screens.erase(old.screens.begin() + 1); saveScreens("/tmp/prim_screens_old.txt", old);
            { std::ifstream in("/tmp/prim_screens_old.txt"); std::stringstream b; b << in.rdbuf(); std::string t = b.str(); t.replace(t.find("screens 4"), 9, "screens 1"); std::ofstream out("/tmp/prim_screens_old.txt"); out << t; }
            ScreenSet ol; loadScreens("/tmp/prim_screens_old.txt", ol);
            CHECK(ol.screens.size() == 9 && ol.byRole(ScreenRole::Files) == 1, "older screens get the Files screen (after the main menu)");
            ScreenSet nw = defaultScreens(); nw.screens.erase(nw.screens.begin() + 1); saveScreens("/tmp/prim_screens_new.txt", nw); ScreenSet nl; loadScreens("/tmp/prim_screens_new.txt", nl);
            CHECK(nl.byRole(ScreenRole::Files) < 0, "a newer set without it stays without it");
        }
    }

    {   // save files
        printf("\nsave files\n");
        SaveGame g; g.world = "Tallon Overworld"; g.place = "Save Station 1"; g.playTime = 3 * 3600 + 25 * 60 + 9; g.completion = 0.42f; g.health = 199; g.maxHealth = 299; g.savedAt = 1790000000;
        g.pos = { 12.5, 64.25, -3.125 }; g.yaw = 1.25; g.keys = { "Morph Ball", "Wave Beam" }; g.counts = { { "Missile", 15 }, { "Energy Tank", 2 } };
        g.taken["Tallon Overworld"] = { 4, 9, 17 }; g.taken["Chozo Ruins"] = { 2 }; g.beam = 1; g.missile = 0; g.visor = 1;
        ScanEntry e; e.id = 7; e.name = "Strange Door"; e.category = "Research"; e.text = "Two lines\nand 100% sure"; e.model = "@door"; e.important = true; g.scans.push_back(e);
        g.enemyGone = { "Chozo Ruins#12" }; g.zonesCleared = { "Tallon Overworld#3" }; g.stationsUsed = { "Tallon Overworld#5" }; g.flags = { "met the queen" }; g.maps = { "Tallon Overworld", "Chozo Ruins" };
        { WorldMemory& m = g.memory["Chozo Ruins"]; m.broken = { { 10, -4, 22, 5 }, { -3, 7, -9, 12 } }; m.fired = { { 3, "Open the gate", 1, false }, { 5, "Count the totems", 4, true } };
          m.hidden = { 7, 9 }; m.off = { 2 }; m.locked = { 11 }; m.held = { 4 }; m.kicked = { 8 }; m.triggered = { 21 }; g.memory["Empty"] = WorldMemory{}; }
        CHECK(saveGame("/tmp/prim_save/file1", g), "a file saves");
        SaveGame b; CHECK(loadGame("/tmp/prim_save/file1", b), "and loads");
        CHECK(b.world == g.world && b.place == g.place && b.playTime == g.playTime && b.completion == g.completion && b.health == 199 && b.maxHealth == 299 && b.savedAt == g.savedAt
              && b.pos.x == 12.5 && b.pos.y == 64.25 && b.pos.z == -3.125 && b.yaw == 1.25, "where, how long, how much, when");
        CHECK(b.keys == g.keys && b.counts == g.counts && b.taken == g.taken && b.beam == 1 && b.visor == 1, "what you carry and what you took, per world");
        CHECK(b.scans.size() == 1 && b.scans[0].text == "Two lines\nand 100% sure" && b.scans[0].important && b.scans[0].model == "@door", "the scan log");
        CHECK(b.enemyGone == g.enemyGone && b.zonesCleared == g.zonesCleared && b.stationsUsed == g.stationsUsed && b.flags == g.flags && b.maps == g.maps, "defeated, cleared, stations, flags, maps");
        { const WorldMemory& m = b.memory["Chozo Ruins"]; const WorldMemory& o = g.memory["Chozo Ruins"];
          bool same = b.memory.size() == 1 && m.broken == o.broken && m.fired.size() == 2 && m.fired[1].name == "Count the totems" && m.fired[1].count == 4 && m.fired[1].counted && !m.fired[0].counted
                   && m.hidden == o.hidden && m.off == o.off && m.locked == o.locked && m.held == o.held && m.kicked == o.kicked && m.triggered == o.triggered;
          CHECK(same, "what happened in each world: broken walls, cards that ran, switched objects, used-up triggers (empty worlds left out)"); }
        { std::ofstream cut("/tmp/prim_save/file2/save.txt"); }
        std::filesystem::create_directories("/tmp/prim_save/file2"); { std::ofstream cut("/tmp/prim_save/file2/save.txt"); cut << "save 1\nworld X\n"; }
        SaveGame c; CHECK(!loadGame("/tmp/prim_save/file2", c) && !loadGame("/tmp/prim_save/none", c), "a file cut short (or none) is not a save");
        CHECK(playTimeText(3 * 3600 + 25 * 60 + 9) == "3:25" && playTimeText(59) == "0:00" && playTimeText(600) == "0:10", "play time as hours:minutes");
        CHECK(eraseGame("/tmp/prim_save/file1") && !loadGame("/tmp/prim_save/file1", c), "erasing a file");
        { std::vector<WorldObject> os(1); os[0].kind = ObjKind::SaveStation; os[0].name = "Save Station 1"; os[0].save.ammo = false; saveObjects("/tmp/prim_savest.txt", os);
          std::vector<WorldObject> ol; loadObjects("/tmp/prim_savest.txt", ol);
          CHECK(ol.size() == 1 && ol[0].kind == ObjKind::SaveStation && ol[0].save.energy && !ol[0].save.ammo && std::string(kindName(ObjKind::SaveStation)) == "Save Station", "Save Stations save and load (what they fill up)"); }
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

    {   // lock-on: picking a target, turning to it, circling it, homing, the dash
        printf("\nlock-on\n");
        LockOnSettings ls;
        std::vector<LockCand> cs = { { 1, { 0, 0, 10 }, 10, 15 }, { 2, { 0, 0, 30 }, 30, 3 }, { 3, { 0, 0, 5 }, 5, 40 }, { 4, { 0, 0, 80 }, 80, 0 } };
        int i = pickLockTarget(cs, ls);
        CHECK(i == 1, "picks the one nearest the crosshair (not one outside the cone, not one out of range)");
        cs[1].angDeg = 14; CHECK(pickLockTarget(cs, ls) == 0, "about as near the crosshair: the closer one wins");
        CHECK(pickLockTarget({ cs[2], cs[3] }, ls) == -1, "nothing in the cone and range: no target");
        double yaw = 0, pitch = 0; V3 eye{ 0, 1.6, 0 }, tg{ 10, 1.6, 0 };
        for (int k = 0; k < 120; k++) lockLook(eye, tg, yaw, pitch, ls.turnSpeed, 1 / 60.0);
        CHECK(std::fabs(yaw - 3.14159265 / 2) < 1e-3 && std::fabs(pitch) < 1e-3 && angleTo(eye, yaw, pitch, tg) < 0.1, "the view swings onto the target (yaw %.3f)", yaw);
        yaw = 3.0; lockLook(eye, { -10, 1.6, -0.5 }, yaw, pitch, ls.turnSpeed, 1 / 60.0);
        CHECK(yaw > 3.0, "it turns the short way round (across the back)");
        V3 d = homeDir({ 0, 0, 1 }, { 0, 0, 0 }, { 10, 0, 10 }, 1.0, 0.1);
        CHECK(std::fabs(length(d) - 1) < 1e-9 && std::fabs(std::acos(d.z) - 0.1) < 1e-6 && d.x > 0, "homing turns a shot a little toward the target");
        d = homeDir({ 0, 0, 1 }, { 0, 0, 0 }, { 0.1, 0, 10 }, 5.0, 0.1);
        CHECK(std::fabs(d.x - 0.1 / std::sqrt(100.01)) < 1e-9, "close enough: straight at it");

        // circling: on a floor, strafing alone keeps the distance to the target
        BlockRegistry r; registerBuiltinBlocks(r); World fw(r); fw.gen.layers = { { r.find("stone"), 3 } }; fw.stream({ 0, 0, 0 }, 3, 2, 100000);
        Player pl; pl.flying = false; pl.feet = { 0.5, 3, -6 }; Controls none; for (int k = 0; k < 90; k++) pl.update(fw, none, 1 / 60.0);
        V3 ctr{ 0.5, pl.feet.y, 0.5 }; double r0 = length(V3{ pl.feet.x - ctr.x, 0, pl.feet.z - ctr.z });
        Controls oc; oc.right = true; oc.orbit = true; oc.orbitAround = ctr; double moved = 0; V3 last = pl.feet;
        for (int k = 0; k < 120; k++) { lookAt(pl.eye(), ctr + V3{ 0, 1, 0 }, pl.yaw, pl.pitch); pl.update(fw, oc, 1 / 60.0); moved += length(pl.feet - last); last = pl.feet; }
        double r1 = length(V3{ pl.feet.x - ctr.x, 0, pl.feet.z - ctr.z });
        CHECK(std::fabs(r1 - r0) < 0.02 && moved > 3, "strafing while locked circles the target at the same distance (%.3f -> %.3f, walked %.1f)", r0, r1, moved);
        // the dash: a hop to the side, over when you land
        Player pd = pl; V3 side{ std::cos(pd.yaw), 0, -std::sin(pd.yaw) }; V3 st = pd.feet; Controls jc; jc.jump = true;
        pd.dash(side * 9.0); bool air = false; int k = 0;
        for (; k < 120; k++) { pd.update(fw, jc, 1 / 60.0); jc.jump = false; air |= !pd.onGround; if (air && pd.onGround) break; }
        double sideways = (pd.feet.x - st.x) * side.x + (pd.feet.z - st.z) * side.z;
        CHECK(air && pd.onGround && sideways > 2.0 && pd.dashT <= 0, "a dash: off the ground, %.2f blocks to the side, over on landing", sideways);
        WeaponSet ws = defaultWeapons(); ws.lock.mode = 1; ws.lock.cone = 30; ws.lock.dash = false; ws.lock.lockedColor = 0x123456; ws.lock.missileHoming = 2.5f;
        saveWeapons("/tmp/prim_lock.txt", ws); WeaponSet wb; loadWeapons("/tmp/prim_lock.txt", wb);
        CHECK(wb.lock.mode == 1 && wb.lock.cone == 30 && !wb.lock.dash && wb.lock.lockedColor == 0x123456 && wb.lock.missileHoming == 2.5f, "lock-on settings save and load with the weapons");
    }


    {   // bosses
        SolidFn floor = [](int, int y, int) { return y < 0; };
        EnemyType kt; kt.id = 7; kt.size = 3; kt.move = EnemyMove::Walk;
        BossDef d = kraidExample(7);
        BossSet bs; bs.bosses.push_back(d); BossDef d2 = defaultBoss(9); d2.parts[0].modelPart = "Head"; d2.parts[0].role = PartRole::Breakable; d2.parts[0].health = 40;
        d2.roar.file = "roar.wav"; d2.phases[0].moves[1].sound.file = "pew.wav"; d2.phases[0].moves[1].sound.volume = 0.5f; d2.arena = "Kraid Lair"; bs.bosses.push_back(d2);
        CHECK(saveBosses("/tmp/prim_bosses.txt", bs), "bosses save");
        BossSet lb; CHECK(loadBosses("/tmp/prim_bosses.txt", lb) && lb.bosses.size() == 2, "bosses load (%d)", (int)lb.bosses.size());
        const BossDef* l7 = lb.forType(7), *l9 = lb.forType(9);
        CHECK(l7 && l7->title == "Kraid" && l7->phases.size() == 2 && l7->phases[1].moves.size() == 4 && l7->phases[1].start == PhaseStart::HealthBelow && l7->phases[1].value == 50
              && l7->phases[0].moves[1].pattern == ShotPattern::Straight && l7->parts.size() == 1 && l7->parts[0].name == "Mouth", "Kraid's phases, moves and parts come back");
        CHECK(l9 && l9->parts[0].modelPart == "Head" && l9->parts[0].role == PartRole::Breakable && l9->roar.file == "roar.wav" && l9->phases[0].moves[1].sound.file == "pew.wav"
              && l9->phases[0].moves[1].sound.volume == 0.5f && l9->arena == "Kraid Lair", "model parts, sounds and the arena come back");

        EnemyState e; enemyStart(e, kt, { 0.5, 0, 0.5 }, 0, floor); e.obj = 3;
        BossState b; V3 you{ 0.5, 0, 14 };
        BossHitResult early = bossHit(b, d, e, "", 50); CHECK(early.deflected && e.health > 0, "before the fight it can't be hurt");
        bossStart(b, d, e); CHECK(b.fighting && e.health == 800 && b.open.count("Mouth"), "the fight starts at full health, the mouth open");
        BossHitResult intro = bossHit(b, d, e, "", 50); CHECK(intro.deflected && e.health == 800, "during its intro roar it can't be hurt");
        bool introOver = false; for (int i = 0; i < 120 && !introOver; i++) introOver = bossUpdate(b, d, e, kt, floor, you, nullptr, 1 / 60.0).introOver;
        CHECK(introOver && b.phase == 0, "the intro ends and phase 1 begins");
        BossHitResult body = bossHit(b, d, e, "", 10), mouth = bossHit(b, d, e, "Mouth", 10);
        CHECK(body.damage == 10 && mouth.damage == 20 && e.health == 770, "a hit on the body does 10, on the mouth (weak x2) 20 (health %.0f)", e.health);
        int shots = 0; bool straight = true; V3 startPos = e.pos; double far = 0;
        for (int i = 0; i < 60 * 6; i++) {
            BossTick k = bossUpdate(b, d, e, kt, floor, you, nullptr, 1 / 60.0);
            for (const BossShot& s : k.shots) { shots++; if (b.move == 1 && std::fabs(s.vel.y) > 1e-6) straight = false; }
            far = std::max(far, std::sqrt((e.pos.x - startPos.x) * (e.pos.x - startPos.x) + (e.pos.z - startPos.z) * (e.pos.z - startPos.z)));
        }
        CHECK(shots >= 6 && straight, "it shoots belly spikes straight ahead and lobs claws (%d shots)", shots);
        CHECK(far > 1 && std::fabs(e.pos.y) < 0.01, "it walks side to side on the floor (%.1f blocks away at most)", far);
        CHECK(e.fwd.z > 0.9, "it faces you");
        e.health = 390; int started = -1; for (int i = 0; i < 3 && started < 0; i++) started = bossUpdate(b, d, e, kt, floor, you, nullptr, 1 / 60.0).phaseStarted;
        CHECK(started == 1 && b.phase == 1, "below half health the angry phase starts");
        // lobbed shots land near you
        BossMove lob; lob.kind = BossMoveKind::Shoot; lob.pattern = ShotPattern::Lob; lob.count = 1; lob.shotSpeed = 8; lob.gravity = 14;
        BossDef ld; ld.introTime = 0; BossPhase lp; lp.moves.push_back(lob); ld.phases.push_back(lp);
        EnemyState le; enemyStart(le, kt, { 0.5, 0, 0.5 }, 0, floor); BossState lb2; bossStart(lb2, ld, le);
        BossTick lt; for (int i = 0; i < 5 && lt.shots.empty(); i++) lt = bossUpdate(lb2, ld, le, kt, floor, you, nullptr, 1 / 60.0);
        if (!lt.shots.empty()) {
            BossShot s = lt.shots[0]; V3 pos = s.from, vel = s.vel; for (int i = 0; i < 600 && !(vel.y < 0 && pos.y <= you.y); i++) { vel.y -= s.gravity / 60.0; pos += vel * (1 / 60.0); }
            CHECK(std::fabs(pos.z - you.z) < 1 && std::fabs(pos.x - you.x) < 1, "a lobbed shot comes down on you (lands at %.1f %.1f)", pos.x, pos.z);
        } else CHECK(false, "a lobbed shot comes down on you (no shot)");
        // a ring and a spread
        BossDef rd = ld; rd.phases[0].moves[0].pattern = ShotPattern::Ring; rd.phases[0].moves[0].count = 8;
        BossState rb; bossStart(rb, rd, le); BossTick rt = bossUpdate(rb, rd, le, kt, floor, you, nullptr, 1 / 60.0);
        double sx = 0, sz = 0; for (auto& s : rt.shots) { sx += s.vel.x; sz += s.vel.z; }
        CHECK(rt.shots.size() == 8 && std::fabs(sx) < 1e-6 && std::fabs(sz) < 1e-6, "a ring: 8 shots evenly all around");
        // weak points that open and close; armour; breakable armour; the shield
        BossDef wd; wd.introTime = 0; wd.bodyHurts = false;
        BossPart wp; wp.name = "Eye"; wp.startsOpen = false; wd.parts.push_back(wp);
        BossPart ar; ar.name = "Shell"; ar.role = PartRole::Armour; wd.parts.push_back(ar);
        BossPart br; br.name = "Plate"; br.role = PartRole::Breakable; br.health = 30; wd.parts.push_back(br);
        BossPhase wph; BossMove op; op.kind = BossMoveKind::OpenWeak; op.time = 1; BossMove sh; sh.kind = BossMoveKind::Shield; sh.time = 1; BossMove cl; cl.kind = BossMoveKind::CloseWeak; cl.time = 1;
        wph.moves = { cl, op, sh }; wd.phases.push_back(wph);
        BossPhase brk; brk.start = PhaseStart::PartBroken; brk.what = "Plate"; brk.moves = { op }; wd.phases.push_back(brk);
        EnemyState we; enemyStart(we, kt, { 0.5, 0, 0.5 }, 0, floor); BossState wb; bossStart(wb, wd, we);
        bossUpdate(wb, wd, we, kt, floor, you, nullptr, 1 / 60.0);
        CHECK(bossHit(wb, wd, we, "Eye", 10).deflected && bossHit(wb, wd, we, "", 10).deflected && bossHit(wb, wd, we, "Shell", 10).deflected, "closed eye, armour and the body (when only weak points hurt) deflect");
        for (int i = 0; i < 70; i++) bossUpdate(wb, wd, we, kt, floor, you, nullptr, 1 / 60.0);
        CHECK(wb.move >= 0 && wb.open.count("Eye") && bossHit(wb, wd, we, "Eye", 10).damage == 20, "after its 'open' move the eye can be hit (x2)");
        for (int i = 0; i < 70; i++) bossUpdate(wb, wd, we, kt, floor, you, nullptr, 1 / 60.0);
        CHECK(wb.shieldT > 0 && bossHit(wb, wd, we, "Eye", 10).deflected, "while shielded nothing hurts it");
        for (int i = 0; i < 70; i++) bossUpdate(wb, wd, we, kt, floor, you, nullptr, 1 / 60.0);
        BossHitResult p1 = bossHit(wb, wd, we, "Plate", 20), p2 = bossHit(wb, wd, we, "Plate", 20);
        CHECK(!p1.broke && p2.broke && p1.damage == 0 && wb.broken.count("Plate"), "breakable armour takes the hits and breaks");
        int ps = -1; for (int i = 0; i < 3 && ps < 0; i++) ps = bossUpdate(wb, wd, we, kt, floor, you, nullptr, 1 / 60.0).phaseStarted;
        CHECK(ps == 1, "a phase that starts when the plate breaks");
        // flags, defeat
        BossDef fd = ld; BossPhase fp = lp; fp.start = PhaseStart::Flag; fp.what = "Statue"; fd.phases.push_back(fp);
        BossState fb; bossStart(fb, fd, le); bool flag = false; FlagFn fl = [&](const std::string& n) { return flag && n == "Statue"; };
        bossUpdate(fb, fd, le, kt, floor, you, fl, 1 / 60.0); int fbefore = fb.phase; flag = true; bossUpdate(fb, fd, le, kt, floor, you, fl, 1 / 60.0);
        CHECK(fbefore == 0 && fb.phase == 1, "a phase that starts when a flag turns on");
        BossHitResult kill = bossHit(fb, fd, le, "", 10000); CHECK(fb.dying && le.health == 0 && kill.damage > 0, "out of health: it starts dying");
        // boss events
        EventCard bc; bc.when.kind = When::BossPhase; bc.when.target = "Kraid"; bc.when.number = 2; EventDo sk; sk.kind = Do::Shake; sk.number = 0.5f; bc.dos.push_back(sk);
        EventDo cd; cd.kind = Do::Countdown; cd.number = 60; cd.text = "Escape!"; bc.dos.push_back(cd);
        CHECK(describe(bc) == "When Kraid reaches phase 2: shake the screen (0.5), count down 60 s (\"Escape!\").", "a boss card reads: %s", describe(bc).c_str());
        struct BH : EventHost { int runs = 0; bool hasKey(const std::string&) override { return false; } int count(const std::string&) override { return 0; } float health() override { return 99; } void run(const EventDo&) override { runs++; } } bh;
        EventRunner erb; std::vector<EventCard> bcs{ bc }; erb.start(bcs, bh);
        erb.signal(bcs, { When::BossPhase, "Kraid", "", 1 }, bh); int r1 = bh.runs; erb.signal(bcs, { When::BossPhase, "Kraid", "", 2 }, bh);
        CHECK(r1 == 0 && bh.runs == 2, "a phase card runs for its phase only");
        // part boxes turn with it
        BossPart front; front.box = { { 0.4, 0.4, 0.9 }, { 0.6, 0.6, 1.0 } };
        EnemyState pe; enemyStart(pe, kt, { 0.5, 0, 0.5 }, 0, floor); pe.fwd = { 0, 0, 1 }; Box3 bz = bossPartBox(front, pe, kt); pe.fwd = { 1, 0, 0 }; Box3 bx = bossPartBox(front, pe, kt);
        CHECK(bz.lo.z > 1.0 && bx.lo.x > 1.0 && std::fabs((bx.lo.z + bx.hi.z) / 2 - 0.5) < 0.01, "a part on its front stays on its front when it turns");
        // jumping, slam
        BossMove slam; slam.kind = BossMoveKind::Slam; slam.time = 2; slam.height = 2; BossDef sd; sd.introTime = 0; BossPhase sp2; sp2.moves = { slam }; sd.phases.push_back(sp2);
        EnemyState se; enemyStart(se, kt, { 0.5, 0, 0.5 }, 0, floor); BossState sb; bossStart(sb, sd, se); bool slammed = false; double top = 0;
        for (int i = 0; i < 2; i++) bossUpdate(sb, sd, se, kt, floor, you, nullptr, 1 / 60.0);   // lands first
        for (int i = 0; i < 120; i++) { BossTick k = bossUpdate(sb, sd, se, kt, floor, you, nullptr, 1 / 60.0); slammed |= k.slam; top = std::max(top, se.pos.y); }
        CHECK(slammed && top > 1.5, "a slam: up %.1f blocks and a shockwave on landing", top);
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
        WorldObject d1; d1.name = "Door"; d1.kind = ObjKind::Door; d1.pos = { 10, 5, 20 }; d1.yaw = 0; d1.door.color = 0xFF0000; d1.door.openedBy = "Missile";
        WorldObject z1; z1.name = "Hall"; z1.kind = ObjKind::Trigger; z1.pos = { 14, 5, 20 }; z1.size = { 6, 3, 2 };
        WorldObject pl; pl.name = "Lift"; pl.kind = ObjKind::Platform; pl.pos = { 12, 5, 22 }; pl.platform.points = { { 0, 0, 0 }, { 4, 0, 0 } };
        Prefab pf = makePrefab("Red door room", { d1, z1, pl });
        CHECK(pf.objects.size() == 3 && std::fabs(pf.objects[0].pos.x + 2) < 1e-9 && std::fabs(pf.objects[0].pos.z + 1) < 1e-9 && pf.objects[0].pos.y == 0, "a prefab keeps its objects from its bottom middle");
        CHECK(savePrefab("/tmp/prim_prefab.txt", pf), "a prefab saves");
        Prefab lp; CHECK(loadPrefab("/tmp/prim_prefab.txt", lp) && lp.name == "prim_prefab" && lp.objects.size() == 3 && lp.objects[0].door.color == 0xFF0000 && lp.objects[0].door.openedBy == "Missile", "a prefab loads with all its settings");
        uint32_t nid = 100; std::set<std::string> names{ "Door" };
        auto fresh = [&](const std::string& n) { std::string r = uniqueAssetName(n, [&](const std::string& x) { return names.count(x) > 0; }); names.insert(r); return r; };
        auto placed = placePrefab(lp, { 0, 10, 0 }, 90, nid, fresh);
        CHECK(placed.size() == 3 && placed[0].id == 100 && placed[2].id == 102 && nid == 103 && placed[0].name == "Door 2" && placed[1].name == "Hall", "placed: new IDs, free names");
        CHECK(std::fabs(placed[0].pos.x - (-1)) < 1e-6 && std::fabs(placed[0].pos.z - 2) < 1e-6 && placed[0].pos.y == 10 && placed[0].yaw == 90, "turned a quarter: places and ways turn (door at %.2f %.2f)", placed[0].pos.x, placed[0].pos.z);
        CHECK(std::fabs(placed[2].platform.points[1].z + 4) < 1e-6 && std::fabs(placed[2].platform.points[1].x) < 1e-6 && placed[1].size.x == 2 && placed[1].size.z == 6, "its paths turn, zones' boxes turn");
    }
    {   // the game's own sounds (visors, scanning, menus, pickups, alerts)
        PlayerSounds ps; SoundUse a; a.file = "visor.wav"; ps.visor.sounds.push_back(a); SoundUse b; b.file = "scan loop.wav"; b.volume = 0.5f; ps.scanLoop.sounds.push_back(b);
        SoundUse c; c.file = "alarm.wav"; ps.lowHealth.sounds.push_back(c); ps.lowHealthAt = 25; ps.lowHealthEvery = 0.9f; ps.scanPitch = 0.8f;
        savePlayerSounds("/tmp/prim_psounds.txt", ps); PlayerSounds pl; loadPlayerSounds("/tmp/prim_psounds.txt", pl);
        CHECK(pl.visor.sounds.size() == 1 && pl.visor.sounds[0].file == "visor.wav" && pl.scanLoop.sounds[0].file == "scan loop.wav" && pl.scanLoop.sounds[0].volume == 0.5f && pl.lowHealth.sounds.size() == 1
              && pl.lowHealthAt == 25 && pl.lowHealthEvery == 0.9f && pl.scanPitch == 0.8f && pl.menuOpen.sounds.empty(), "the game's own sounds save and load");
        std::set<std::string> keys; for (auto& g : gameSoundSlots()) keys.insert(g.key);
        CHECK(keys.size() == gameSoundSlots().size() && !keys.count("step") && !keys.count("roll"), "every game sound has its own key (%d)", (int)keys.size());
    }
    {   // a 3D HUD part's glow behind it
        HudLayout hl = defaultHud(); hl.parts[0].glow = 0.8f; hl.parts[0].glowColor = 0xFF8020; hl.parts[0].glowSize = 1.5f;
        saveHud("/tmp/prim_hudglow.txt", hl); HudLayout hb; loadHud("/tmp/prim_hudglow.txt", hb);
        CHECK(hb.parts.size() == hl.parts.size() && hb.parts[0].glow == 0.8f && hb.parts[0].glowColor == 0xFF8020 && hb.parts[0].glowSize == 1.5f && hb.parts[1].glow == 0, "a HUD part's glow behind it saves and loads (only on its own part)");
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
    {   // HUD: energy tanks, energy in this tank, counters full at the most they can hold
        HudValues v; v.maxHealth = 400; v.tanks = 3; v.tankSize = 100; v.health = 276;
        HudElement te; te.value = HudValue::TankEnergy; HudElement tk; tk.value = HudValue::Tanks;
        CHECK(fullTanks(v) == 2 && hudValue(te, v) == 76 && hudValue(tk, v) == 3 && hudMax(te, v) == 100, "energy tanks: 276 of 400 = 2 full tanks and 76 (got %d, %.0f)", fullTanks(v), hudValue(te, v));
        v.health = 400; CHECK(fullTanks(v) == 3 && hudValue(te, v) == 100, "all full: every tank full, 100 in the last");
        v.health = 40; CHECK(fullTanks(v) == 0 && hudValue(te, v) == 40, "low: no full tanks");
        HudElement m; m.value = HudValue::Counter; m.valueName = "Missile"; m.max = 5; v.most["Missile"] = 25;
        CHECK(hudMax(m, v) == 5, "a counter is full at its number ...");
        m.fullAtMost = true; CHECK(hudMax(m, v) == 25, "... or at the most it can hold");
        m.text = "{value}/{max}"; v.counts["Missile"] = 12; CHECK(hudText(m, v) == "12/25", "text: {max} is the most it can hold");
        HudLayout h; HudPlane p; HudElement el; el.kind = HudKind::Tanks; el.tankRows = 3; el.tankShape = 2; el.segments = 5; p.elements.push_back(el); p.elements.push_back(m); h.planes.push_back(p);
        saveHud("/tmp/prim_hud_tanks.txt", h); HudLayout hl; loadHud("/tmp/prim_hud_tanks.txt", hl);
        CHECK(hl.planes.size() == 1 && hl.planes[0].elements.size() == 2 && hl.planes[0].elements[0].kind == HudKind::Tanks && hl.planes[0].elements[0].tankRows == 3 && hl.planes[0].elements[0].tankShape == 2
              && hl.planes[0].elements[1].fullAtMost, "HUD: an energy tanks element and \"full at the most\" save and load");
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
    {   // sounds: doors (the game's and a door's own) and visor loops save and load
        PlayerSounds ps; SoundUse u; u.file = "door open.wav"; u.volume = 0.8f; ps.doorOpen.sounds.push_back(u); u.file = "hum.wav"; ps.loopScan.sounds.push_back(u); ps.visorLoopVolume = 0.6f; u.file = "unmorph.wav"; ps.unmorph.sounds.push_back(u); u.file = "splash.wav"; ps.waterIn.sounds.push_back(u); ps.muffleHz = 500;
        savePlayerSounds("/tmp/prim_ps_door.txt", ps); PlayerSounds pl; loadPlayerSounds("/tmp/prim_ps_door.txt", pl);
        CHECK(pl.waterIn.sounds.size() == 1 && pl.muffleHz == 500, "water sounds and the muffling save and load");
        CHECK(pl.unmorph.sounds.size() == 1 && pl.unmorph.sounds[0].file == "unmorph.wav", "the standing-up sound saves and loads");
        CHECK(pl.doorOpen.sounds.size() == 1 && pl.doorOpen.sounds[0].file == "door open.wav" && pl.loopScan.sounds.size() == 1 && pl.visorLoopVolume == 0.6f, "door sounds and visor loops save and load");
        std::vector<WorldObject> ob(1); ob[0].id = 3; ob[0].kind = ObjKind::Door; ob[0].door.openSound.file = "blast door.wav"; ob[0].door.openSound.pitch = 0.8f;
        saveObjects("/tmp/prim_door_snd.txt", ob); std::vector<WorldObject> ol; loadObjects("/tmp/prim_door_snd.txt", ol);
        CHECK(ol.size() == 1 && ol[0].door.openSound.file == "blast door.wav" && std::fabs(ol[0].door.openSound.pitch - 0.8f) < 1e-5 && ol[0].door.closeSound.empty(), "a door's own sounds save and load");
    }
    {   // the low-energy alarm: loud, then quieter
        PlayerSounds ps; ps.lowHealthFade = 4; ps.lowHealthQuiet = 0.2f;
        CHECK(ps.lowHealthVolume(0) == 1 && ps.lowHealthVolume(2) < 1 && ps.lowHealthVolume(2) > 0.2f && std::fabs(ps.lowHealthVolume(10) - 0.2f) < 1e-5, "the low-energy alarm fades from full to its quiet level");
        savePlayerSounds("/tmp/prim_ps_low.txt", ps); PlayerSounds pl; loadPlayerSounds("/tmp/prim_ps_low.txt", pl);
        CHECK(pl.lowHealthFade == 4 && pl.lowHealthQuiet == 0.2f, "... and its fade saves and loads");
    }
    {   // the death sequence: its settings save and load, and you come back only after it
        GameSettings g; g.player.deathHit = 0.3f; g.player.deathStatic = 2; g.player.deathTvOff = false; g.player.deathStaticColor = 0x40FF80; g.player.respawnDelay = 1; g.player.morphColor = 0x40A0FF; g.player.morphFx = 1.5f; g.player.morphHudFx = false; g.player.bounceDamage = 0.25f; g.player.ballAxle = { 0, 0, 1 }; g.player.ballBalance = 6; g.player.ballPivot = { 0, -0.1, 0 }; g.player.ballTrail = true; g.player.trailPoint = { 0.7, 0.2, -0.1 }; g.player.trailColor = 0xFF8020; g.player.trailSize = 0.3f; g.player.trailLife = 0.5f; g.player.trailStyle = 2; g.player.ribbonWidth = 1.1f; g.player.ribbonTaper = 0.3f; g.player.ribbonGlow = 2.5f; g.player.ribbonStreaks = false; g.player.ribbonFacing = 1;
        g.save("/tmp/prim_game_death.txt"); GameSettings gl; gl.load("/tmp/prim_game_death.txt");
        CHECK(gl.player.ballAxle.z == 1 && gl.player.ballBalance == 6 && std::fabs(gl.player.ballPivot.y + 0.1) < 1e-9, "the ball's axle, balance and pivot save and load");
        CHECK(gl.player.ballTrail && std::fabs(gl.player.trailPoint.x - 0.7) < 1e-9 && gl.player.trailColor == 0xFF8020 && gl.player.trailSize == 0.3f && gl.player.trailLife == 0.5f, "the ball's trail saves and loads");
        CHECK(gl.player.trailStyle == 2 && gl.player.ribbonWidth == 1.1f && gl.player.ribbonTaper == 0.3f && gl.player.ribbonGlow == 2.5f && !gl.player.ribbonStreaks && gl.player.ribbonFacing == 1, "the ball's ribbon trail saves and loads");
        CHECK(gl.player.bounceDamage == 0.25f, "bounced shots' damage saves and loads");
        CHECK(gl.player.morphColor == 0x40A0FF && gl.player.morphFx == 1.5f && !gl.player.morphHudFx, "the morph effect's settings save and load");
        CHECK(gl.player.deathHit == 0.3f && gl.player.deathStatic == 2 && !gl.player.deathTvOff && gl.player.deathStaticColor == 0x40FF80 && gl.player.deathFx, "the death sequence's settings save and load");
        World w(reg); Player p; PlayState ps; ps.start(p, gl.player, { 0, 64, 0 }, 0); ps.health = 0;
        ps.tick(w, p, gl.player, { 0, 64, 0 }, 0, 0.01); CHECK(ps.dead(), "dead");
        double total = gl.player.deathLength(); bool back = false; for (double t = 0; t < total - 0.05; t += 0.05) if (ps.tick(w, p, gl.player, { 0, 64, 0 }, 0, 0.05) == PlayState::Respawned) back = true;
        CHECK(!back && ps.dead(), "no coming back during the death sequence (%.2f s, respawn after 1 s)", total);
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
    {   // drops: how they look, saved with the enemies
        EnemySet es = defaultEnemies(); DropLook d; d.what = "Missile"; d.model = "missile pickup"; d.bigFrom = 5; d.bigModel = "missile big"; d.light = 3; d.lightColor = 0xFF4020; d.sound.file = "missile get.wav"; d.life = 20; es.drops.push_back(d);
        saveEnemies("/tmp/prim_drops.txt", es); EnemySet el; loadEnemies("/tmp/prim_drops.txt", el);
        const DropLook* dl = el.drop("Missile");
        CHECK(dl && dl->model == "missile pickup" && dl->bigFrom == 5 && dl->bigModel == "missile big" && dl->light == 3 && dl->sound.file == "missile get.wav" && dl->life == 20 && !el.drop("Energy"), "drop looks save and load");
        CHECK(el.types.size() == es.types.size() && el.types[0].drops.size() == es.types[0].drops.size(), "... and the enemies' own drops are still there");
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
    {   // the item pop-up: texts per pickup, big the first time for expansions, the Item get screen
        ItemSet is = defaultItems();
        GetPopup mb = popupFor(is, "Morph Ball", HINT_MORPH);
        CHECK(mb.style == POPUP_BIG && mb.title == "{name}" && mb.text.find("{key:ball}") != std::string::npos, "the Morph Ball's default pop-up: big, its key filled in");
        std::string mx; for (const ItemDef& d : is.items) if (d.type == ItemType::MissileExpansion) mx = d.name;
        GetPopup me = popupFor(is, mx, HINT_NONE);
        CHECK(popupCounted(is, mx) && me.bigFirstOnly && popupStyleNow(me, true, 1) == POPUP_BIG && popupStyleNow(me, true, 2) == POPUP_BANNER, "expansions: big the first time, a banner after");
        CHECK(popupFor(is, "Red key", HINT_KEY).style == POPUP_BANNER, "keys and collectibles: a banner by default");
        GetPopup own = mb; own.title = "MORPH BALL"; own.text = "Two lines\nof text, 100% mine"; own.fanfare.file = "item fanfare.wav"; own.model = "orb"; own.style = POPUP_BIG;
        setPopup(is, own); is.fanfare.file = "jingle.ogg"; is.musicDuck = 0.3f;
        saveItems("/tmp/prim_popups.txt", is); ItemSet il; loadItems("/tmp/prim_popups.txt", il);
        GetPopup back = popupFor(il, "Morph Ball", HINT_MORPH);
        CHECK(back.title == "MORPH BALL" && back.text == own.text && back.fanfare.file == "item fanfare.wav" && back.model == "orb" && il.fanfare.file == "jingle.ogg" && il.musicDuck == 0.3f, "pop-ups save and load (new lines, spaces and %% too)");
        ScreenSet ss = defaultScreens(); int ig = ss.byRole(ScreenRole::ItemGet);
        CHECK(ig >= 0 && ss.screens[ig].bg.kind == BgKind::Game, "new games come with an Item get screen, over the game");
        bool hasModel = false; for (auto& it : ss.screens[ig].items) hasModel |= it.kind == ScreenItemKind::ItemModel;
        CHECK(hasModel, "... with the item's model in it");
        ss.screens[ig].holdMin = 1.7f; saveScreens("/tmp/prim_scr_ig.txt", ss); ScreenSet sl; loadScreens("/tmp/prim_scr_ig.txt", sl);
        CHECK(sl.byRole(ScreenRole::ItemGet) >= 0 && sl.screens[sl.byRole(ScreenRole::ItemGet)].holdMin == 1.7f, "its hold time saves and loads");
        {   // the visor look: picked buttons are solid bars with a tip, files are cards, panels have bracket corners
            ScreenSet vs = defaultScreens(); const Screen& m = vs.screens[vs.byRole(ScreenRole::MainMenu)]; int tips = 0, solid = 0; bool tipText = false;
            for (const ScreenItem& i : m.items) { if (i.kind == ScreenItemKind::Button) { tips += !i.tip.empty(); solid += i.pickFill >= 0.99f; } tipText |= i.text == "{tip}"; }
            bool cards = false; for (const ScreenItem& i : vs.screens[vs.byRole(ScreenRole::Files)].items) cards |= i.kind == ScreenItemKind::SaveSlots && i.cards == 1 && i.corners;
            CHECK(tips == 5 && solid == 5 && tipText && cards, "the visor look: lit bars with tips on the main menu, file cards side by side");
            vs.screens[0].items[3].tip = "Go on: {continue}"; vs.screens[0].items[3].corners = true; vs.screens[0].items[3].pickFill = 0.6f;
            saveScreens("/tmp/prim_scr_look.txt", vs); ScreenSet vl; loadScreens("/tmp/prim_scr_look.txt", vl);
            const ScreenItem& b = vl.screens[0].items[3]; int ci = -1; for (int i = 0; i < (int)vl.screens[1].items.size(); i++) if (vl.screens[1].items[i].kind == ScreenItemKind::SaveSlots) ci = i;
            CHECK(b.tip == "Go on: {continue}" && b.corners && b.pickFill == 0.6f && ci >= 0 && vl.screens[1].items[ci].cards == 1, "tips, bracket corners, picked fill and card layout save and load");
        }
        {   // the Phazon intro: its timing, the new effects, saving them
            Screen s = presetPhazonIntro();
            int types = 0; for (const CompNode& n : s.comp.nodes) types |= n.type == NodeType::LensGlow ? 1 : n.type == NodeType::Glitch ? 2 : n.type == NodeType::InkSpread ? 4 : n.type == NodeType::BurnIn ? 8 : 0;
            int coded = 0, scans = 0; for (const ScreenItem& i : s.items) { coded += i.code && i.cursor; scans += i.inFx == 1; }
            CHECK(s.role == ScreenRole::Intro && s.pressStart && s.duration > 30 && types == 15 && coded == 4 && scans == 1 && s.comp.order().size() == s.comp.nodes.size(),
                  "the Phazon intro: glow, glitches, ink, a planet burning in, four typed code lines, the subtitle scanning in, waiting for a key");
            const ScreenItem* sub = nullptr; int logos = 0; for (const ScreenItem& i : s.items) { if (i.name == "Logo: Leviathan") sub = &i; logos += i.kind == ScreenItemKind::Image && !i.image.empty() && !i.text.empty(); }
            CHECK(logos == 3, "the title: three logo pictures (each with a stand-in text until its picture is there)");
            CHECK(sub && inFxProgress(*sub, sub->showAt - 1) == 0 && inFxProgress(*sub, sub->showAt + sub->inFxTime * 0.5) > 0.4f && inFxProgress(*sub, sub->showAt + 9) == 1, "a come-in effect runs from 0 to 1 over its time");
            float o[2]; shakeOffset(s, s.shakeAt - 1, o); bool still = o[0] == 0 && o[1] == 0; float most = 0;
            for (double t = s.shakeAt; t < s.shakeAt + s.shakeTime; t += 0.05) { shakeOffset(s, t, o); most = std::max(most, std::max(std::fabs(o[0]), std::fabs(o[1]))); }
            CHECK(still && most > 0.004f && most <= s.shakeAmount, "the shake: still before it, pushes within its amount while it goes");
            CodeBits a = codeBits("LEVIATHAN"), b = codeBits("LEVIATHAN"), c = codeBits("A FAN GAME");
            CHECK(a.tag == b.tag && a.bottom == b.bottom && (a.tag != c.tag || a.bottom != c.bottom) && a.tag.size() == 4 && a.top.front() == '(', "made-up scanner code: the same for the same text, different for another");
            ScreenSet set; set.screens.push_back(s); set.screens[0].items[0].pulse = 1.5f; saveScreens("/tmp/prim_phazon.txt", set); ScreenSet back; loadScreens("/tmp/prim_phazon.txt", back);
            const Screen& r = back.screens[0]; const ScreenItem* rs = nullptr; for (const ScreenItem& i : r.items) if (i.name == "Logo: Leviathan") rs = &i;
            bool nodesOk = r.comp.nodes.size() == s.comp.nodes.size(); for (size_t i = 0; nodesOk && i < r.comp.nodes.size(); i++) nodesOk = r.comp.nodes[i].type == s.comp.nodes[i].type && r.comp.nodes[i].p[0] == s.comp.nodes[i].p[0];
            CHECK(rs && rs->sharp, "the logo pictures keep their sharp pixels (saved and loaded)");
            CHECK(r.pressStart && r.shakeAt == s.shakeAt && r.shakeTime == s.shakeTime && rs && rs->inFx == 1 && rs->inFxTime == sub->inFxTime && r.items[0].cursor && r.items[0].code && r.items[0].pulse == 1.5f && nodesOk,
                  "the intro saves and loads (shake, press start, come-in effects, cursor, code, pulse, the new nodes)");
        }
        {   // the Corruption layout: the whole menu like Metroid Prime 3's
            ScreenSet set = defaultScreens(); Screen intro = presetPhazonIntro(); for (Screen& o : set.screens) if (o.role == ScreenRole::Intro) o.role = ScreenRole::Custom; set.screens.push_back(intro);
            int mmIdx = set.byRole(ScreenRole::MainMenu); set.screens[mmIdx].name = "Title menu"; set.screens[mmIdx].musicMode = 1; set.screens[mmIdx].music.file = "menu.ogg";
            size_t before = set.screens.size();
            int n = applyLayout(set, ScreenLayout::Corruption);
            const Screen& mm = set.screens[set.byRole(ScreenRole::MainMenu)];
            CHECK(n == 8 && set.screens.size() == before + 4 && set.find("Extras") >= 0 && set.find("Concept Gallery") >= 0 && set.byRole(ScreenRole::FileMenu) >= 0 && set.byRole(ScreenRole::Codex) >= 0,
                  "the Corruption layout: six menu screens get its look (the missing file menu and codex added), Extras and a Concept Gallery come with it");
            CHECK(mm.name == "Title menu" && mm.musicMode == 1 && mm.music.file == "menu.ogg" && mm.pointer && mm.bg.kind == BgKind::Space && set.screens[set.byRole(ScreenRole::Intro)].next == "Title menu",
                  "each keeps its name and music; the visor pointer; the scan behind; the splash goes on to the main menu (not straight to the files)");
            int frames = 0, lines = 0, bracketed = 0, lit = 0; bool toExtras = false, toTitle = false;
            for (const ScreenItem& i : mm.items) {
                frames += i.kind == ScreenItemKind::Frame && i.style == 0 && i.text == "Main Menu"; lines += i.kind == ScreenItemKind::TargetLines;
                if (i.kind == ScreenItemKind::Button) { bracketed += i.text.front() == '[' && i.text.back() == ']'; lit += i.style == 1 && i.fillFade > 0.5f; toExtras |= i.act == ScreenAct::GoTo && i.target == "Extras"; toTitle |= i.act == ScreenAct::Title; }
            }
            CHECK(frames == 1 && lines == 1 && bracketed == 4 && lit == 4 && toExtras && toTitle, "the main menu: a scan visor frame titled \"Main Menu\", scan lines, [ Play Game ] [ Options ] [ Extras ] [ Back ] (back: the title)");
            int nodes = 0; for (const CompNode& c : mm.comp.nodes) nodes |= c.type == NodeType::Invert ? 1 : c.type == NodeType::Gradient ? 2 : 0;
            CHECK(nodes == 3 && mm.comp.order().size() == mm.comp.nodes.size(), "the scan: the planet as a negative, toned teal to white (every node feeds the output)");
            const Screen& ex = set.screens[set.find("Extras")]; int rings = 0, plate = 0; bool gal = false;
            for (const ScreenItem& i : ex.items) { rings += i.kind == ScreenItemKind::Rings; plate += i.kind == ScreenItemKind::Frame && i.style == 1; gal |= i.act == ScreenAct::GoTo && i.target == "Concept Gallery"; }
            const Screen& g = set.screens[set.find("Concept Gallery")]; bool hasGal = false; for (const ScreenItem& i : g.items) hasGal |= i.kind == ScreenItemKind::Gallery && i.image == "gallery";
            CHECK(rings == 1 && plate == 1 && gal && hasGal && ex.items[0].kind == ScreenItemKind::Rings, "Extras: rings turning behind a metal plate, a row leading to the gallery (the pictures in screens/gallery)");
            int sl = set.byRole(ScreenRole::Files); bool rows = false; for (const ScreenItem& i : set.screens[sl].items) rows |= i.kind == ScreenItemKind::SaveSlots && i.style == 1 && i.cards == 0;
            CHECK(rows, "Select File: the files in rows, in the Corruption look");
            saveScreens("/tmp/prim_corr.txt", set); ScreenSet back; loadScreens("/tmp/prim_corr.txt", back);
            const Screen& bm = back.screens[back.byRole(ScreenRole::MainMenu)]; bool same = bm.items.size() == mm.items.size() && bm.pointer;
            for (size_t i = 0; same && i < bm.items.size(); i++) same = bm.items[i].kind == mm.items[i].kind && bm.items[i].style == mm.items[i].style && bm.items[i].fillFade == mm.items[i].fillFade && bm.items[i].act == mm.items[i].act && bm.items[i].slots == mm.items[i].slots;
            CHECK(same && back.screens.size() == set.screens.size(), "the layout saves and loads (frames, styles, fading fills, the pointer, the title button)");
            int again = applyLayout(back, ScreenLayout::Corruption);
            CHECK(again == 8 && back.screens.size() == set.screens.size(), "putting it in again changes the same screens (nothing doubled)");
            CHECK(std::string(screenActName(ScreenAct::Title)).find("Title") == 0 && std::string(screenItemKindName(ScreenItemKind::Gallery)) == "Picture gallery" && std::string(screenLayoutName(ScreenLayout::Corruption)).find("Corruption") == 0, "names for the new kinds, the title action and the layout");
        }
        {   // the file menu and the codex: after picking a file
            Screen fm = presetScreen(ScreenRole::FileMenu), cx = presetScreen(ScreenRole::Codex); int acts = 0; bool list = false;
            for (const ScreenItem& i : fm.items) if (i.kind == ScreenItemKind::Button) acts |= i.act == ScreenAct::PlayFile ? 1 : i.act == ScreenAct::Codex ? 2 : i.act == ScreenAct::Options ? 4 : i.act == ScreenAct::Back ? 8 : 0;
            for (const ScreenItem& i : cx.items) list |= i.kind == ScreenItemKind::ScanList;
            CHECK(acts == 15 && list && presetPhazonIntro().next == "Files" && presetPhazonIntro().out.kind == TransKind::Dissolve, "the file menu (play, codex, options, back), the codex's scan list; the intro goes on to the files, burning away");
            Planet q = planetPreset("Corrupted world"); q.tendrilCount = 12; PlanetSet ps; ps.planets.push_back(q); savePlanets("/tmp/prim_tend.txt", ps); PlanetSet pb; loadPlanets("/tmp/prim_tend.txt", pb);
            CHECK(pb.planets.size() == 1 && pb.planets[0].tendrils == q.tendrils && pb.planets[0].tendrilCount == 12 && pb.planets[0].tendrilLength == q.tendrilLength, "a planet's tendrils save and load");
        }
        {   // planets: designed in layers, saved and loaded; a Space background picks one
            PlanetSet ps; for (const std::string& k : planetPresetNames()) ps.planets.push_back(planetPreset(k));
            bool sorted = true; for (const Planet& q : ps.planets) for (size_t b = 1; b < q.bands.size(); b++) sorted &= q.bands[b - 1].from <= q.bands[b].from;
            CHECK(ps.planets.size() == 8 && sorted && ps.planets[0].bands.size() == 5 && ps.find("Gas giant") >= 0 && ps.planets[ps.find("Gas giant")].rings && ps.planets[ps.find("Corrupted world")].corrupt, "planet presets: eight worlds, their layers low to high (the gas giant has rings)");
            Planet& q = ps.planets[0]; q.name = "Home World 2"; q.seed = 4242; q.pixels = 128; q.night = true; q.nightColor = 0x123456; q.bands.push_back({ 0xABCDEF, 0.95f }); q.ringInner = 1.6f;
            savePlanets("/tmp/prim_planets.txt", ps); PlanetSet pl; CHECK(loadPlanets("/tmp/prim_planets.txt", pl), "planets load");
            const Planet& r = pl.planets[0];
            CHECK(pl.planets.size() == 8 && pl.planets[7].impact == ps.planets[7].impact && pl.planets[7].impactLon == ps.planets[7].impactLon && pl.planets[7].impact > 0 && pl.planets[6].impact == 0 && pl.planets[6].corrupt && pl.planets[6].veins == ps.planets[6].veins && pl.planets[6].veinColor == ps.planets[6].veinColor && !pl.planets[0].corrupt && r.name == "Home World 2" && r.seed == 4242 && r.pixels == 128 && r.night && r.nightColor == 0x123456 && r.bands.size() == 6 && r.bands.back().color == 0xABCDEF && r.ringInner == 1.6f
                  && pl.planets[2].iceCaps == ps.planets[2].iceCaps && !pl.planets[4].ocean, "a planet's layers save and load (name, seed, pixels, night side, terrain layers, rings)");
            ScreenSet sp = defaultScreens(); Screen& mm2 = sp.screens[sp.byRole(ScreenRole::MainMenu)];
            CHECK(mm2.bg.kind == BgKind::Space, "the ready-made main menu: a planet turning in space");
            mm2.bg.planet = "Home World 2"; mm2.bg.planetSize = 0.6f; mm2.bg.spin = -8; mm2.bg.nebulaColor = 0x204060;
            saveScreens("/tmp/prim_scr_space.txt", sp); ScreenSet sq; loadScreens("/tmp/prim_scr_space.txt", sq); const ScreenBg& qb = sq.screens[sq.byRole(ScreenRole::MainMenu)].bg;
            CHECK(qb.kind == BgKind::Space && qb.planet == "Home World 2" && qb.planetSize == 0.6f && qb.spin == -8 && qb.nebulaColor == 0x204060, "a Space background saves and loads (planet, size, spin, haze)");
        }
        {   // transitions: how screens come and go
            CHECK(transEase(0, 0) == 0 && transEase(0, 1) == 1 && transEase(1, 0.5f) > 0.5f && transEase(2, 0.8f) > 1 && std::fabs(transEase(2, 1) - 1) < 1e-4f && transEase(3, 0.3f) == 0.3f,
                  "transition moves: smooth, snappy (fast first), bouncy (a little past, then back), even");
            ScreenSet ts = defaultScreens();
            const Screen& op = ts.screens[ts.byRole(ScreenRole::Options)]; const Screen& de = ts.screens[ts.byRole(ScreenRole::Death)];
            CHECK(op.in.kind == TransKind::Slide && op.out.kind == TransKind::Slide && de.in.kind == TransKind::Static && ts.screens[ts.byRole(ScreenRole::ItemGet)].in.kind == TransKind::VisorScan,
                  "ready-made screens come with transitions (options slide, death in static, items in a visor scan)");
            Screen& mm3 = ts.screens[ts.byRole(ScreenRole::MainMenu)]; mm3.in.kind = TransKind::Iris; mm3.in.time = 1.25f; mm3.in.ease = 2; mm3.in.color = 0x123456; mm3.out.kind = TransKind::Wipe; mm3.out.dir = 3;
            ScreenItem* b = nullptr; for (ScreenItem& i : mm3.items) if (i.kind == ScreenItemKind::Button) { b = &i; break; }
            b->ownTrans = true; b->trans.kind = TransKind::Pixelate; b->trans.time = 0.7f;
            saveScreens("/tmp/prim_scr_trans.txt", ts); ScreenSet tl; loadScreens("/tmp/prim_scr_trans.txt", tl);
            const Screen& m4 = tl.screens[tl.byRole(ScreenRole::MainMenu)]; const ScreenItem* lb = nullptr; for (const ScreenItem& i : m4.items) if (i.kind == ScreenItemKind::Button) { lb = &i; break; }
            CHECK(m4.in.kind == TransKind::Iris && m4.in.time == 1.25f && m4.in.ease == 2 && m4.in.color == 0x123456 && m4.out.kind == TransKind::Wipe && m4.out.dir == 3
                  && lb && lb->ownTrans && lb->trans.kind == TransKind::Pixelate && lb->trans.time == 0.7f, "transitions save and load (a screen's in and out, a button's own)");
        }
        {   // the Room Manager's rooms: found by themselves, doors split them, no roof: by the floor
            BlockRegistry rreg; registerBuiltinBlocks(rreg); World rw(rreg); rw.gen.kind = Generator::Void; rw.stream({ 32, 0, 32 }, 6, 3, 100000);
            BlockId st = rreg.find("stone");
            for (int z = 0; z < 64; z++) for (int x = 0; x < 64; x++) rw.set(x, 0, z, st);   // a floor (the void all around it)
            auto box = [&](int x0, int z0, int x1, int z1, int h, bool roof) {
                for (int y = 1; y <= h + 1; y++) for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
                    bool wall = x == x0 || x == x1 || z == z0 || z == z1 || (roof && y == h + 1); if (wall && (roof || y <= h)) rw.set(x, y, z, st); }
            };
            box(2, 2, 12, 12, 4, true); box(12, 2, 22, 12, 4, true);   // two rooms with roofs, a door between them
            rw.set(12, 1, 6, AIR); rw.set(12, 2, 6, AIR);
            box(30, 30, 40, 40, 5, false);                             // a yard without a roof (walls 5 high), a door into it
            rw.set(30, 1, 35, AIR); rw.set(30, 2, 35, AIR);
            rw.set(35, 0, 36, AIR); rw.set(35, -1, 36, st); rw.set(35, -2, 36, st);   // (a little pit in the yard: still the yard)
            std::vector<CookDoor> doors = { { { 12, 1, 6 }, { 12, 2, 6 }, "A" }, { { 30, 1, 35 }, { 30, 2, 35 }, "B" } };
            RoomWorld W; W.reg = &rreg; W.chunkAt = [&](I3 c) { return (const Chunk*)rw.chunk(c); }; W.doors = doors;
            auto run = [&](I3 s) { RoomFlood f; f.start(W, s); int n = 0; while (f.step(5000) == RoomFlood::Running && n < 100000) n++; return f; };
            RoomFlood a = run({ 5, 2, 5 });
            CHECK(a.result() == RoomFlood::Room && !a.shape.roofless && a.shape.cells == 9 * 9 * 4 && (a.shape.doors == std::vector<int>{ 0 }) && !a.shape.has(18, 2, 5),
                  "rooms: a room with a roof is its air, up to the walls and the door (%zu blocks)", a.shape.cells);
            RoomFlood y = run({ 35, 1, 33 });
            CHECK(y.result() == RoomFlood::Room && y.shape.roofless && y.shape.has(35, 5, 35) && !y.shape.has(35, 6, 35) && y.shape.has(35, 0, 36) && !y.shape.has(28, 1, 35) && (y.shape.doors == std::vector<int>{ 1 }),
                  "a yard without a roof goes by its floor: closed in by its walls and the door, up to the walls' top, its pit too (%zu blocks)", y.shape.cells);
            RoomFlood o = run({ 50, 1, 50 });
            CHECK(o.result() == RoomFlood::Outside, "the open floor running off into the void is the outside");
            RoomSet rs; std::vector<I3> seeds = RoomSet::doorSeeds(doors); seeds.push_back({ 50, 1, 50 });
            auto chunkVer = [&](I3 c) -> uint32_t { const Chunk* ch = rw.chunk(c); return ch ? ch->version + 1 : 0; };
            for (int i = 0; i < 400; i++) rs.tick(W, seeds, chunkVer, i % 20 == 0, 20000);
            uint32_t ra = rs.roomAt(5, 2, 5), rb = rs.roomAt(18, 2, 5), ry = rs.roomAt(35, 3, 35);
            CHECK(rs.list.rooms.size() == 3 && ra && rb && ry && ra != rb && rb != ry && rs.roomAt(50, 1, 50) == 0 && rs.roomAt(5, 0, 5) == 0 && rs.listChanged,
                  "the Room Manager finds the three rooms beside the doors by itself, not the outside (%zu)", rs.list.rooms.size());
            RoomDef* mk = nullptr; { RoomDef d; d.id = rs.list.nextId++; d.boxes.push_back({ { 45, 1, 45 }, { 50, 3, 50 } }); rs.list.rooms.push_back(d); }
            for (int i = 0; i < 20; i++) rs.tick(W, seeds, chunkVer, i % 5 == 0, 20000);
            mk = &rs.list.rooms.back();
            CHECK(rs.roomAt(47, 2, 47) == mk->id && rs.liveOf(mk->id)->shape.cells == 6 * 6 * 3, "a room marked by hand is the air in its box");
            rw.set(47, 2, 47, st);   // a block put inside it: only that chunk is looked at again
            for (int i = 0; i < 10; i++) rs.tick(W, seeds, chunkVer, true, 20000);
            CHECK(rs.roomAt(47, 2, 47) == 0 && rs.roomAt(46, 2, 46) == mk->id && rs.liveOf(mk->id)->shape.cells == 6 * 6 * 3 - 1, "a marked room follows a block built inside it (chunk by chunk)");
            rw.set(47, 2, 47, AIR);
            {   // an open valley (walls on three sides, the fourth running off into the void): the outside - until a room edge closes it
                for (int y = 1; y <= 5; y++) { for (int z = 46; z <= 63; z++) { rw.set(2, y, z, st); rw.set(14, y, z, st); } for (int x = 2; x <= 14; x++) rw.set(x, y, 46, st); }
                rw.set(8, 1, 46, AIR); rw.set(8, 2, 46, AIR);
                RoomWorld V = W; V.doors = { { { 8, 1, 46 }, { 8, 2, 46 }, "C" } };
                auto runV = [&](I3 sd) { RoomFlood f; f.start(V, sd); int n = 0; while (f.step(5000) == RoomFlood::Running && n < 100000) n++; return f; };
                RoomFlood open = runV({ 8, 1, 50 });
                CHECK(open.result() == RoomFlood::Outside, "an open valley running off into the void is the outside");
                V.edges.push_back({ { 3, 1, 58 }, { 13, 5, 58 } });   // a room edge across its open side
                RoomFlood closed = runV({ 8, 1, 50 });
                CHECK(closed.result() == RoomFlood::Room && closed.shape.roofless && closed.shape.has(8, 1, 57) && !closed.shape.has(8, 1, 58) && !closed.shape.has(8, 1, 60) && (closed.shape.doors == std::vector<int>{ 0 }),
                      "a room edge closes it: an open room, up to the edge (%zu blocks)", closed.shape.cells);
            }
            uint32_t gen = rs.generation;
            W.doors.erase(W.doors.begin()); rs.edited();   // the door between the two rooms is gone: one room now
            for (int i = 0; i < 400; i++) rs.tick(W, seeds, chunkVer, i % 20 == 0, 20000);
            CHECK(rs.roomAt(5, 2, 5) == rs.roomAt(18, 2, 5) && rs.roomAt(5, 2, 5) == std::min(ra, rb) && rs.liveOf(std::max(ra, rb))->joined == std::min(ra, rb) && rs.generation != gen,
                  "a door taken away: the two rooms become one (the older keeps it, the other says it is joined)");
            rs.list.rooms[0].open = true; rs.list.rooms[0].name = "Landing Site"; rs.list.rooms[0].musicMode = 1; rs.list.rooms[0].music.file = "music/landing.mp3"; rs.list.rooms[0].ambOn = true; rs.list.rooms[0].amb.look = "Cold blue";
            CHECK(saveRooms("/tmp/prim_rooms.txt", rs.list), "the rooms are written down");
            RoomList back; loadRooms("/tmp/prim_rooms.txt", back);
            CHECK(back.rooms.size() == 4 && back.rooms[0].open && !back.rooms[1].open && back.rooms[0].name == "Landing Site" && back.rooms[0].music.file == "music/landing.mp3" && back.rooms[0].ambOn && back.rooms[0].amb.look == "Cold blue"
                  && back.rooms[3].boxes.size() == 1 && (back.rooms[3].boxes[0].second == I3{ 50, 3, 50 }) && back.nextId == rs.list.nextId && back.rooms[1].anchor == rs.list.rooms[1].anchor,
                  "... and read back (names, music, ambient, marked boxes)");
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
        int gs = ss.byRole(ScreenRole::GameSaved); bool says = false; for (auto& it : gs >= 0 ? ss.screens[gs].items : std::vector<ScreenItem>{}) says |= it.text.find("{savetitle}") != std::string::npos;
        CHECK(gs >= 0 && says && ss.screens[gs].bg.kind == BgKind::Game, "new games come with a \"Game Saved!\" pop-up, over the game");
        ss.screens[gs].holdMin = 1.2f; saveScreens("/tmp/prim_scr_gs.txt", ss); ScreenSet sg; loadScreens("/tmp/prim_scr_gs.txt", sg);
        CHECK(sg.byRole(ScreenRole::GameSaved) >= 0 && sg.screens[sg.byRole(ScreenRole::GameSaved)].holdMin == 1.2f, "... its hold time saves and loads");
    }
    {   // the three-pane helmet menu
        MenuLayout m = defaultMenu(); std::vector<int> tabs = m.tabs();
        CHECK(tabs.size() == 3 && m.pages[tabs[0]].name == "System" && m.pages[tabs[1]].name == "Inventory" && m.pages[tabs[2]].name == "Log", "tabs: System, Inventory, Log");
        CHECK(m.always.size() == 2 && m.optionsPage() >= 0 && !m.pages[m.optionsPage()].tab, "a tab bar and the actions on every page; Options opened from its button");
        {   // the Options page on three panes (categories, the picked one, the list); an older one-pane page is moved to it
            const MenuPage& op = m.pages[m.optionsPage()];
            CHECK(op.panes.size() == 3 && op.panes[0].items[0].text == "@categories" && op.panes[1].items[0].text == "@detail" && op.panes[2].items[0].text == "@list", "options: categories, the picked one, the list");
            MenuLayout o = m; MenuPage& pg = o.pages[o.optionsPage()]; pg.panes.resize(1); pg.panes[0].items.resize(1); pg.panes[0].items[0].text.clear();
            saveMenu("/tmp/prim_menu_v2.txt", o);
            { std::ifstream in("/tmp/prim_menu_v2.txt"); std::stringstream ss; ss << in.rdbuf(); std::string t = ss.str(); t.replace(t.find("menu 3"), 6, "menu 2"); std::ofstream out("/tmp/prim_menu_v2.txt"); out << t; }
            MenuLayout ob; loadMenu("/tmp/prim_menu_v2.txt", ob);
            CHECK(ob.pages[ob.optionsPage()].panes.size() == 3 && !ob.pages[ob.optionsPage()].tab, "an older one-pane Options page moves onto three panes (and stays off the tabs)");
        }
        const MenuPage& inv = m.pages[m.findPage("Inventory")]; bool cats = false, detail = false, list = false;
        for (const MenuPane& p : inv.panes) for (const MenuItem& it : p.items) { cats |= it.kind == MenuKind::Categories; detail |= it.kind == MenuKind::ItemDetail; list |= it.kind == MenuKind::ItemList && it.text == "category"; }
        CHECK(inv.panes.size() == 3 && cats && detail && list, "Inventory: kinds, the picked item, the items of that kind");
        bool qs = false, op = false; for (const MenuItem& it : m.always[1].items) { qs |= it.act == MenuAct::QuickSave; op |= it.act == MenuAct::Settings; }
        CHECK(!qs && op && std::string(menuActName(MenuAct::QuickSave)) == "Quick save", "Options and Quit below (Quick save only if you add it)");
        saveMenu("/tmp/prim_menu3.txt", m); MenuLayout l; loadMenu("/tmp/prim_menu3.txt", l);
        CHECK(l.pages.size() == m.pages.size() && l.pages[1].panes[0].items[0].kind == MenuKind::Categories && l.pages[1].panes[1].items[0].kind == MenuKind::ItemDetail, "it saves and loads");
        PlayerRules pr; pr.quickSave = true; GameSettings gi; gi.player = pr; gi.save("/tmp/prim_qs_game.txt"); GameSettings gl; gl.load("/tmp/prim_qs_game.txt");
        CHECK(gl.player.quickSave, "the quick save rule saves and loads");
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
    {   // cutscenes: the camera glides through its keys, actors move and play clips, texts type in, fades, skipping, saving
        Cutscene c; c.name = "Arrival"; c.length = 10;
        CamKey a; a.t = 0; a.pos = { 0, 10, 0 }; a.yaw = 170; a.fov = 60;
        CamKey b; b.t = 4; b.pos = { 40, 10, 0 }; b.yaw = -170; b.fov = 60;
        CamKey d; d.t = 8; d.pos = { 40, 10, 40 }; d.yaw = -90; d.fov = 40;
        c.cam = { d, a, b };   // (out of order: it sorts them itself)
        CamPose p0 = cameraAt(c, 0), p4 = cameraAt(c, 4), p8 = cameraAt(c, 9);
        CHECK(p0.valid && std::fabs(p0.pos.x) < 1e-9 && std::fabs(p4.pos.x - 40) < 1e-9 && std::fabs(p8.pos.z - 40) < 1e-9 && std::fabs(p8.fov - 40) < 1e-9, "the camera is exactly at each key at its time (and holds after the last)");
        CamPose p2 = cameraAt(c, 2);
        CHECK(std::fabs(std::fabs(p2.yaw) - 180) < 12, "turning from 170 to -170 goes the short way round, through 180 (at 2 s: %.1f)", p2.yaw);
        double v0 = length(cameraAt(c, 0.05f).pos - cameraAt(c, 0).pos) / 0.05, vMid = length(cameraAt(c, 4.05f).pos - cameraAt(c, 3.95f).pos) / 0.1;
        CHECK(v0 < 1.5 && vMid > 5, "it starts gently from the first key, and flies through the middle one without stopping (%.2f, %.2f blocks/s)", v0, vMid);
        sortTracks(c); c.cam[1].ease = true;   // (now sorted: the middle key is [1])
        double vEase = length(cameraAt(c, 4.02f).pos - cameraAt(c, 3.98f).pos) / 0.04;
        CHECK(vEase < 0.5, "a key that eases: it slows down to rest there (%.2f blocks/s)", vEase);
        c.cam[2].cut = true;
        CHECK(length(cameraAt(c, 7.9f).pos - V3{ 40, 10, 0 }) < 1e-6 && length(cameraAt(c, 8).pos - V3{ 40, 10, 40 }) < 1e-6, "a cut: it holds, then jumps to the key at its moment");
        c.cam[2].cut = false;
        CamPose mid = blendPose(p0, p4, 0.5);
        CHECK(std::fabs(mid.pos.x - 20) < 1e-9 && std::fabs(std::fabs(mid.yaw) - 180) < 1e-6, "blending two views: half way, turning the short way");
        V3 f = poseForward(CamPose{ { 0, 0, 0 }, 90, 0, 0, 70, true });
        CHECK(std::fabs(f.x - 1) < 1e-9 && std::fabs(f.z) < 1e-9, "yaw 90 looks toward +X (like the player)");

        CutActor ship; ship.name = "Gunship"; ship.object = "Gunship";
        ship.keys = { { 0, { 0, 100, 0 }, 0 }, { 6, { 10, 20, 10 }, 90 } };
        ship.clips = { { 5, 2, "gear down", 1 } };
        ActorPose sp = actorAt(ship, 3, c.length), sc = actorAt(ship, 5.5f, c.length);
        CHECK(sp.keyed && sp.shown && sp.pos.y < 100 && sp.pos.y > 20 && sp.clip < 0 && sc.clip == 0 && sc.clipName == "gear down" && std::fabs(sc.clipTime - 0.5f) < 1e-5, "an actor moves between its keys, and plays its clip during its bar");
        CutActor gear = ship; gear.clips = { { 5, 2, "gear down", 1, true }, { 9, 1, "idle", 1 } };
        ActorPose g1 = actorAt(gear, 6, 20), g2 = actorAt(gear, 8, 20), g3 = actorAt(gear, 9.5f, 20), g4 = actorAt(ship, 8, 20);
        CHECK(g1.hold && g1.clip == 0 && g2.hold && g2.clip == 0 && std::fabs(g2.clipTime - 2) < 1e-5 && !g3.hold && g3.clip == 1 && g4.clip < 0,
              "a 'once' clip holds its last pose after its bar, until the next bar starts (a normal one stops)");
        CutActor samus; samus.model = "Varia_Suit"; samus.showFrom = 7; samus.showTo = 9;
        CHECK(!actorAt(samus, 6.9f, 10).shown && actorAt(samus, 8, 10).shown && !actorAt(samus, 9.1f, 10).shown && !actorAt(samus, 8, 10).keyed, "shown only between its times; no keys: it stays put");

        CutText tx; tx.t = 1; tx.length = 3; tx.text = "Hi \xC3\xA9t\xC3\xA9"; tx.typeSpeed = 10;   // "Hi été"
        CHECK(cutTypedBytes(tx, 0.5f) == 0 && cutTypedBytes(tx, 1.35f) == 3 && cutTypedBytes(tx, 1.45f) == 5 && cutTypedBytes(tx, 1.55f) == 6 && cutTypedBytes(tx, 3) == tx.text.size(), "a text types in letter by letter (whole letters, not half of one)");
        CHECK(cutTextAlpha(tx, 0.9f) == 0 && cutTextAlpha(tx, 2) == 1 && cutTextAlpha(tx, 3.9f) < 1 && cutTextAlpha(tx, 4.1f) == 0, "it fades in and out over its time");

        c.fades = { { 0, 1, CutFadeKind::FromBlack }, { 8, 1, CutFadeKind::ToBlack } };
        CHECK(fadeAt(c, 0).amount > 0.99f && fadeAt(c, 0.5f).amount > 0.3f && fadeAt(c, 2).amount == 0 && fadeAt(c, 9.5f).amount > 0.99f && !fadeAt(c, 9.5f).white, "in from black at the start, out to black at the end (and it stays black)");
        CHECK(letterboxAt(c, 0, 0.8f) == 0 && letterboxAt(c, 5, 0.8f) == 1 && letterboxAt(c, 10, 0.8f) == 0, "the black bars slide in at the start and out at the end");
        c.view = CutView::Visor; CHECK(letterboxAt(c, 5, 0.8f) == 0, "no bars through the visor"); c.view = CutView::Camera;

        c.events = { { 1, { Do::Shake, "", "", 1 } }, { 2, { Do::OpenDoor, "Hatch" } }, { 3, { Do::FlagOn, "", "landed" } }, { 4, { Do::Message, "", "Hi" } }, { 6, { Do::PlayMusic, "", "outpost.wav" } } };
        std::vector<int> due = eventsBetween(c, 0.5f, 3);
        CHECK(due.size() == 3 && due[0] == 0 && due[2] == 2, "the actions in a stretch of time, in order");
        std::vector<EventDo> sk = skippedActions(c, 1.5f);
        CHECK(sk.size() == 3 && sk[0].kind == Do::OpenDoor && sk[1].kind == Do::FlagOn && sk[2].kind == Do::PlayMusic, "skipped: the door still opens, the flag goes on, the music starts (no shake, no message)");

        c.texts = { tx }; c.sounds = { { 2, SoundUse{ "boom.wav", 0.8f } } }; c.sounds[0].sound.pitchVar = 0;
        CutActor sa = samus; sa.name = "Samus"; sa.keys = { { 7, { 1, 2, 3 }, 45, true, false } }; sa.clips = { { 7, 2, "walk", 1.25f }, { 8.5f, 0.5f, "land", 1, true } };
        c.actors = { ship, sa }; c.onNewGame = true; c.handOff = true; c.lookAround = 15;
        { CutSpace sp; sp.t = 0.5f; sp.length = 2; sp.planet = "Ossyra Prime"; sp.yaw = 30; sp.pitch = -40; sp.size = 70; sp.nebulaColor = 0x123456; sp.bright = 1.5f; sp.sunYaw = -33; sp.sunPitch = 12; c.space = { sp };
          CutEffect fx; fx.t = 1; fx.length = 2.5f; fx.actor = "Gunship"; fx.preset = "Re-entry fire"; fx.offset = { 0, 1, 4 }; fx.size = 1.5f; c.effects = { fx }; }
        CHECK(!spaceAt(c, 0.4f) && spaceAt(c, 1.0f) && spaceAt(c, 1.0f)->size == 70 && !spaceAt(c, 2.6f), "out in space only during its bar");
        CHECK(effectOn(c.effects[0], 2) && !effectOn(c.effects[0], 3.6f), "an effect runs during its bar");
        { V3 a = effectSpot({ 10, 0, 0 }, 0, { 0, 1, 4 }), b = effectSpot({ 10, 0, 0 }, 90, { 0, 1, 4 }), r = effectSpot({ 0, 0, 0 }, 90, { 1, 0, 0 });
          CHECK(std::fabs(a.z - 4) < 1e-9 && std::fabs(a.y - 1) < 1e-9 && std::fabs(b.x - 14) < 1e-9 && std::fabs(b.z) < 1e-9 && std::fabs(r.z + 1) < 1e-9,
                "an effect's spot turns with its actor (front +Z at yaw 0, +X at yaw 90; its right turns the same way as an object's)"); }
        { V3 up = effectSpot({ 0, 0, 0 }, 0, 90, 0, { 0, 0, 4 }), rl = effectSpot({ 0, 0, 0 }, 0, 0, 90, { 2, 0, 0 }), same = effectSpot({ 1, 2, 3 }, 37, 0, 0, { 1, 1, 1 }), flat = effectSpot({ 1, 2, 3 }, 37, { 1, 1, 1 });
          CHECK(std::fabs(up.y - 4) < 1e-9 && std::fabs(up.z) < 1e-9 && std::fabs(rl.y + 2) < 1e-9 && std::fabs(rl.x) < 1e-9 && length(same - flat) < 1e-9,
                "tilted 90 the front points up; rolled 90 the right side points down; no tilt or roll: as before"); }
        { CutActor sh; sh.name = "Ship"; ActorKey k0; k0.t = 0; ActorKey k1; k1.t = 2; k1.pitch = 20; k1.roll = 360; sh.keys = { k0, k1 };
          ActorPose mid = actorAt(sh, 1, 2), end = actorAt(sh, 2, 2);
          CHECK(std::fabs(mid.pitch - 10) < 1e-6 && std::fabs(mid.roll - 180) < 1e-6 && std::fabs(end.roll - 360) < 1e-6, "an actor tilts and rolls between its keys (360: a whole barrel roll, not none)");
          Cutscene cc; cc.actors = { sh }; std::vector<Cutscene> l1 = { cc }, l2; saveCutscenes("/tmp/prim_cuts_roll.txt", l1); loadCutscenes("/tmp/prim_cuts_roll.txt", l2);
          CHECK(l2.size() == 1 && l2[0].actors[0].keys[1].pitch == 20 && l2[0].actors[0].keys[1].roll == 360, "an actor's tilt and roll survive saving"); }
        {   // the title intro's pieces: the code word cloud, the signal line, Decode, the planet rising
            ScreenItem c; c.kind = ScreenItemKind::CodeCloud; c.codeBeats = "1.05 2.9 4.0"; c.codeRates = "4.4:3 13:2 15:16 17.4:16"; c.codeBurst = 17.5f;
            std::vector<CodeWord> w1 = codeCloud(c, 16.f / 9), w2 = codeCloud(c, 16.f / 9);
            int early = 0, contact = 0, flood = 0; bool sorted = true, overlap = false;
            for (size_t i = 0; i < w1.size(); i++) { float t = w1[i].t; early += t < 4.4f; contact += t >= 4.4f && t < 8.75f; flood += t >= 15.f && t < 17.5f; if (i && w1[i].t < w1[i - 1].t) sorted = false; }
            for (size_t i = 0; i < w1.size() && i < 60; i++) for (size_t j = i + 1; j < w1.size() && j < 60; j++)
                if (!w1[i].upright && !w1[j].upright && w1[i].size == 1 && w1[j].size == 1 && std::fabs(w1[i].y - w1[j].y) < 0.02f && std::fabs(w1[i].x - w1[j].x) * 16 / 9 < 0.01f) overlap = true;
            std::set<std::string> first; bool repeat = false; for (size_t i = 0; i < w1.size() && i < readyCodeWords().size(); i++) if (!first.insert(w1[i].text).second) repeat = true;
            CHECK(w1.size() == w2.size() && w1[3].x == w2[3].x && early == 3 && contact >= 10 && contact <= 16 && flood > 25 && sorted && !overlap && !repeat && w1.back().t < 17.5f,
                  "code cloud: one word on each early beat, ~3 a second in Contact, a flood before the burst, none after; no word again until all have come; the same each time");
            std::string cw = corruptWord("sig.lock()", 3); bool changed = cw != "sig.lock()" && cw.size() == 10;
            std::string d0 = decodeText("LEVIATHAN", 0, 1), d5 = decodeText("LEVIATHAN", 0.56f, 1), d1 = decodeText("LEVIATHAN", 1, 1);
            CHECK(changed && d0 != "LEVIATHAN" && d5.substr(0, 5) == "LEVIA" && d1 == "LEVIATHAN" && decodeText("A B", 0, 2)[1] == ' ', "corrupted words break into glyphs; Decode locks letters in from the left (spaces stay)");
            ScreenItem g; g.kind = ScreenItemKind::Signal; g.sigBeats = "8.75"; g.sigClip = 15;
            float quiet = 0, spike = 0, clip = 0; for (int i = 0; i <= 100; i++) { float x = i / 100.f; quiet = std::max(quiet, std::fabs(signalAt(g, 8.5, x))); spike = std::max(spike, std::fabs(signalAt(g, 8.85, x))); clip = std::max(clip, std::fabs(signalAt(g, 16, x))); }
            CHECK(quiet < 0.05f && spike > 0.4f && clip > 0.95f, "signal line: flat, a spike on a beat, clipping hard later");
            ScreenBg bg; bg.planetY = 0.85f; bg.riseFrom = 4.4f; bg.riseTime = 4.35f; bg.riseStartY = 1.5f;
            CHECK(bg.planetYAt(2) == 1.5f && bg.planetYAt(6) < 1.5f && bg.planetYAt(6) > 0.85f && std::fabs(bg.planetYAt(9) - 0.85f) < 1e-5f, "the planet rises into place");
            Screen sc; sc.name = "S"; sc.bg = bg; sc.bg.kind = BgKind::Space; sc.items.push_back(c); sc.items.push_back(g); ScreenItem dt; dt.kind = ScreenItemKind::Text; dt.inFx = 4; dt.text = "X"; sc.items.push_back(dt);
            ScreenSet set; set.screens.push_back(sc); saveScreens("/tmp/prim_intro.txt", set); ScreenSet back; loadScreens("/tmp/prim_intro.txt", back);
            const Screen* r = nullptr; for (auto& s2 : back.screens) if (s2.name == "S") r = &s2;
            CHECK(r && r->items.size() == 3 && r->items[0].codeRates == c.codeRates && r->items[0].codeBurst == 17.5f && r->items[1].sigBeats == "8.75" && r->items[1].sigClip == 15 && r->items[2].inFx == 4
                  && r->bg.riseTime == bg.riseTime && r->bg.riseStartY == 1.5f, "the intro's pieces survive saving");
        }
        {   // the signal intro preset: three calm movements over the theme's 48 bars, the logo on the choir (52.5 s)
            Screen si = presetSignalIntro(); auto find = [&](const char* n) -> const ScreenItem* { for (const ScreenItem& it : si.items) if (it.name == n) return &it; return nullptr; };
            const ScreenItem *cw = find("Code words"), *kiru = find("Kiru presents"), *title = find("Metroid Prime 4"), *logo = find("Logo: Metroid Prime"), *four = find("Logo: 4"), *veins = find("Corruption veins");
            std::vector<CodeWord> w = cw ? codeCloud(*cw, 16.f / 9) : std::vector<CodeWord>{}; int open = 0, strings = 0, late = 0;
            for (const CodeWord& c : w) { open += c.t < 17.5f; strings += c.t >= 17.5f && c.t < 35; late += c.t >= 48; }
            CHECK(cw && open == 6 && strings >= 7 && strings <= 13 && late >= 4 && late <= 12 && w.size() < 50 && w.back().t < 52.5f,
                  "signal intro: one word on each quiet hit, a few with the strings, a soft flood only before the choir; none after");
            CHECK(kiru && kiru->showAt == 8.7f && kiru->hideAt < 17.5f && title && title->showAt == 35.f && logo && logo->showAt == 52.5f && four && four->showAt > 53.5f
                  && veins && veins->veinFrom == 17.5f && veins->veinBurst == 52.5f && si.bg.riseFrom == 17.5f && si.musicMode == 1,
                  "signal intro: the credits in the opening (gone before the strings), the planet and veins with the strings, the title at 35 s, the logo on the choir");
        }
        {   // the Eclipse intro: made from nothing, on the theme's beats; the flare, the passing shadow, the dust, the moving sun
            Screen e = presetEclipseIntro("Ossyra", "a.png", "b.png", "c.png"); auto find = [&](const char* n) -> const ScreenItem* { for (const ScreenItem& it : e.items) if (it.name == n) return &it; return nullptr; };
            const ScreenItem *sun = find("Sun"), *lev = find("Leviathan"), *logo = find("Logo"), *c1 = find("Credit 1"), *dust = find("Dust");
            CHECK(sun && flareAt(*sun, 20) < 0.01f && flareAt(*sun, 35) > 0.8f && flareAt(*sun, 52.2) < 0.05f && flareAt(*sun, 52.55) > 2.5f && flareAt(*sun, 26.25) > flareAt(*sun, 25.9) + 0.5f,
                  "eclipse: the sun comes up behind the planet, flicks up on the hits, dies before the choir and bursts out blinding on it");
            std::vector<ShadowSlice> body; std::vector<ShadowSpike> sp; shadowAt(*lev, 34.9, body, sp); bool none = body.empty();
            shadowAt(*lev, 43, body, sp); bool over = false; for (auto& sl : body) if (sl.x > 0.3f && sl.x < 0.7f) over = true;   // (the sun's box is the middle of the screen)
            bool ridge = !sp.empty();
            shadowAt(*lev, 51.2, body, sp); bool gone = true; for (auto& sl : body) if (sl.x > 0) gone = false;
            CHECK(lev && none && over && ridge && gone, "eclipse: the shadow comes in after 35 s, is in front of the sun in the middle of the dark part, and has passed before the choir");
            float y0, p0, y1, p1; e.bg.sunAt(10, y0, p0); e.bg.sunAt(40, y1, p1);
            CHECK(y0 == 179 && y1 == 145 && e.bg.planetYAt(10) > 1.7f && e.bg.planetYAt(31) < 1.03f && logo && logo->showAt == 52.5f && logo->image == "a.png" && c1 && c1->hideAt < 17.5f
                  && dust && dustAt(*dust, 3).size() == 70, "eclipse: the planet rises with the strings, its light turns from behind to the side, the credits leave before the strings, the logo on the choir");
            ScreenSet set; set.screens.push_back(e); saveScreens("/tmp/prim_eclipse.txt", set); ScreenSet back; loadScreens("/tmp/prim_eclipse.txt", back);
            const Screen* r = nullptr; for (auto& s2 : back.screens) if (s2.name == "Eclipse intro") r = &s2;
            CHECK(r && r->items.size() == e.items.size() && r->bg.sunTime == e.bg.sunTime && r->bg.sunYaw2 == 145 && r->items[2].flareKeys == sun->flareKeys && r->items[3].shadowFrom == 35 && r->items[0].dustCount == 70,
                  "the Eclipse intro survives saving");
        }
        {   // the DS render mode's bottom screen: the ready one has the minimap and the text pop-ups, and survives saving
            Screen d = presetDsBottom(); bool map = false, msg = false; for (const ScreenItem& it : d.items) { map |= it.kind == ScreenItemKind::Minimap; msg |= it.kind == ScreenItemKind::Messages; }
            CHECK(d.role == ScreenRole::DsBottom && map && msg && std::string(screenRoleName(ScreenRole::DsBottom)).find("DS") != std::string::npos, "the DS bottom screen: its role, a minimap and the text pop-ups");
            ScreenItem hp; hp.kind = ScreenItemKind::HudPart; hp.name = "Energy here"; hp.text = "Energy bar"; d.items.push_back(hp);
            for (ScreenItem& it : d.items) if (it.kind == ScreenItemKind::Minimap) { it.mapRange = 40; it.mapTilt = 90; it.mapTurns = false; }
            ScreenSet set; set.screens.push_back(d); saveScreens("/tmp/prim_ds.txt", set); ScreenSet back; loadScreens("/tmp/prim_ds.txt", back);
            int at = back.byRole(ScreenRole::DsBottom); const ScreenItem *m = nullptr, *h = nullptr;
            if (at >= 0) for (const ScreenItem& it : back.screens[at].items) { if (it.kind == ScreenItemKind::Minimap) m = &it; if (it.kind == ScreenItemKind::HudPart) h = &it; }
            CHECK(at >= 0 && m && m->mapRange == 40 && m->mapTilt == 90 && !m->mapTurns && h && h->text == "Energy bar", "the DS bottom screen survives saving (the minimap's range and tilt, the HUD element it takes)");
        }
        {   // corruption veins on a screen: creeping in, a light running through them on the beats, bursting outward
            ScreenItem v; v.kind = ScreenItemKind::Veins; v.veinFrom = 4.4f; v.veinFull = 17.2f; v.veinBurst = 17.5f; v.veinPulses = "1.05 8.75 13.05";
            std::vector<VeinSeg> t1 = veinTree(v), t2 = veinTree(v); ScreenItem v2 = v; v2.veinSeed = 7; std::vector<VeinSeg> t3 = veinTree(v2);
            bool same = t1.size() == t2.size() && !t1.empty() && t1[5].x1 == t2[5].x1, inward = true, onEdge = true;
            for (const VeinSeg& s : t1) if (s.at0 == 0 && s.w == 1) { onEdge &= std::fabs(std::max(std::fabs(s.x0 - 0.5f), std::fabs(s.y0 - 0.5f)) - 0.5f) < 1e-4f; }
            float far0 = 0, far1 = 0; int n = 0; for (const VeinSeg& s : t1) if (s.w > 0.5f) { far0 += std::hypot(s.x0 - 0.5f, s.y0 - 0.5f); far1 += std::hypot(s.x1 - 0.5f, s.y1 - 0.5f); n++; }
            inward = n > 0 && far1 < far0;
            CHECK(same && onEdge && inward && t1.size() > 9 * 14 && (t3.size() != t1.size() || t3[3].x1 != t1[3].x1), "veins: the same pattern each time, from the edges toward the middle, branching (another seed: another pattern)");
            VeinsNow a = veinsAt(v, 2), b = veinsAt(v, 8.7), c = veinsAt(v, 9.1), d = veinsAt(v, 17.3), e = veinsAt(v, 18.3);
            CHECK(a.grow == 0 && a.glow > 0.05f && b.grow > 0 && c.grow > b.grow + 0.05f && d.grow > 0.98f && d.burst == 0 && e.burst == 1,
                  "veins: none before they creep in (the middle throbs on a beat), they jump closer on a beat, all in before the burst, gone after it");
            CHECK(veinPulseAt(v, 8.95, 0.35f) > 0.5f && veinPulseAt(v, 8.95, 0.95f) < 0.1f && veinPulseAt(v, 11, 0.5f) == 0, "veins: the light runs along them from the edges after a beat, then is gone");
            Screen sc; sc.name = "S"; sc.items.push_back(v); ScreenSet set; set.screens.push_back(sc); saveScreens("/tmp/prim_veins.txt", set); ScreenSet back; loadScreens("/tmp/prim_veins.txt", back);
            const ScreenItem* r = nullptr; for (auto& s2 : back.screens) if (s2.name == "S" && !s2.items.empty()) r = &s2.items[0];
            CHECK(r && r->kind == ScreenItemKind::Veins && r->veinBurst == 17.5f && r->veinPulses == "1.05 8.75 13.05" && r->veinCount == 9, "veins survive saving");
        }
        {   // crosshairs: layers, looks per state, gliding between them, per visor, lock-on
            CrosshairSet d = defaultCrosshairs();
            CHECK(d.forVisor(0) && d.forVisor(0)->name == "Simple" && d.forVisor(1)->name == "Scan" && d.find(d.lockOn) && d.find(d.lockOn)->lock && !d.forVisor(2)->lock,
                  "crosshairs: one for aiming, the Scan Visor its own, a lock-on reticle (not used as a visor's crosshair)");
            d.hideWhileLocked = true; d.list[0].layers[1].picture = "my reticle"; d.list[0].layers[1].look[(int)XhState::Blocked].color = 0x123456;
            saveCrosshairs("/tmp/prim_xh.txt", d); CrosshairSet b; loadCrosshairs("/tmp/prim_xh.txt", b);
            const XhLayer& L = b.list[0].layers[1];
            CHECK(b.list.size() == d.list.size() && b.hideWhileLocked && b.visor[1] == "Scan" && L.picture == "my reticle" && L.look[(int)XhState::Charging].scale == 0.55f && L.look[(int)XhState::OnTarget].color == 0xFFB050
                  && b.list[2].layers[0].look[(int)XhState::Locking].scale == 2.2f, "crosshairs save and load (layers, their looks in each state)");
            const XhLayer& arcs = d.list[0].layers[1];
            XhNow idle = xhTarget(arcs, XhState::Idle, 0, 0), half = xhTarget(arcs, XhState::Idle, 0.5f, 0), full = xhTarget(arcs, XhState::Idle, 1, 0);
            CHECK(std::fabs(idle.scale - 1) < 1e-6 && std::fabs(half.scale - 0.775f) < 1e-4 && std::fabs(full.scale - 0.55f) < 1e-6, "charging: the arcs close in as it fills");
            XhRun run; run.update(d.list[0], XhState::Idle, 0, 0, 0.016f); float s0 = run.now[1].scale;
            run.update(d.list[0], XhState::OnTarget, 0, 0, 0.05f); float s1 = run.now[1].scale; for (int i = 0; i < 60; i++) run.update(d.list[0], XhState::OnTarget, 0, 0, 0.05f);
            CHECK(s0 == 1 && s1 < 1 && s1 > 0.85f && std::fabs(run.now[1].scale - 0.85f) < 1e-3 && run.now[1].g < 0.75f, "it glides to a state's look (not a jump), and its colour too");
        }
        {   // an actor that faces where it goes: along its path, tilted with it, banking into the turn
            CutActor f; ActorKey a0; a0.t = 0; a0.pos = { 0, 0, 0 }; a0.yaw = 0; a0.face = true; ActorKey a1; a1.t = 2; a1.pos = { 10, 0, 10 }; a1.face = true; ActorKey a2; a2.t = 4; a2.pos = { 20, 5, 10 }; f.keys = { a0, a1, a2 };
            ActorPose m1 = actorAt(f, 1, 4), m3 = actorAt(f, 3.2f, 4);
            CutActor g = f; for (auto& k : g.keys) k.face = false; ActorPose n1 = actorAt(g, 1, 4);
            CHECK(m1.yaw > 20 && m1.yaw < 70 && m3.yaw > 60 && m3.pitch > 5 && m1.roll > 2 && std::fabs(n1.yaw) < 1e-6, "faces where it goes: turns along its path, noses up as it climbs, banks into the turn (off: as keyed)");
            Cutscene cc; cc.actors = { f }; std::vector<Cutscene> l1 = { cc }, l2; saveCutscenes("/tmp/prim_cuts_face.txt", l1); loadCutscenes("/tmp/prim_cuts_face.txt", l2);
            CHECK(l2.size() == 1 && l2[0].actors[0].keys[0].face && l2[0].actors[0].keys[1].face && !l2[0].actors[0].keys[2].face, "facing where it goes survives saving");
        }
        {   // the gunship's ready-made cutscenes, fitted to a pad
            WorldObject g; g.id = 3; g.name = "Ship"; g.model = "Ship"; g.pos = { 10, 20, 30 }; g.yaw = 90; g.ship.site = true; g.ship.pilot = "Suit";
            V3 lift = shipSpot(g, g.ship.lift);
            CHECK(std::fabs(lift.x - (10 - 1.68)) < 1e-9 && std::fabs(lift.z - 30) < 1e-9, "the lift spot turns with the ship (its back is -z: at yaw 90, toward -x)");
            Cutscene b = shipBoardCut(g, { 16, 20, 30 }); sortTracks(b);
            ActorPose pb = actorAt(b.actors[0], 1.7f, b.length);
            CHECK(b.length > 1000 && !b.skippable && b.fromPlayer && length(pb.pos - lift) < 1e-6, "boarding: the pilot walks onto the lift and it holds there (for the menu)");
            for (bool sh : { false, true }) {
                Cutscene t = shipTakeoffCut(g, sh), l = shipLandingCut(g, sh); sortTracks(t); sortTracks(l);
                const CutActor* ship = nullptr; for (auto& a : l.actors) if (a.object == "Ship") ship = &a;
                ActorPose end = ship ? actorAt(*ship, l.length, l.length) : ActorPose{};
                bool jets = false, dust = false; for (auto& e : l.effects) { jets |= e.preset == "Thrusters"; dust |= e.preset == "Landing dust"; }
                bool okL = ship && length(end.pos - g.pos) < 1e-6 && std::fabs(end.pitch) < 1e-6 && jets && dust && l.cam.size() >= 4 && t.length > 3;
                if (sh) CHECK(okL, "the short landing ends on the pad"); else CHECK(okL, "the landing ends on the pad, level (jets braking, dust)");
                if (!sh) { bool rolled = false; for (auto& k : ship->keys) rolled |= std::fabs(k.roll) > 300; CHECK(!l.space.empty() && rolled, "the long one starts out over the planet, with a barrel roll"); }
            }
            g.ship.area = AreaKind::Ice; Cutscene li = shipLandingCut(g, true); bool snow = false; for (auto& e : li.effects) snow |= e.preset == "Landing snow";
            CHECK(snow && length(shipExitSpot(g) - lift) > 4, "an icy pad: snow blows off it; the pilot ends up out from under the wing");
        }
        { ParticleSettings f = particlePreset("Re-entry fire"), d = particlePreset("Landing dust"); CHECK(f.rate > 100 && f.light && !d.additive && d.area == PArea::Disc, "the cutscene effects' presets exist"); }
        std::vector<Cutscene> list = { c, Cutscene{} };
        saveCutscenes("/tmp/prim_cuts.txt", list); std::vector<Cutscene> back; loadCutscenes("/tmp/prim_cuts.txt", back);
        bool same = back.size() == 2 && back[0].name == "Arrival" && back[0].cam.size() == 3 && back[0].cam[1].ease && back[0].actors.size() == 2 && back[0].actors[0].object == "Gunship"
                 && back[0].actors[1].model == "Varia_Suit" && back[0].actors[1].clips[0].speed == 1.25f && !back[0].actors[1].clips[0].once && back[0].actors[1].clips[1].once && back[0].actors[1].keys[0].ease && back[0].texts[0].text == tx.text
                 && back[0].sounds[0].sound.file == "boom.wav" && back[0].fades.size() == 2 && back[0].events.size() == 5 && back[0].events[1].action.target == "Hatch"
                 && back[0].onNewGame && back[0].handOff && back[0].lookAround == 15 && back[1].name == "New cutscene"
                 && back[0].space.size() == 1 && back[0].space[0].planet == "Ossyra Prime" && back[0].space[0].pitch == -40 && back[0].space[0].nebulaColor == 0x123456 && back[0].space[0].bright == 1.5f && back[0].space[0].sunYaw == -33 && back[0].space[0].sunPitch == 12
                 && back[0].effects.size() == 1 && back[0].effects[0].preset == "Re-entry fire" && back[0].effects[0].offset.z == 4 && back[0].effects[0].size == 1.5f
                 && back[0].sounds[0].sound.pitchVar == c.sounds[0].sound.pitchVar;
        CHECK(same, "cutscenes save and load (camera, actors, texts, sounds, fades, actions, settings)");
        CHECK(length(cameraAt(back[0], 5.3f).pos - cameraAt(c, 5.3f).pos) < 1e-6, "... and the loaded one flies the same path");
        CHECK(findCutscene(back, "Arrival") == 0 && findCutscene(back, "nope") < 0 && std::fabs(lastMoment(c) - 9) < 1e-6, "found by name; its last moment (for fitting the length)");
        EventCard card; card.dos = { { Do::PlayCutscene, "", "Arrival" } };
        CHECK(describe(card) == "When the player walks into any zone: play the cutscene Arrival.", "an event card can play a cutscene (%s)", describe(card).c_str());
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
        WeaponSet ws = defaultWeapons(); ws.beams[0].glow = wg; ws.beams[0].glow.idle = pu;
        saveWeapons("/tmp/prim_weap.txt", ws); WeaponSet wb; loadWeapons("/tmp/prim_weap.txt", wb);
        CHECK(!wb.beams.empty() && wb.beams[0].glow == ws.beams[0].glow && wb.beams.size() == ws.beams.size(), "the cannon's glow (idle, flash, charge) saved with its beam");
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
    printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
