// app_perfcheck.cpp : part of App (app.h). --perfcheck <folder> : does the fast way of drawing blocks (facing.h) give the same picture as the
// plain way, and what does it save? Each view is drawn plain, fast, and plain again (the last tells how much two plain runs differ by themselves).
// Compared: the picture, the depth (its exact bits) and the mirror's view. Built-in blocks and generated land only.
#include "app.h"

int App::RunPerfCheck() {
    noFades = true; plainView = true; ImGui::GetIO().IniFilename = nullptr; int bad = 0; const bool pc = !std::getenv("GITHUB_ACTIONS");   // (a PC with a graphics card: many frames, so its times mean something. The build machine has none)
    Log("perf check, " + std::to_string(cw) + "x" + std::to_string(ch) + ", build " + PRIM_BUILD);
    settings = Settings{}; settings.reflectWater = false; settings.renderDistance = 8; settings.verticalDistance = 3; settings.distantDetail = 2; settings.blockPreview = false; settings.eyeAdapt = false; settings.hideHidden = false; settings.showFps = true; cloudTime = 37;
    OpenProject(Projects::create(shotDir, "Perf Check"));

    struct View { std::string name; V3 eye; double yaw, pitch; float hour; std::string weather, env; bool mirror; };   // mirror: a mirror must be in it, or the check looks at nothing
    struct Shot { std::vector<uint8_t> px, depth, mir, hdr; double tri = 0, mirTri = 0, draws = 0; bool mirrored = false; std::vector<PerfRec> rec; };
    auto copyOut = [&](ID3D11Texture2D* t, std::vector<uint8_t>& out) {
        out.clear(); if (!t) return; D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); const UINT bpp = d.Format == DXGI_FORMAT_R16G16B16A16_FLOAT ? 8 : 4;
        d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0;
        ComPtr<ID3D11Texture2D> st; HR(dev->CreateTexture2D(&d, nullptr, &st)); ctx->CopyResource(st.Get(), t); D3D11_MAPPED_SUBRESOURCE m; HR(ctx->Map(st.Get(), 0, D3D11_MAP_READ, 0, &m));
        out.resize((size_t)d.Width * d.Height * bpp); for (UINT y = 0; y < d.Height; y++) memcpy(&out[(size_t)y * d.Width * bpp], (const uint8_t*)m.pData + (size_t)y * m.RowPitch, (size_t)d.Width * bpp); ctx->Unmap(st.Get(), 0);
    };
    auto settle = [&]() {
        I3 pc = chunkOf(ifloor(player.feet.x), ifloor(player.feet.y), ifloor(player.feet.z)); int f = 0;
        for (; f < 20000; f++) { size_t before = world->loadedCount(); world->stream(pc, settings.renderDistance, settings.verticalDistance, 64); ScheduleMeshing(pc); CollectMeshes();
            if (f > 4 && world->loadedCount() == before && world->dirty.empty() && workers->pending() == 0 && meshWait.empty()) break; Sleep(1); }
        const bool keep = loadingOn; loadingOn = true; for (int i = 0; i < 20000; i++) { UpdateLod(); if (LodIdle() && i > 3) break; Sleep(1); } loadingOn = keep; lodSelForce = true;
    };
    struct Way { const char* name; bool sorted, sides, half, list; };   // the plain way, then one theory more each time. "order": what A sends, in its order, and then also all it leaves out: the same as A to the last pixel, or A leaves out too much. (Plain against order: every triangle in both, only their order differs - where two sides lie at the very same depth, the one drawn last shows)
    static const Way ways[] = { { "plain", false, false, false, false }, { "order", true, false, false, false }, { "A", true, true, false, false }, { "A+B", true, true, true, false }, { "A+B+C", true, true, true, true }, { "plain2", false, false, false, false } }; enum { PLAIN, ORDER, WA, WB, WC, AGAIN, WAYS };
    auto rebuild = [&](const Way& w) {   // every mesh again, this way
        setFaceSorting(w.sorted); shortIndex = w.half; latestSeq.clear(); for (auto& kv : world->chunks) world->dirty.insert(kv.first);
        for (auto& kv : gpu) InstFree(kv.second.inst); gpu.clear(); LodClear(); lodK = -1; settle();
    };
    auto indexMB = [&]() { double b = 0; auto add = [&](ID3D11Buffer* p) { if (p) { D3D11_BUFFER_DESC d; p->GetDesc(&d); b += d.ByteWidth; } }; for (auto& kv : gpu) { add(kv.second.ibO.Get()); add(kv.second.ibC.Get()); } for (auto& g : lodGroups) for (auto& kv : g) add(kv.second.ib.Get()); return b / 1048576; };
    auto stand = [&](const View& v) {
        player.feet = { v.eye.x, v.eye.y - player.eyeH, v.eye.z }; player.yaw = v.yaw; player.pitch = v.pitch; player.vel = { 0, 0, 0 }; player.flying = true;
        settings.timeOfDay = v.hour; info.environment = v.env; envState.update(0, player.eye(), info.environment, info.zones, true); UpdateLook(0, true);
        int wi = findWeather(v.weather); weather.set(wi < 0 ? 1 : wi, true); weather.autoChange = false; weather.wetness = weather.now.rain > 0.1f ? 1.f : 0.f; weather.puddles = weather.now.rain > 0.5f ? 0.6f : 0.f; weather.snowCover = 0; weather.flash = 0; weather.boltAge = 99;
        settle();
    };
    auto shoot = [&](const View& v) {
        stand(v); Shot s; frameNo = 640; giHistOk = reflHistOk = primeOk = false; hizHave = false; floorAge = 1e9f; gpuT.ms.clear(); const int N = pc ? 24 : 8, from = pc ? 12 : 3;   // (only the pictures and the counts: the times come from clockIt)
         int counted = 0;
        for (int k = 0; k < 3; k++) hizMeta[k].live = false;
        for (int c = 0; c < 4; c++) cascValid[c] = false;
        for (int f = 0; f < N; f++) {
            triMirror = 0; viewDraws = 0; perfRec.clear(); CpuBegin(); GpuBegin(); RenderWorld(backRTV.Get()); GpuEnd(); CpuEnd(); s.mirrored = lastMirror.valid;
            if (f >= from) { s.tri += (double)triViewShown; s.mirTri += (double)triMirror; s.draws += (double)viewDraws; counted++; }
            if (f + 1 < N) { swap->Present(0, 0); retired.clear(); }
        }
        s.tri /= counted; s.mirTri /= counted; s.draws /= counted;
        ComPtr<ID3D11Texture2D> bb; HR(swap->GetBuffer(0, IID_PPV_ARGS(&bb))); copyOut(bb.Get(), s.px); copyOut(depthTex.Get(), s.depth); copyOut(hdrTex.Get(), s.hdr); if (s.mirrored) copyOut(mirTex.Get(), s.mir);
        s.rec = perfRec; swap->Present(0, 0); retired.clear(); return s;
    };
    auto differ = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, size_t bpp, int& worst) {   // how many pixels are not exactly the same
        worst = 0; if (a.size() != b.size()) { worst = 255; return (long long)std::max(a.size(), b.size()) / (long long)bpp; }
        long long n = 0; for (size_t i = 0; i < a.size(); i += bpp) if (memcmp(&a[i], &b[i], bpp)) { n++; for (size_t k = 0; k < bpp; k++) worst = std::max(worst, std::abs((int)a[i + k] - (int)b[i + k])); } return n;
    };
    double tri[WAYS] = {}, mirTri[WAYS] = {}, draws[WAYS] = {}; int all = 0;
    auto run = [&](const std::string& where, const std::vector<View>& views) {
        std::vector<std::vector<Shot>> got(WAYS); std::string mem;
        for (int k = 0; k < WAYS; k++) {
            player.feet = { views[0].eye.x, views[0].eye.y - player.eyeH, views[0].eye.z }; facingOn = ways[k].sorted; facingRest = k == ORDER; oneList = ways[k].list;
            rebuild(ways[k]);   // (every way from nothing: far copies end up a little different depending on where the camera was before)
            for (const View& v : views) got[k].push_back(shoot(v)); char b[64]; snprintf(b, sizeof b, "%s%s %.1f", k ? ", " : "", ways[k].name, indexMB()); mem += b;
        }
        Log("perf " + where + ": index lists (MB): " + mem);
        for (size_t i = 0; i < views.size(); i++) {
            struct D { long long px, z, mir; int by; }; auto cmp = [&](int p, int q) { const Shot &a = got[p][i], &b = got[q][i]; int w, w2; D d; d.px = differ(a.px, b.px, 4, d.by); d.z = differ(a.depth, b.depth, 4, w); d.mir = differ(a.mir, b.mir, 8, w2); return d; };
            const D self = cmp(PLAIN, AGAIN), ord = cmp(PLAIN, ORDER), wa = cmp(ORDER, WA), wb = cmp(WA, WB), wc = cmp(WB, WC); const Shot& a = got[PLAIN][i];
            const bool wrong = ord.z > self.z || ord.px > (long long)a.px.size() / 4 / 50 || wa.z > self.z || wa.px > self.px || wa.mir > self.mir || wb.z > self.z || wb.px > self.px || wb.mir > self.mir || wc.z > self.z || wc.px > self.px || wc.mir > self.mir || (views[i].mirror && !a.mirrored); bad += wrong; all++;
            char l[700]; auto t = [&](const D& d) { char b[90]; snprintf(b, sizeof b, "%lld (by %d) / %lld / %lld", d.px, d.by, d.z, d.mir); return std::string(b); };
            snprintf(l, sizeof l, "perf %-32s %s%s | pixels that differ (picture / depth / mirror): plain twice %s; plain - order %s; order - A %s; A - B %s; B - C %s", (where + ", " + views[i].name).c_str(), wrong ? "DIFFERENT" : "same", a.mirrored ? "" : " (no mirror)", t(self).c_str(), t(ord).c_str(), t(wa).c_str(), t(wb).c_str(), t(wc).c_str()); Log(l);
            std::string s = "    "; for (int k = 0; k < WAYS; k++) { const Shot& q = got[k][i]; snprintf(l, sizeof l, " [%s: %.0f + mirror %.0f triangles, %.0f draws]", ways[k].name, q.tri, q.mirTri, q.draws); s += l;
                tri[k] += q.tri; mirTri[k] += q.mirTri; draws[k] += q.draws; } Log(s);
        }
    };

    // the times: the same meshes, the ways taking turns every few frames (so a card that wakes up, warms up or slows down treats them alike);
    // the middle one of many frames, and how far the turns lie apart. Hidden things left out, as in the game
    auto clockIt = [&](const std::string& where, const std::vector<View>& views) {
        struct Mode { const char* name; bool sides, list; }; static const Mode modes[3] = { { "before", false, false }, { "A+B", true, false }, { "A+B+C", true, true } };
        const int rounds = pc ? 8 : 1, frames = pc ? 60 : 6, skip = pc ? 12 : 2, warm = pc ? 300 : 2; const bool keepHide = settings.hideHidden; settings.hideHidden = true; perfSplit = true;
        auto mid = [](std::vector<double> v) { if (v.empty()) return 0.0; std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
        double sum[3][4] = {};
        for (const View& v : views) {
            stand(v); hizHave = false; auto frame = [&]() { viewDraws = 0; perfRec.clear(); CpuBegin(); GpuBegin(); RenderWorld(backRTV.Get()); GpuEnd(); CpuEnd(); swap->Present(0, 0); retired.clear(); };
            for (int f = 0; f < warm; f++) frame();
            std::map<std::string, std::vector<double>> g[3], c[3]; std::vector<double> turn[3]; double tri[3] = {}, dr[3] = {};
            for (int r = 0; r < rounds; r++) for (int q = 0; q < 3; q++) {
                const int k = (q + r) % 3; facingOn = modes[k].sides; oneList = modes[k].list; facingRest = false; std::vector<double> here;
                for (int f = 0; f < frames; f++) {
                    if (f == skip) perfGpu.clear();   // (the card's times come a few frames late: the first ones still belong to the turn before)
                    frame(); if (f < skip) continue; double all = 0; for (auto& kv : cpuT.acc) { c[k][kv.first].push_back(kv.second); all += kv.second; } c[k]["whole frame"].push_back(all); tri[k] = (double)triViewShown; dr[k] = (double)viewDraws;
                }
                for (auto& m : perfGpu) { double b = 0; for (auto& kv : m) { g[k][kv.first].push_back(kv.second); if (kv.first.rfind("blocks", 0) == 0) b += kv.second; } here.push_back(b); g[k]["all blocks"].push_back(b); }
                turn[k].push_back(mid(here));
            }
            for (int k = 0; k < 3; k++) {
                double cb = 0; for (auto& kv : c[k]) if (kv.first.rfind("blocks", 0) == 0) cb += mid(kv.second); const double b = mid(g[k]["all blocks"]), w = mid(g[k]["whole frame"]), mi = mid(g[k]["mirror view"]);
                sum[k][0] += b; sum[k][1] += mi; sum[k][2] += w; sum[k][3] += cb; auto mm = std::minmax_element(turn[k].begin(), turn[k].end());
                char l[600]; snprintf(l, sizeof l, "clock %-36s %-7s %7.0f triangles %5.0f draws | card: blocks %.3f ms (turns %.3f .. %.3f): solid depth %.3f, small %.3f, leaf depth %.3f, solid light %.3f, leaf light %.3f; mirror %.3f; whole frame %.3f | processor: blocks %.3f, whole frame %.3f", (where + ", " + v.name).c_str(), modes[k].name, tri[k], dr[k], b, *mm.first, *mm.second,
                    mid(g[k]["blocks 1: solid depth"]), mid(g[k]["blocks 2: depth made small"]), mid(g[k]["blocks 3: leaf depth"]), mid(g[k]["blocks 4: solid light"]), mid(g[k]["blocks 5: leaf light"]), mi, w, cb, mid(c[k]["whole frame"])); Log(l);
            }
            for (int side = 0; side < 2; side++) {   // where the rest goes
                std::vector<std::pair<double, std::string>> t; for (auto& kv : side ? c[2] : g[2]) if (kv.first != "whole frame" && kv.first != "all blocks") t.push_back({ mid(kv.second), kv.first }); std::sort(t.rbegin(), t.rend());
                std::string s = side ? "      processor:" : "      card:"; for (size_t i = 0; i < t.size() && i < 14; i++) { char b[120]; snprintf(b, sizeof b, " %s %.2f;", t[i].second.c_str(), t[i].first); s += b; } Log(s);
            }
        }
        for (int k = 0; k < 3; k++) { char l[300]; const double n = (double)views.size(); snprintf(l, sizeof l, "clock total %-8s %-7s card: blocks %.3f ms, mirror %.3f, whole frame %.3f | processor: blocks %.3f", where.c_str(), modes[k].name, sum[k][0] / n, sum[k][1] / n, sum[k][2] / n, sum[k][3] / n); Log(l); }
        settings.hideHidden = keepHide; perfSplit = false; facingOn = oneList = true;
    };
    // do the sides A leaves out show anything after all? Off and on in turn, the same meshes: "off - off" is how much two such runs differ anyway
    auto leftOut = [&](const View& v) {
        facingOn = true; oneList = false; std::vector<Shot> s; for (int k = 0; k < (pc ? 6 : 3); k++) { facingRest = k % 2; s.push_back(shoot(v)); } facingRest = false; oneList = true;
        std::string t = "left out, " + v.name + " (picture / light before the screen effects / depth):"; int w;
        for (size_t i = 0; i < s.size(); i++) for (size_t j = i + 1; j < s.size(); j++) { char b[140]; snprintf(b, sizeof b, " %s-%s %lld/%lld/%lld;", i % 2 ? "on" : "off", j % 2 ? "on" : "off", differ(s[i].px, s[j].px, 4, w), differ(s[i].hdr, s[j].hdr, 8, w), differ(s[i].depth, s[j].depth, 4, w)); t += b; } Log(t);
        int said = 0; for (size_t i = 0; i + 8 <= s[0].hdr.size() && said < 12; i += 8) if (memcmp(&s[0].hdr[i], &s[1].hdr[i], 8)) { said++; uint16_t a[4], b[4]; memcpy(a, &s[0].hdr[i], 8); memcpy(b, &s[1].hdr[i], 8); float z = 0; memcpy(&z, &s[0].depth[i / 2], 4);
            char l[260]; snprintf(l, sizeof l, "      at %d, %d: %04x %04x %04x %04x / %04x %04x %04x %04x, depth %.7f", (int)(i / 8 % (size_t)rw), (int)(i / 8 / (size_t)rw), a[0], a[1], a[2], a[3], b[0], b[1], b[2], b[3], z); Log(l); }
    };

    {   // the demo place: floors that mirror, a mirror, water, puddles, lamps
        CreateWorld("Perf demo", 0); Capture(false); if (BlockId mt = reg.find("metal"); mt && !reg.find("mirror")) { BlockDef d = reg.get(mt); d.name = "mirror"; d.mirror = true; reg.add(d); }   // (the demo stands one up if there is such a block)
        buildDemo(*world, reg); std::vector<View> v;
        for (const DemoShot& d : demoShots()) for (const char* n : { "house_noon", "reflections_metal_floor", "mirror", "water_pond_waterfall", "rain_night_puddles", "night_lamps" }) if (d.name == n) {
            V3 l = d.target - d.eye; v.push_back({ d.name, d.eye, std::atan2(l.x, l.z), std::atan2(l.y, std::sqrt(l.x * l.x + l.z * l.z)), d.hour, d.weather, d.env, std::string(n) == "reflections_metal_floor" || std::string(n) == "mirror" }); }
        run("demo", v); rebuild(ways[WC]); clockIt("demo", { v[0], v.back() });
    }
    {   // hills and a big forest (leaves!), a lake in it: from the ground, from the tree tops, from high above, in a storm
        TerrainSettings t = terrainPreset("Overgrown"); t.seed = 21; t.base = 2; t.hills = 7; t.mountains = 20; t.liquidLevel = 0;
        CreateGeneratedWorld("Perf forest", t); Capture(false); const TerrainGen tg(t, reg); I3 at{ 8, 0, 8 };
        for (int k = 0; k < 4000; k++) { int x = (k * 37) % 400 - 200, z = (k * 91) % 400 - 200; if (tg.groundHeight(x, z) > 1 && tg.groundHeight(x, z) < 4 && (tg.groundHeight(x + 14, z) < -2 || tg.groundHeight(x, z + 14) < -2)) { at = { x, 0, z }; break; } }   // (on a shore)
        const int gy = std::max(1, tg.surfaceY(at.x, at.z)); player.feet = { at.x + 0.5, gy + 2.0, at.z + 0.5 }; settle();
        ForestSettings f = builtinForests()[0]; f.radius = 14; size_t blocks = 0;
        for (int z = -112; z <= 112; z += 24) for (int x = -112; x <= 112; x += 24) { const int X = at.x + x, Z = at.z + z; auto e = forestEdits(*world, f, planForest(*world, f, { X, tg.surfaceY(X, Z), Z }, 7u + (uint32_t)(x * 31 + z))); for (auto& q : e) world->set(q.x, q.y, q.z, q.after); blocks += e.size(); }
        for (int y = 1; y < 8; y++) for (int x = -1; x <= 1; x++) for (int z = -1; z <= 1; z++) world->set(at.x + x, gy + y, at.z + z, AIR);
        Log("perf forest: " + std::to_string(blocks) + " blocks of trees, start " + std::to_string(at.x) + " " + std::to_string(gy) + " " + std::to_string(at.z));
        std::vector<View> v; const V3 low{ at.x + 0.5, gy + 2.7, at.z + 0.5 }, tops{ at.x + 0.5, gy + 14.0, at.z + 0.5 }, high{ at.x + 0.5, gy + 45.0, at.z + 0.5 };
        for (int k = 0; k < 3; k++) v.push_back({ "ground " + std::to_string(k * 90), low, k * 1.5708 + 0.3, -0.05, 14, "clear", "temperate", false });
        v.push_back({ "tree tops", tops, 0.9, -0.25, 10, "clear", "temperate", false }); v.push_back({ "from above", high, 2.4, -0.6, 16, "clear", "temperate", false });
        v.push_back({ "storm, leaves blowing", low, 1.2, 0.15, 13, "intense_storm", "temperate", false });
        run("forest", v); rebuild(ways[WC]); leftOut(v.back()); leftOut(v[1]);
        if (pc) {   // the times: as far as a big game world, the forest all the way
            settings.renderDistance = 16; settings.verticalDistance = 5; player.feet = { at.x + 0.5, gy + 2.0, at.z + 0.5 }; settle(); size_t more = 0;
            for (int z = -240; z <= 240; z += 24) for (int x = -240; x <= 240; x += 24) { if (std::abs(x) <= 124 && std::abs(z) <= 124) continue; const int X = at.x + x, Z = at.z + z; auto e = forestEdits(*world, f, planForest(*world, f, { X, tg.surfaceY(X, Z), Z }, 7u + (uint32_t)(x * 31 + z))); for (auto& q : e) world->set(q.x, q.y, q.z, q.after); more += e.size(); }
            settle(); Log("perf forest, render distance 16: " + std::to_string(more) + " more blocks of trees, " + std::to_string(gpu.size()) + " chunks with something in them");
        }
        clockIt("forest", { v[1], v[3], v[4], v[5] });
    }
    Log("perf check: " + std::to_string(all - bad) + " of " + std::to_string(all) + " views the same. The average view (times: see clock total):");
    for (int k = 0; k < WAYS; k++) { char l[400]; snprintf(l, sizeof l, "perf total %-7s %.0f triangles (%.1f %% fewer), mirror %.0f (%.1f %% fewer), %.0f draws", ways[k].name, tri[k] / all, 100 - 100 * tri[k] / std::max(1.0, tri[0]), mirTri[k] / all, 100 - 100 * mirTri[k] / std::max(1.0, mirTri[0]), draws[k] / all); Log(l); }
    facingOn = true; shortIndex = oneList = true; setFaceSorting(true); return bad ? 1 : 0;
}
