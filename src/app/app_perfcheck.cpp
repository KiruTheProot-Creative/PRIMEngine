// app_perfcheck.cpp : part of App (app.h). --perfcheck <folder> : does the fast way of drawing blocks (facing.h) give the same picture as the
// plain way, and what does it save? Each view is drawn plain, fast, and plain again (the last tells how much two plain runs differ by themselves).
// Compared: the picture, the depth (its exact bits) and the mirror's view. Built-in blocks and generated land only.
#include "app.h"

int App::RunPerfCheck() {
    noFades = true; plainView = true; ImGui::GetIO().IniFilename = nullptr; int bad = 0;
    Log("perf check, " + std::to_string(cw) + "x" + std::to_string(ch) + ", build " + PRIM_BUILD);
    settings = Settings{}; settings.renderDistance = 8; settings.verticalDistance = 3; settings.distantDetail = 2; settings.blockPreview = false; settings.eyeAdapt = false; settings.showFps = true; cloudTime = 37;
    OpenProject(Projects::create(ProjectsRoot(), "Perf Check"));

    struct View { std::string name; V3 eye; double yaw, pitch; float hour; std::string weather, env; bool mirror; };   // mirror: a mirror must be in it, or the check looks at nothing
    struct Shot { std::vector<uint8_t> px, depth, mir; double tri = 0, mirTri = 0, draws = 0, gpu = 0, gpuMir = 0, cpu = 0; bool mirrored = false; };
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
    auto rebuild = [&](bool fast) {   // every mesh again, sorted or as they always were
        facingOn = fast; setFaceSorting(fast); latestSeq.clear(); for (auto& kv : world->chunks) world->dirty.insert(kv.first);
        LodClear(); lodK = -1; settle();
    };
    auto shoot = [&](const View& v) {
        player.feet = { v.eye.x, v.eye.y - player.eyeH, v.eye.z }; player.yaw = v.yaw; player.pitch = v.pitch; player.vel = { 0, 0, 0 }; player.flying = true;
        settings.timeOfDay = v.hour; info.environment = v.env; envState.update(0, player.eye(), info.environment, info.zones, true); UpdateLook(0, true);
        int wi = findWeather(v.weather); weather.set(wi < 0 ? 1 : wi, true); weather.autoChange = false; weather.wetness = weather.now.rain > 0.1f ? 1.f : 0.f; weather.puddles = weather.now.rain > 0.5f ? 0.6f : 0.f; weather.snowCover = 0; weather.flash = 0; weather.boltAge = 99;
        settle(); Shot s; frameNo = 640; giHistOk = reflHistOk = primeOk = false; hizHave = false; floorAge = 1e9f; gpuT.ms.clear(); const int N = 10; int counted = 0;
        for (int k = 0; k < 3; k++) hizMeta[k].live = false;
        for (int c = 0; c < 4; c++) cascValid[c] = false;
        for (int f = 0; f < N; f++) {
            triMirror = 0; viewDraws = 0; CpuBegin(); GpuBegin(); RenderWorld(backRTV.Get()); GpuEnd(); CpuEnd(); s.mirrored = lastMirror.valid;
            if (f >= 4) { s.tri += (double)triViewShown; s.mirTri += (double)triMirror; s.draws += (double)viewDraws; s.cpu += cpuT.acc["blocks and models"]; counted++; }
            if (f + 1 < N) { swap->Present(0, 0); retired.clear(); }
        }
        s.tri /= counted; s.mirTri /= counted; s.draws /= counted; s.cpu /= counted; s.gpu = gpuT.ms["blocks and models"]; s.gpuMir = gpuT.ms["mirror view"];
        ComPtr<ID3D11Texture2D> bb; HR(swap->GetBuffer(0, IID_PPV_ARGS(&bb))); copyOut(bb.Get(), s.px); copyOut(depthTex.Get(), s.depth); if (s.mirrored) copyOut(mirTex.Get(), s.mir);
        swap->Present(0, 0); retired.clear(); return s;
    };
    auto differ = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, size_t bpp, int& worst) {   // how many pixels are not exactly the same
        worst = 0; if (a.size() != b.size()) { worst = 255; return (long long)std::max(a.size(), b.size()) / (long long)bpp; }
        long long n = 0; for (size_t i = 0; i < a.size(); i += bpp) if (memcmp(&a[i], &b[i], bpp)) { n++; for (size_t k = 0; k < bpp; k++) worst = std::max(worst, std::abs((int)a[i + k] - (int)b[i + k])); } return n;
    };
    double T[2][5] = {}; int all = 0;
    auto run = [&](const std::string& where, const std::vector<View>& views) {
        std::vector<std::vector<Shot>> got(3);
        for (int how = 0; how < 3; how++) { player.feet = { views[0].eye.x, views[0].eye.y - player.eyeH, views[0].eye.z }; rebuild(how == 1); for (const View& v : views) got[how].push_back(shoot(v)); }
        for (size_t i = 0; i < views.size(); i++) {
            const Shot &a = got[0][i], &b = got[1][i], &c = got[2][i]; int w[6]; const long long p = differ(a.px, b.px, 4, w[0]), d = differ(a.depth, b.depth, 4, w[1]), m = differ(a.mir, b.mir, 8, w[2]), p0 = differ(a.px, c.px, 4, w[3]), d0 = differ(a.depth, c.depth, 4, w[4]), m0 = differ(a.mir, c.mir, 8, w[5]);
            const bool wrong = d > d0 || m > m0 || p > p0 || (views[i].mirror && !a.mirrored); bad += wrong; all++;
            char l[700]; snprintf(l, sizeof l, "perf %-34s %s  pixels that differ: picture %lld (by %d), depth %lld, mirror %s%lld | plain against plain: %lld (by %d), %lld, %lld", (where + ", " + views[i].name).c_str(), wrong ? "DIFFERENT" : "same     ", p, w[0], d, a.mirrored ? "" : "(none) ", m, p0, w[3], d0, m0); Log(l);
            snprintf(l, sizeof l, "     triangles %.0f -> %.0f (%.0f %% fewer), mirror %.0f -> %.0f; draws %.0f -> %.0f; blocks and models: card %.2f / %.2f -> %.2f ms, processor %.2f / %.2f -> %.2f ms; mirror view %.2f / %.2f -> %.2f ms", a.tri, b.tri, 100 - 100 * b.tri / std::max(1.0, a.tri), a.mirTri, b.mirTri, a.draws, b.draws, a.gpu, c.gpu, b.gpu, a.cpu, c.cpu, b.cpu, a.gpuMir, c.gpuMir, b.gpuMir); Log(l);
            T[0][0] += a.tri; T[1][0] += b.tri; T[0][1] += a.mirTri; T[1][1] += b.mirTri; T[0][2] += a.draws; T[1][2] += b.draws; T[0][3] += (a.gpu + c.gpu) / 2; T[1][3] += b.gpu; T[0][4] += (a.gpuMir + c.gpuMir) / 2; T[1][4] += b.gpuMir;
        }
    };

    {   // the demo place: floors that mirror, a mirror, water, puddles, lamps
        CreateWorld("Perf demo", 0); Capture(false); buildDemo(*world, reg); std::vector<View> v;
        for (const DemoShot& d : demoShots()) for (const char* n : { "house_noon", "reflections_metal_floor", "mirror", "water_pond_waterfall", "rain_night_puddles", "night_lamps" }) if (d.name == n) {
            V3 l = d.target - d.eye; v.push_back({ d.name, d.eye, std::atan2(l.x, l.z), std::atan2(l.y, std::sqrt(l.x * l.x + l.z * l.z)), d.hour, d.weather, d.env, std::string(n) == "reflections_metal_floor" || std::string(n) == "mirror" }); }
        run("demo", v);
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
        for (int k = 0; k < 4; k++) v.push_back({ "ground " + std::to_string(k * 90), low, k * 1.5708 + 0.3, -0.05, 14, "clear", "temperate", false });
        v.push_back({ "tree tops", tops, 0.9, -0.25, 10, "clear", "temperate", false }); v.push_back({ "from above", high, 2.4, -0.6, 16, "clear", "temperate", false });
        v.push_back({ "storm, leaves blowing", low, 1.2, 0.15, 13, "intense_storm", "temperate", false }); v.push_back({ "storm from above", tops, 4.0, -0.3, 13, "intense_storm", "temperate", false });
        run("forest", v);
    }
    char l[400]; snprintf(l, sizeof l, "perf check: %d of %d views the same; all together: triangles %.0f -> %.0f (%.1f %% fewer), mirror %.0f -> %.0f, draws %.0f -> %.0f, blocks and models %.1f -> %.1f ms, mirror view %.1f -> %.1f ms (this machine draws in software: only a hint)", all - bad, all, T[0][0], T[1][0], 100 - 100 * T[1][0] / std::max(1.0, T[0][0]), T[0][1], T[1][1], T[0][2], T[1][2], T[0][3], T[1][3], T[0][4], T[1][4]); Log(l);
    facingOn = true; setFaceSorting(true); return bad ? 1 : 0;
}
