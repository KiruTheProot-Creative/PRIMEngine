// app_frame.cpp : part of App (app.h)
#include "app.h"

void App::SaveShot(const std::string& path, std::vector<uint8_t>* keep) {
        ComPtr<ID3D11Texture2D> bb; HR(swap->GetBuffer(0, IID_PPV_ARGS(&bb)));
        D3D11_TEXTURE2D_DESC d; bb->GetDesc(&d); d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0;
        ComPtr<ID3D11Texture2D> st; HR(dev->CreateTexture2D(&d, nullptr, &st)); ctx->CopyResource(st.Get(), bb.Get());
        D3D11_MAPPED_SUBRESOURCE m; HR(ctx->Map(st.Get(), 0, D3D11_MAP_READ, 0, &m));
        std::vector<uint8_t> px((size_t)d.Width * d.Height * 4);
        for (UINT y = 0; y < d.Height; y++) { memcpy(&px[(size_t)y * d.Width * 4], (const uint8_t*)m.pData + (size_t)y * m.RowPitch, d.Width * 4); for (UINT x = 0; x < d.Width; x++) px[((size_t)y * d.Width + x) * 4 + 3] = 255; }
        ctx->Unmap(st.Get(), 0);
        double sum = 0; for (size_t i = 0; i < px.size(); i += 4) sum += px[i] + px[i + 1] + px[i + 2];
        char b[96]; snprintf(b, sizeof b, "  average brightness %.1f of 255", sum / (px.size() / 4 * 3.0)); Log(b);
        if (!writePng(path, (int)d.Width, (int)d.Height, px)) Log("could not write " + path);
        if (keep) *keep = std::move(px);
    }

int App::RunQuickLook() {
        noFades = true;   // (pictures of the moment: nothing half faded in)
        // the safety net for every build: a few small pictures of the demo place, each checked for what a broken renderer shows -
        // no colour (everything grey), no light, blown out, broken (black) pixels, and the lighting styles looking like CLASSIC
        auto t0 = std::chrono::steady_clock::now();
        Log("PRIMEngine quick look, drawing with: " + driverName + ", " + std::to_string(cw) + "x" + std::to_string(ch));
        settings = Settings{}; settings.renderDistance = 4; settings.verticalDistance = 2; settings.blockPreview = false; cloudTime = 37;
        plainView = true; ImGui::GetIO().IniFilename = nullptr;
        OpenProject(Projects::create(ProjectsRoot(), "Quick Look"));
        BlockId lampB = reg.find("lamp");
        if (lampB) for (auto c : { std::make_pair("blue lamp", 0x3070FFu), std::make_pair("red lamp", 0xFF2A20u), std::make_pair("green lamp", 0x40FF60u) }) {
            BlockDef d = reg.get(lampB); d.name = c.first; d.lightColor = c.second; if (!reg.find(c.first)) reg.add(d);
        }
        CreateWorld("Quick look", 0); Capture(false); buildDemo(*world, reg);
        auto waitLoaded = [&]() {
            I3 pc = chunkOf(ifloor(player.feet.x), ifloor(player.feet.y), ifloor(player.feet.z)); int frames = 0;
            for (; frames < 3000; frames++) {
                size_t before = world->loadedCount(); world->stream(pc, settings.renderDistance, settings.verticalDistance, 64);
                ScheduleMeshing(pc); CollectMeshes();
                if (frames > 4 && world->loadedCount() == before && world->dirty.empty() && workers->pending() == 0) break;
                Sleep(2);
            }
            return frames;
        };
        struct Pic { std::string name; std::vector<uint8_t> px; bool night; bool loose = false; };   // (loose: a menu screen - mostly dark on purpose; only checked for being there and not blown out)
        std::vector<Pic> pics; int n = 0; float shotPuddles = -1;   // (shotPuddles: how far puddles have spread for the next picture; -1: as a fresh rain)
        auto take = [&](const DemoShot& sh, const std::string& name, LightStyle style, bool night) {
            SetLightStyle(style);
            V3 dl = sh.target - sh.eye; double hz = std::sqrt(dl.x * dl.x + dl.z * dl.z);
            player.feet = { sh.eye.x, sh.eye.y - player.eyeH, sh.eye.z }; player.yaw = std::atan2(dl.x, dl.z); player.pitch = std::atan2(dl.y, hz); player.vel = { 0, 0, 0 };
            settings.timeOfDay = sh.hour; info.environment = sh.env; info.zones.clear(); envState.update(0, player.eye(), info.environment, info.zones, true);
            int wi = findWeather(sh.weather); weather.set(wi < 0 ? 1 : wi, true); weather.autoChange = false;
            weather.wetness = weather.now.rain > 0.1f ? 1.f : 0.f; weather.puddles = shotPuddles >= 0 ? shotPuddles : weather.now.rain > 0.5f ? 0.6f : 0.f; weather.snowCover = 0; weather.flash = 0; weather.boltAge = 99;
            waitLoaded();
            for (int f = 0; f < 3; f++) { RenderWorld(backRTV.Get()); if (f < 2) { swap->Present(0, 0); retired.clear(); } }   // (a few frames: what builds over frames settles a little)
            char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, name.c_str());
            Pic p; p.name = name; p.night = night; SaveShot(path, &p.px); swap->Present(0, 0); retired.clear(); pics.push_back(std::move(p)); Log(path);
        };
        std::vector<DemoShot> ds = demoShots(); auto find = [&](const char* nm) { for (auto& d : ds) if (d.name == nm) return d; return ds[0]; };
        take(find("house_noon"), "day_classic", LightStyle::Classic, false);
        {   // timing: the graphics card's time per step, standing still and then moving (the log: a step suddenly costing far more shows here)
            bool keepFps = settings.showFps; settings.showFps = true;
            for (int moving = 0; moving < 2; moving++) {
                gpuT.ms.clear(); double casc = 0, ups = 0; V3 f0 = player.feet;
                for (int f = 0; f < 60; f++) {
                    if (moving) { player.feet.x = f0.x + f * 0.15; player.feet.z = f0.z + f * 0.05; player.yaw += 0.01; }
                    meshUpFrame = 0; GpuBegin(); RenderWorld(backRTV.Get()); GpuEnd(); swap->Present(0, 0); retired.clear();
                    CollectMeshes(); casc += cascDrawnShown; ups += meshUpFrame;
                }
                std::vector<std::pair<double, std::string>> v; for (auto& kv : gpuT.ms) v.push_back({ kv.second, kv.first }); std::sort(v.rbegin(), v.rend());
                std::string s = std::string("timing, ") + (moving ? "moving" : "standing") + ": graphics card " + std::to_string(gpuT.total) + " ms; sun shadow maps drawn " + std::to_string(casc / 60) + " a frame, meshes taken in " + std::to_string(ups / 60) + " a frame";
                Log(s); for (size_t i = 0; i < v.size() && i < 14; i++) Log("    " + std::to_string(v[i].first) + " ms  " + v[i].second);
                player.feet = f0;
            }
            settings.showFps = keepFps;
        }
        take(find("rain"), "rain", LightStyle::Classic, false);
        take(find("night_lamps"), "night_lamps", LightStyle::Classic, true);
        take(find("colored_lamps"), "colored_lamps", LightStyle::Classic, true);
        take(find("reflections_metal_floor"), "reflections", LightStyle::Classic, false);
        take(find("house_noon"), "day_ue", LightStyle::UE, false);
        take(find("house_noon"), "day_prime", LightStyle::Prime, false);
        take(find("house_noon"), "day_hunters", LightStyle::Hunters, false);
        SetLightStyle(LightStyle::Classic);
        {   // smooth ground: a grassy hill with a rocky top, off to the side - faceted, then rounded
            auto smoothCopy = [&](const char* from, const char* name, bool blades) {
                BlockId b = reg.find(from); if (!b) return (BlockId)AIR; BlockDef d = reg.get(b); d.name = name; d.smooth = true; if (blades) { d.grass = true; d.grassDensity = 0.6f; d.grassHeight = 0.3f; }
                BlockId have = reg.find(name); return have ? have : reg.add(d);
            };
            BlockId sg = smoothCopy("grass", "smooth grass", false), sr = smoothCopy("stone", "smooth rock", false), wall = reg.find("bricks");   // (no grass blades: the surface itself shows)
            const int cx = -34, cz = 24;
            auto height = [&](int x, int z) { double dx = x - cx, dz = z - cz, r = std::sqrt(dx * dx + dz * dz * 1.4);
                return (int)std::lround(std::max(0.0, 6.5 - r * 0.75 + std::sin(x * 0.7) * 0.6 + std::cos(z * 0.9) * 0.6)); };
            if (sg && sr) for (int z = cz - 12; z <= cz + 12; z++) for (int x = cx - 12; x <= cx + 12; x++) {
                int h = height(x, z);
                world->set(x, -1, z, sg);
                for (int y = 0; y < h; y++) world->set(x, y, z, y >= 4 && y == h - 1 ? sr : sg);
            }
            if (sg) for (int z = cz - 12; z <= cz - 1; z++) for (int x = cx - 2; x <= cx; x++) for (int y = 0; y <= 2; y++) if (y < 2 || x == cx - 1) world->set(x, y, z, AIR);   // a cave mouth into its south side
            if (wall) for (int x = cx + 3; x <= cx + 8; x++) { int z = cz - 6, h = height(x, z); for (int y = std::max(0, h - 1); y <= h + 2; y++) world->set(x, y, z, wall); }   // a built wall standing on the slope
            DemoShot hill{ "smooth_hill", { cx + 1.0, 5.5, cz - 19.0 }, { cx + 1.0, 2.0, (double)cz - 3 }, 15.0f };
            for (bool fac : { true, false }) {
                info.smoothFaceted = fac; setSmoothFaceted(fac); latestSeq.clear(); for (auto& kv : world->chunks) world->dirty.insert(kv.first);
                take(hill, fac ? "smooth_faceted" : "smooth_rounded", LightStyle::Classic, false);
            }
            double d = 0; { const std::vector<uint8_t>* a = nullptr; const std::vector<uint8_t>* b = nullptr; for (auto& p : pics) { if (p.name == "smooth_faceted") a = &p.px; if (p.name == "smooth_rounded") b = &p.px; }
                if (a && b && a->size() == b->size()) { for (size_t i = 0; i < a->size(); i++) if ((i & 3) != 3) d += std::abs((int)(*a)[i] - (int)(*b)[i]); d /= (double)a->size() * 0.75; } }
            Log("smooth ground: faceted and rounded differ by " + std::to_string(d));
            info.smoothFaceted = true; setSmoothFaceted(true); latestSeq.clear(); for (auto& kv : world->chunks) world->dirty.insert(kv.first);
            { DemoShot wet = hill; wet.weather = "rain"; take(wet, "smooth_rain_puddles", LightStyle::Classic, false); }   // rain on smooth ground: soft puddles that don't follow the triangles
            {   // after a long rain on rolling smooth ground: puddles in the dips (a hollow in the middle), none on the bumps' tops, and a steep wet dirt
                // cliff at the back that doesn't mirror the misty sky (the developer's rainy valley: pale smears on flat spots and cliffs, rings round gentle hills)
                BlockId sd = smoothCopy("dirt", "smooth dirt", false);
                const int rx = -80, rz = 24;
                auto rh = [&](int x, int z) { double dx = x - rx, dz = z - rz; double h = 2.5 + 1.4 * std::sin(dx * 0.45) * std::cos(dz * 0.4);
                    if (dx * dx + dz * dz < 12) h -= 1.6; if (dz >= 9) h = 10; return (int)std::lround(h); };
                if (sg && sd) for (int z = rz - 16; z <= rz + 14; z++) for (int x = rx - 16; x <= rx + 16; x++) {
                    int h = rh(x, z);
                    for (int y = -1; y < h; y++) world->set(x, y, z, z - rz >= 9 ? sd : sg);
                    for (int y = std::max(h, -1); y < 14; y++) world->set(x, y, z, AIR);
                }
                DemoShot rolling{ "rolling_rain", { rx + 0.5, 9.0, rz - 15.0 }, { rx + 0.5, 1.0, (double)rz + 2 }, 15.0f }; rolling.weather = "rain";
                shotPuddles = 1; take(rolling, "rain_rolling_ground", LightStyle::Classic, false); shotPuddles = -1;
                {   // the map hologram: the hill (cave mouth, brick wall) and the rolling ground with a few trees, charted as if Samus had looked all around
                    // from above them; seen from above at an angle. Should show: surfaces lit from above, lines only at bends (the wall, the cave mouth,
                    // the cliff), smooth slopes as slopes, no trees
                    BlockId LG = reg.find("log"), LV = reg.find("leaves");
                    if (LG && LV) for (int t = 0; t < 4; t++) { int tx = rx - 10 + t * 6, tz = rz - 8; int h = rh(tx, tz);
                        for (int y = h; y < h + 4; y++) world->set(tx, y, tz, LG); for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) world->set(tx + dx, h + 4, tz + dz, LV); }
                    waitLoaded();
                    SeenMap& sm = Seen(); sm.clear(); uint32_t sq = 0;
                    for (V3 e : { V3{ -34.5, 14, 6 }, V3{ -34.5, 14, 30 }, V3{ -80.5, 16, 10 }, V3{ -80.5, 16, 30 }, V3{ -57, 18, 20 } }) mapSight(*world, sm, e, { 0, -1, 0 }, -1, 48, 65536, sq, uiClock, true, 65536);
                    uiClock += 5; mapOpenT = uiClock - 20; mapGpu.clear(); mapGpuWorld.clear();
                    mapWant = ImVec2((float)this->rw, (float)this->rh); mapCenter = { -57, 2, 24 }; mapYaw = 3.3f; mapPitch = 0.75f; mapDist = 70;
                    V3 keepFeet = player.feet; player.feet = { -57, 4, 14 };
                    for (int k = 0; k < 80 && !(sm.dirty.empty() && k > 2); k++) RenderMap();
                    RenderMapScreen(backRTV.Get());
                    char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, "map_hologram");
                    Pic pm; pm.name = "map_hologram"; pm.night = false; pm.loose = true; SaveShot(path, &pm.px); swap->Present(0, 0); retired.clear(); pics.push_back(std::move(pm)); Log(path);
                    { size_t tris = 0, lines = 0; for (auto& kv : mapGpu) { tris += kv.second.count / 3; lines += kv.second.lineCount / 2; }
                      Log("map hologram: " + std::to_string(sm.total) + " blocks charted, " + std::to_string(tris) + " triangles, " + std::to_string(lines) + " lines, " + std::to_string(mapGpu.size()) + " chunks"); }
                    player.feet = keepFeet; sm.clear(); mapGpu.clear(); mapGpuWorld.clear(); mapWant = ImVec2(0, 0);
                }
            }
        }
        {   // connected textures: grass (connecting, 8 wide) creeping over a stone patch, cobblestone and grass both creeping - seen from just above
            BlockId G = reg.find("grass"), S = reg.find("stone"), C = reg.find("cobblestone");
            if (G && S && C) {
                { BlockDef g = reg.get(G); g.connects = true; g.connectWidth = 8; reg.put(G, g); BlockDef c = reg.get(C); c.connects = true; c.connectWidth = 3; reg.put(C, c); }
                const int px = 40, pz = -30; int gy = 0; waitLoaded();
                for (int y = 60; y > -60; y--) { BlockId v = world->get(px, y, pz); if (v != AIR && !reg.get(v).liquid) { gy = y; break; } }
                for (int x = -6; x <= 6; x++) for (int z = -6; z <= 6; z++) {
                    BlockId b = G; if (std::abs(x) <= 2 && std::abs(z) <= 2) b = S; if (x >= 4 && std::abs(z) <= 1) b = C;
                    world->set(px + x, gy, pz + z, b); for (int y = gy + 1; y < gy + 5; y++) world->set(px + x, y, pz + z, AIR);
                }
                float keepG = settings.grassDistance; settings.grassDistance = 0;
                DemoShot ct{ "connected", { px - 0.5, gy + 4.2, pz - 4.5 }, { px + 0.5, (double)gy, (double)pz }, 13.0f };
                take(ct, "connected_textures", LightStyle::Classic, false);
                { BlockDef g = reg.get(G); BlockDef s = reg.get(S); BlockDef g0 = g, s0 = s; g.smooth = s.smooth = true; reg.put(G, g); reg.put(S, s);   // (the same, both ticked Smooth)
                  latestSeq.clear(); for (int x = -1; x <= 1; x++) for (int z = -1; z <= 1; z++) for (int y = -1; y <= 1; y++) world->dirty.insert(chunkOf(px + x * 16, gy + y * 16, pz + z * 16));
                  take(ct, "connected_textures_smooth", LightStyle::Classic, false);
                  reg.put(G, g0); reg.put(S, s0); latestSeq.clear(); for (int x = -1; x <= 1; x++) for (int z = -1; z <= 1; z++) for (int y = -1; y <= 1; y++) world->dirty.insert(chunkOf(px + x * 16, gy + y * 16, pz + z * 16)); }
                settings.grassDistance = keepG;
            }
        }
        {   // the forest tool: "Mixed woods" painted on the left, "Tallon jungle" on the right, each one dab of a 9-block brush (as a click plants them)
            BlockId G = reg.find("grass");
            const int px = 80, pz = -64; int gy = 0; player.feet = { px + 0.5, 40, pz - 24.0 }; waitLoaded();
            for (int y = 60; y > -60; y--) { BlockId v = world->get(px, y, pz); if (v != AIR && !reg.get(v).liquid) { gy = y; break; } }
            if (G) for (int x = -22; x <= 22; x++) for (int z = -14; z <= 14; z++) { world->set(px + x, gy, pz + z, G); for (int y = gy + 1; y < gy + 32; y++) world->set(px + x, y, pz + z, AIR); }
            auto pre = builtinForests(); ForestSettings fl = pre[0], fr = pre[3]; fl.radius = fr.radius = 9;
            auto el = forestEdits(*world, fl, planForest(*world, fl, { px - 10, gy, pz }, 11)); for (auto& e : el) world->set(e.x, e.y, e.z, e.after);
            auto er = forestEdits(*world, fr, planForest(*world, fr, { px + 10, gy, pz }, 12)); for (auto& e : er) world->set(e.x, e.y, e.z, e.after);
            Log("forest tool: " + std::to_string(el.size()) + " blocks of " + fl.name + ", " + std::to_string(er.size()) + " of " + fr.name);
            DemoShot fo{ "forest", { px + 0.5, gy + 9.0, pz - 25.0 }, { px + 0.5, gy + 4.0, (double)pz }, 14.0f };
            take(fo, "forest_tool", LightStyle::Classic, false);
        }
        {   // a big forest from far away: drawn by the far copies (render distance 4, distant detail 3), then the same view with real chunks to compare
            BlockId G = reg.find("grass");
            const int px = 0, pz = 420; int gy = 0;
            player.feet = { px + 0.5, 40, pz + 0.5 }; waitLoaded();
            for (int y = 60; y > -60; y--) { BlockId v = world->get(px, y, pz); if (v != AIR && !reg.get(v).liquid) { gy = y; break; } }
            if (G) for (int x = -40; x <= 40; x++) for (int z = -40; z <= 40; z++) { world->set(px + x, gy, pz + z, G); for (int y = gy + 1; y < gy + 40; y++) world->set(px + x, y, pz + z, AIR); }
            ForestSettings fj = builtinForests()[3]; fj.radius = 32;
            auto ej = forestEdits(*world, fj, planForest(*world, fj, { px, gy, pz }, 21)); for (auto& e : ej) world->set(e.x, e.y, e.z, e.after);
            waitLoaded();
            int keepDD = settings.distantDetail; settings.distantDetail = 3;
            DemoShot farShot{ "forest_far", { px + 0.5, gy + 45.0, pz - 130.0 }, { px + 0.5, gy + 4.0, (double)pz }, 13.0f };
            auto settleLod = [&]() {   // (far copies build over many frames: here all of them, as the loading screen does)
                player.feet = { farShot.eye.x, farShot.eye.y - player.eyeH, farShot.eye.z }; waitLoaded();
                bool keepLoad = loadingOn; loadingOn = true;
                for (int i = 0; i < 6000; i++) { UpdateLod(); if (LodIdle() && i > 3) break; std::this_thread::sleep_for(std::chrono::milliseconds(1)); }   // (the background workers finish it)
                loadingOn = keepLoad; lodSelForce = true;
            };
            settleLod();
            take(farShot, "forest_far_copies", LightStyle::Classic, false);
            Log("forest seen from afar: " + std::to_string(ej.size()) + " blocks painted; far groups drawn " + std::to_string(lodDrawnShown) + ", chunks drawn " + std::to_string(drawnChunks));
            {   // (far copies, level by level: built, with triangles, still waiting to be built, chosen this frame - and the summaries)
                std::string st = "far copies: level K " + std::to_string(lodK) + ", reach " + std::to_string(LodReach()) + " chunks, up/down " + std::to_string(LodVert()) + "; summaries " + std::to_string(lodSum.size()) + ", queue " + std::to_string(lodQueuePos) + "/" + std::to_string(lodQueue.size());
                for (int k = 1; k <= 3; k++) {
                    int built = 0, withTris = 0, chosen = 0; for (auto& kv : lodGroups[k]) { built += kv.second.built; withTris += kv.second.n > 0; }
                    for (const LodDraw& d : lodDraw) chosen += d.k == k;
                    st += "; L" + std::to_string(k) + ": " + std::to_string(built) + " built, " + std::to_string(withTris) + " with triangles, " + std::to_string(lodDirty[k].size()) + " waiting, " + std::to_string(chosen) + " chosen";
                }
                Log(st);
            }
            int keepRD = settings.renderDistance; settings.renderDistance = 12;
            settleLod();
            take(farShot, "forest_far_real", LightStyle::Classic, false);
            settings.renderDistance = keepRD; settings.distantDetail = keepDD; lodSelForce = true;
        }
        {   // the Terminal menus: the intro typing, the title waiting for start, the dive into the planet, the booted main menu
            ApplyLayoutNow(ScreenLayout::Terminal);
            int ti = screens.byRole(ScreenRole::Intro), mi = screens.byRole(ScreenRole::MainMenu);
            auto takeScreen = [&](int idx, double t, double diveP, const std::string& name, bool live = false) {   // (live: as it shows in the game - the first button picked)
                if (idx < 0) return;
                ShowScreen(idx, false); mc::Screen& sc = screens.screens[idx]; screenSel = -2;
                diveOn = diveP >= 0; diveT = diveOn ? diveP * sc.dive : 0;
                if (diveOn) { diveAimX = diveAimY = -1; float ax, ay; if (ImpactOnScreen(sc, t, (float)cw / std::max(1, ch), ax, ay)) { diveAimX = ax; diveAimY = ay; } }
                for (int f = 0; f < 3; f++) {
                    screenT = screenPrevT = t + f * 0.02;
                    ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();
                    BuildScreenList(sc, cw, ch, live);
                    ImGui::Render(); ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());   // (the letters' pictures go up first)
                    RenderScreenPicture(sc, backRTV.Get(), cw, ch, screenList.get(), 1.f, false);
                    if (f < 2) { swap->Present(0, 0); retired.clear(); }
                }
                char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, name.c_str());
                Pic p; p.name = name; p.night = true; p.loose = true; SaveShot(path, &p.px); swap->Present(0, 0); retired.clear(); pics.push_back(std::move(p)); Log(path);
                diveOn = false;
            };
            if (ti >= 0) {
                const mc::Screen& s = screens.screens[ti]; double line2 = 0; int k = 0;
                for (const ScreenItem& i : s.items) if (i.inFx == 5 && i.hideAt > 0 && ++k == 2) line2 = i.showAt;
                takeScreen(ti, line2 + 2.4, -1, "menu_intro_typing");
                takeScreen(ti, s.duration + 0.5, -1, "menu_title");
                takeScreen(ti, s.duration + 0.5, 0.7, "menu_dive");
            }
            takeScreen(mi, 2.5, -1, "menu_terminal", true);
            CloseScreens();
        }
        // ---- the checks
        std::vector<std::string> fails; std::ofstream rep(shotDir + "/report.txt");
        auto stats = [](const std::vector<uint8_t>& px, double& lum, double& sat, double& dark) {
            lum = sat = dark = 0; size_t N = px.size() / 4; if (!N) return;
            for (size_t i = 0; i < px.size(); i += 4) {
                int r = px[i], g = px[i + 1], b = px[i + 2], mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b));
                lum += 0.2126 * r + 0.7152 * g + 0.0722 * b; sat += mx > 8 ? (double)(mx - mn) / mx : 0; dark += mx <= 3 ? 1 : 0;
            }
            lum /= N; sat /= N; dark /= N;
        };
        auto diff = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) { if (a.size() != b.size() || a.empty()) return 0.0; double s = 0; for (size_t i = 0; i < a.size(); i++) if ((i & 3) != 3) s += std::abs((int)a[i] - (int)b[i]); return s / (a.size() / 4 * 3.0); };
        for (const Pic& p : pics) {
            double lum, sat, dark; stats(p.px, lum, sat, dark);
            char line[256]; snprintf(line, sizeof line, "%-16s brightness %6.1f   colour %.3f   black pixels %5.1f%%", p.name.c_str(), lum, sat, dark * 100); rep << line << "\n"; Log(line);
            if (p.px.empty()) fails.push_back(p.name + ": no picture");
            else if (p.loose) { if (lum > 235) fails.push_back(p.name + ": blown out (" + std::to_string((int)lum) + ")"); }
            else {
                if (lum < (p.night ? 3 : 25)) fails.push_back(p.name + ": too dark (" + std::to_string((int)lum) + ")");
                if (lum > 235) fails.push_back(p.name + ": blown out (" + std::to_string((int)lum) + ")");
                if (!p.night && sat < 0.06) fails.push_back(p.name + ": no colour - everything grey (" + std::to_string(sat).substr(0, 5) + ")");
                if (!p.night && dark > 0.25) fails.push_back(p.name + ": " + std::to_string((int)(dark * 100)) + "% black pixels");
            }
        }
        auto pic = [&](const char* nm) -> const std::vector<uint8_t>& { static std::vector<uint8_t> none; for (auto& p : pics) if (p.name == nm) return p.px; return none; };
        for (const char* st : { "day_ue", "day_prime", "day_hunters" }) {
            double d = diff(pic("day_classic"), pic(st)); char line[160]; snprintf(line, sizeof line, "%-16s differs from CLASSIC by %.2f", st, d); rep << line << "\n"; Log(line);
            if (d < 0.4) fails.push_back(std::string(st) + ": looks just like CLASSIC (the style does nothing)");
        }
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        for (const std::string& f : fails) { rep << "FAIL " << f << "\n"; Log("FAIL " + f); }
        rep << (fails.empty() ? "ALL FINE" : "PROBLEMS") << " (" << (int)secs << " s)\n";
        Log(std::string(fails.empty() ? "ALL FINE" : "PROBLEMS") + " in " + std::to_string((int)secs) + " s");
        return fails.empty() ? 0 : 2;
    }

void App::RunScreenshots() {
        noFades = true;   // (pictures of the moment: nothing half faded in)
        auto t0 = std::chrono::steady_clock::now();
        Log("PRIMEngine screenshots, drawing with: " + driverName + ", " + std::to_string(cw) + "x" + std::to_string(ch));
        settings = Settings{}; settings.renderDistance = 7; settings.verticalDistance = 3; settings.blockPreview = false; cloudTime = 37;
        plainView = true; ImGui::GetIO().IniFilename = nullptr;   // just the 3D picture; the editor gets its own picture at the end, in the default layout
        std::error_code ec;
        std::string shotProject = Projects::create(ProjectsRoot(), "Screenshot Game");
        OpenProject(shotProject);   // makes "Level 1"
        {   // a few coloured lamps for the pictures (only in memory, not saved to your blocks)
            BlockId lamp = reg.find("lamp");
            if (lamp) for (auto c : { std::make_pair("blue lamp", 0x3070FFu), std::make_pair("red lamp", 0xFF2A20u), std::make_pair("green lamp", 0x40FF60u) }) {
                BlockDef d = reg.get(lamp); d.name = c.first; d.lightColor = c.second; if (!reg.find(c.first)) reg.add(d);
            }
            BlockId metal = reg.find("metal");
            if (metal && !reg.find("mirror")) { BlockDef d = reg.get(metal); d.name = "mirror"; d.mirror = true; d.shine = 1; reg.add(d); }
            ChangeBlocks([&] {   // grass and sand connect (grass grows blades); a dirt that varies with grass laid over its sides (an overlay)
                BlockId g = reg.find("grass"), sd = reg.find("sand"), dt = reg.find("dirt");
                if (g) { BlockDef d = reg.get(g); d.connects = true; d.connectWidth = 4; d.grass = true; d.grassHeight = 0.35f; d.grassDensity = 0.65f; reg.put(g, d); }
                if (sd) { BlockDef d = reg.get(sd); d.connects = true; d.connectWidth = 3; reg.put(sd, d); }
                int gs = reg.textureIndex("grass_side");
                if (gs > 0 && dt && !reg.find("dirt overlaid")) {
                    const TexImage& im = reg.image(gs); std::vector<uint8_t> px = im.rgba;   // the grass part of the grass side: green pixels, the rest see-through
                    for (size_t i = 0; i + 3 < px.size(); i += 4) if (!(px[i + 1] > px[i] + 8 && px[i + 1] > px[i + 2])) px[i + 3] = 0;
                    reg.setTexture("grass_overlay", im.w, im.h, px);
                    BlockDef d = reg.get(dt); d.name = "dirt overlaid";
                    for (int f : { F_PX, F_NX, F_PZ, F_NZ }) { d.vary[f].turns = 2; d.vary[f].mirror = true; d.overlay[f] = "grass_overlay"; }
                    reg.add(d);
                }
                BlockId mt = reg.find("metal");
                if (mt && !reg.find("pad plate")) {   // multi blocks: a 48 x 48 landing-pad marking cut 3 x 3; a hazard stripe laid over a top (turned by hand)
                    std::vector<uint8_t> px(48 * 48 * 4);
                    for (int y = 0; y < 48; y++) for (int x = 0; x < 48; x++) {
                        uint8_t* p = &px[(y * 48 + x) * 4]; int n = (int)(varyHash(x, y, 0, 0, 7) & 15);
                        int r = 70 + n, g = 75 + n, b = 82 + n;
                        double dd = std::sqrt((x - 23.5) * (x - 23.5) + (y - 23.5) * (y - 23.5));
                        if (dd >= 18 && dd < 21.5) { r = 235; g = 185; b = 40; }   // a yellow ring
                        bool H = ((x >= 15 && x <= 19) || (x >= 28 && x <= 32)) && y >= 14 && y <= 33; H |= x >= 15 && x <= 32 && y >= 22 && y <= 25;
                        if (H) { r = 235; g = 238; b = 240; }
                        if (x == 0 || y == 0 || x == 47 || y == 47) { r = 40; g = 44; b = 50; }
                        p[0] = (uint8_t)r; p[1] = (uint8_t)g; p[2] = (uint8_t)b; p[3] = 255;
                    }
                    reg.setTexture("pad_marking", 48, 48, px);
                    std::vector<uint8_t> hz(16 * 16 * 4, 0);
                    for (int y = 0; y < 4; y++) for (int x = 0; x < 16; x++) { uint8_t* p = &hz[(y * 16 + x) * 4]; bool yl = ((x + y) / 3) % 2 == 0; p[0] = yl ? 240 : 30; p[1] = yl ? 190 : 30; p[2] = yl ? 30 : 30; p[3] = 255; }
                    reg.setTexture("hazard_stripe", 16, 16, hz);
                    BlockDef d = reg.get(mt); d.name = "pad plate"; d.faces[F_PY] = "pad_marking"; d.multi[F_PY] = { 3, 3 }; d.vary[F_PY] = {}; reg.add(d);
                    BlockDef w = reg.get(mt); w.name = "mural wall"; w.faces[F_PZ] = "pad_marking"; w.multi[F_PZ] = { 3, 3 }; reg.add(w);
                    BlockDef e = reg.get(mt); e.name = "hazard edge"; e.overlay[F_PY] = "hazard_stripe"; reg.add(e);
                }
            });
        }
        CreateWorld("Screenshot demo", 0); Capture(false);
        buildDemo(*world, reg);
        int n = 0;
        auto waitLoaded = [&]() {
            if (!world) return 0;
            I3 pc = chunkOf(ifloor(player.feet.x), ifloor(player.feet.y), ifloor(player.feet.z)); int frames = 0;
            for (; frames < 3000; frames++) {   // wait until everything around is loaded and meshed
                size_t before = world->loadedCount(); world->stream(pc, settings.renderDistance, settings.verticalDistance, 64);
                ScheduleMeshing(pc); CollectMeshes();
                if (frames > 4 && world->loadedCount() == before && world->dirty.empty() && workers->pending() == 0) break;
                Sleep(2);
            }
            return frames;
        };
        {   // generated worlds (first: the run has a time limit), then the generator's window; back to the demo world after
            std::string demoFolder = CurrentWorld();
            auto shot = [&](int k, const char* name) {
                for (int f = 0; f < k; f++) { FrameBody(1.0 / 60); if (f + 1 < k) { swap->Present(0, 0); retired.clear(); } waitLoaded(); }
                char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, name);
                SaveShot(std::string(path)); swap->Present(0, 0); retired.clear(); Log(std::string(path));
            };
            struct GenShot { const char* type; uint32_t seed; V3 from; double yaw, pitch; const char* name; };
            const GenShot gs[] = { { "Overgrown", 11, { -70, 40, -70 }, 45, -18, "worldgen_overgrown" }, { "Frozen", 4, { -60, 45, -80 }, 35, -20, "worldgen_frozen" },
                                   { "Volcanic", 8, { -60, 38, -60 }, 45, -20, "worldgen_volcanic" }, { "Desert ruins", 3, { -80, 30, -40 }, 65, -12, "worldgen_desert_ruins" },
                                   { "Corrupted", 6, { -70, 45, -60 }, 50, -16, "worldgen_corrupted" }, { "Floating islands", 2, { -90, 40, -60 }, 55, -8, "worldgen_floating_islands" } };
            {   // a big lake with mountains far across it: mirrored near only, then everything (the far land too)
                TerrainSettings t = terrainPreset("Overgrown"); t.seed = 21; t.base = -14; t.hills = 4; t.mountains = 60; t.mountainSize = 180; t.mountainShare = 0.3f; t.liquidLevel = 0; t.caves = 0;
                CreateGeneratedWorld("Gen lake", t); Capture(false); settings.timeOfDay = 15.0f; weather.set(findWeather("clear"), true); weather.autoChange = false;
                const TerrainGen tg(t, reg); V3 best{ 0, 0, 0 }; double bestYaw = 0; bool found = false;
                for (int gz = -160; gz <= 160 && !found; gz += 16) for (int gx = -160; gx <= 160 && !found; gx += 16) {
                    if (tg.groundHeight(gx, gz) > -4) continue;
                    for (int k = 0; k < 16 && !found; k++) {
                        double yw = k * 3.14159265358979 / 8, d = 4; bool open = true;
                        for (; d < 300; d += 3) { double h = tg.groundHeight((int)(gx + std::sin(yw) * d), (int)(gz + std::cos(yw) * d)); if (h > 2) break; }
                        for (double e = 4; e < 60 && open; e += 3) open = tg.groundHeight((int)(gx + std::sin(yw) * e), (int)(gz + std::cos(yw) * e)) < -1;
                        if (open && d >= 130 && d < 300) { best = { gx + 0.5, 3.0, gz + 0.5 }; bestYaw = yw; found = true; }
                    }
                }
                if (found) {
                    player.feet = best; player.yaw = bestYaw; player.pitch = -0.1; player.flying = true; player.vel = { 0, 0, 0 };
                    envState.update(0, player.eye(), info.environment, info.zones, true);
                    int keepC = settings.reflectChunks; bool keepF = settings.reflectFar; settings.reflectChunks = 5; settings.reflectFar = false; waitLoaded(); shot(80, "reflections_lake_near_only");
                    settings.reflectChunks = 32; settings.reflectFar = true; shot(30, "reflections_lake_far_land_too"); settings.reflectChunks = keepC; settings.reflectFar = keepF;
                    Log("lake shots at " + std::to_string(best.x) + " " + std::to_string(best.z));
                } else Log("no open lake found for the reflection shots");
            }
            for (const GenShot& g : gs) {
                TerrainSettings t = terrainPreset(g.type); t.seed = g.seed;
                CreateGeneratedWorld(std::string("Gen ") + g.type, t); Capture(false);
                settings.timeOfDay = 14.0f; weather.set(findWeather("partly_cloudy"), true); weather.autoChange = false;
                V3 sp = info.spawn; player.feet = sp + g.from; player.yaw = g.yaw * 3.14159265358979 / 180; player.pitch = g.pitch * 3.14159265358979 / 180; player.flying = true; player.vel = { 0, 0, 0 };
                envState.update(0, player.eye(), info.environment, info.zones, true);
                waitLoaded(); shot(45, g.name);
                Log(std::string("generated ") + g.type + ": start " + std::to_string(sp.x) + " " + std::to_string(sp.y) + " " + std::to_string(sp.z) + ", " + std::to_string(world->loadedCount()) + " chunks");
            }
            OpenWorld(demoFolder); Capture(false); waitLoaded();
        }
        std::vector<DemoShot> shots = demoShots();
        for (const char* nm : { "ambient_occlusion_off", "ambient_occlusion_on" }) { DemoShot d = shots[2]; d.name = nm; shots.push_back(d); }   // the same view without and with it
        for (const char* nm : { "textures_plain", "textures_bumps_coat_materials" }) { DemoShot d = shots[1]; d.name = nm; shots.push_back(d); }   // and plain textures vs. generated normals + coat + materials
        for (const char* nm : { "textures_ground_plain", "textures_ground_bumps_coat" }) {   // the sunlit path close up, looking down
            DemoShot d = shots[1]; d.name = nm; V3 dl = d.target - d.eye; d.target = { d.eye.x + dl.x * 0.12 + 0.6, d.eye.y - 2.4, d.eye.z + dl.z * 0.12 }; shots.push_back(d); }
        { DemoShot d = shots.back(); d.name = "textures_ground_wet_bumps"; d.weather = "rain"; shots.push_back(d); }   // wet: the bumps go smooth, reflections stay calm
        for (const DemoShot& sh : shots) {
            settings.ambientOcclusion = sh.name == "ambient_occlusion_off" ? 0 : 1;
            bool plain = sh.name == "textures_plain" || sh.name == "textures_ground_plain"; settings.bumps = plain ? 0.f : 1.f; settings.coat = plain ? 0.f : 1.f; settings.materials = !plain;
            V3 dlt = sh.target - sh.eye; double hz = std::sqrt(dlt.x * dlt.x + dlt.z * dlt.z);
            player.feet = { sh.eye.x, sh.eye.y - player.eyeH, sh.eye.z }; player.yaw = std::atan2(dlt.x, dlt.z); player.pitch = std::atan2(dlt.y, hz); player.vel = { 0, 0, 0 };
            settings.timeOfDay = sh.hour;
            for (int k = 0; k < sh.liquidTicks; k++) world->tickLiquids();   // let water and lava flow a bit before this picture
            info.environment = sh.env; info.zones.clear(); envState.update(0, player.eye(), info.environment, info.zones, true);
            { int wi = findWeather(sh.weather); weather.set(wi < 0 ? 1 : wi, true); weather.autoChange = false;
              weather.wetness = weather.now.rain > 0.1f ? 1.f : 0.f; weather.puddles = weather.now.rain > 0.5f ? 0.6f : 0.f; weather.snowCover = weather.now.snow > 0.1f ? 1.f : 0.f; weather.flash = 0; weather.boltAge = 99;
              if (sh.lightning) {   // a bolt right in view
                  V3 dl = sh.target - sh.eye; double l = std::sqrt(dl.x * dl.x + dl.z * dl.z);
                  weather.boltPos = { sh.eye.x + dl.x / l * 120 + 25, 0, sh.eye.z + dl.z / l * 120 }; weather.boltAge = 0.03; weather.boltSeed = 12345; weather.flash = 0.7f;
              } }
            int frames = waitLoaded();
            auto s0 = std::chrono::steady_clock::now();
            RenderWorld(backRTV.Get());
            char name[256]; snprintf(name, sizeof name, "%s/%02d_%s.png", shotDir.c_str(), ++n, sh.name.c_str());
            SaveShot(std::string(name));
            swap->Present(0, 0);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s0).count();
            char line[256]; snprintf(line, sizeof line, "%s: %zu chunks with meshes, %d drawn, %d waiting frames, frame %.0f ms", name, gpu.size(), drawnChunks, frames, ms); Log(line);
        }
        {   // connected textures (grass, a sand bay, a cobblestone path that doesn't connect), grass blades on a ledge, a varying dirt wall with grass laid over it
            double px = 92, pz = 12;
            player.feet = { px, 40, pz - 10 }; settings.timeOfDay = 14.5f; info.environment = "temperate"; info.zones.clear(); envState.update(0, player.eye(), info.environment, info.zones, true);
            weather.set(findWeather("partly_cloudy"), true); weather.autoChange = false; weather.wetness = 0; weather.puddles = 0; weather.snowCover = 0; weather.flash = 0; weather.boltAge = 99;
            waitLoaded();
            int gy = 0; for (int y = 60; y > -60; y--) { BlockId v = world->get((int)px, y, (int)pz); if (v != AIR && !reg.get(v).liquid) { gy = y; break; } }
            BlockId G = reg.find("grass"), S = reg.find("sand"), C = reg.find("cobblestone"), D = reg.find("dirt overlaid");
            for (int x = -7; x <= 7; x++) for (int z = -8; z <= 7; z++) {
                BlockId b = G; if (z >= 2 && x <= -1) b = S; if (x == 1 || x == 2) b = C;
                world->set((int)px + x, gy, (int)pz + z, b); for (int y = gy + 1; y < gy + 6; y++) world->set((int)px + x, y, (int)pz + z, AIR);
            }
            if (D) for (int x = 3; x <= 6; x++) for (int z = -7; z <= -3; z++) { world->set((int)px + x, gy + 1, (int)pz + z, D); world->set((int)px + x, gy + 2, (int)pz + z, G); }
            waitLoaded();
            auto shotAt = [&](const char* name, V3 eye, V3 target) {
                V3 dlt = target - eye; double hz = std::sqrt(dlt.x * dlt.x + dlt.z * dlt.z);
                player.feet = { eye.x, eye.y - player.eyeH, eye.z }; player.yaw = std::atan2(dlt.x, dlt.z); player.pitch = std::atan2(dlt.y, hz); player.vel = { 0, 0, 0 };
                waitLoaded(); RenderWorld(backRTV.Get());
                char nm[256]; snprintf(nm, sizeof nm, "%s/%02d_%s.png", shotDir.c_str(), ++n, name); SaveShot(std::string(nm)); swap->Present(0, 0); Log(std::string(nm) + ", grass blades on " + std::to_string(grassDrawn) + " tops");
            };
            shotAt("connected_textures_from_above", { px - 1.5, gy + 8.5, pz - 3.5 }, { px - 0.5, (double)gy, pz + 2.5 });
            { float keep = settings.grassDistance; settings.grassDistance = 0; shotAt("connected_textures_no_blades", { px - 1.5, gy + 8.5, pz - 3.5 }, { px - 0.5, (double)gy, pz + 2.5 }); settings.grassDistance = keep; }
            { auto keep = settings.ambientOcclusion; settings.ambientOcclusion = 0; shotAt("connected_textures_blades_no_ao", { px - 1.5, gy + 8.5, pz - 3.5 }, { px - 0.5, (double)gy, pz + 2.5 }); settings.ambientOcclusion = keep; }
            shotAt("grass_blades_ledge_and_overlay", { px + 0.5, gy + 2.6, pz - 10.5 }, { px + 4.5, gy + 2.0, pz - 5 });
            shotAt("grass_blades_close", { px - 3.5, gy + 1.9, pz - 6 }, { px - 1, gy + 1.0, pz - 1 });
            {   // multi blocks: a 6 x 6 pad of 3 x 3 pictures (from the group's corner), a mural wall, hazard stripes turned by hand (Ctrl+R) around it
                BlockId P = reg.find("pad plate"), M = reg.find("mural wall"), E = reg.find("hazard edge"), Gr = reg.find("grass");
                int ox = (int)px - 4, oz = (int)pz - 26;   // (south of the grass patch)
                for (int x = -3; x <= 10; x++) for (int z = -3; z <= 10; z++) { world->set(ox + x, gy, oz + z, Gr); for (int y = gy + 1; y < gy + 6; y++) world->set(ox + x, y, oz + z, AIR); }
                for (int x = 0; x < 6; x++) for (int z = 0; z < 6; z++) world->set(ox + x, gy, oz + z, P);
                for (int x = -1; x <= 6; x++) for (int z = -1; z <= 6; z++) {
                    if (x >= 0 && x < 6 && z >= 0 && z < 6) continue;
                    world->set(ox + x, gy, oz + z, E);
                    int t = z == -1 ? 0 : z == 6 ? 2 : x == 6 ? 3 : 1;   // the stripe along the pad's outer edge, each side turned its way
                    world->setOverlayTurns(ox + x, gy, oz + z, F_PY, t);
                }
                for (int x = 1; x <= 3; x++) for (int y = 1; y <= 3; y++) world->set(ox + x, gy + y, oz - 3, M);   // a 3 x 3 mural, its picture on the +Z side
                Log(std::string("multi blocks: pad ") + (P ? "ok" : "missing") + ", tiles from layer " + std::to_string(P ? reg.get(P).multiTex[F_PY] : 0) + ", texture array " + std::to_string(reg.layerSize()) + " px");
                waitLoaded();
                shotAt("multi_blocks_pad_and_mural", { ox + 3.0, gy + 9.0, oz + 12.0 }, { ox + 3.0, gy + 0.5, oz + 2.0 });
                shotAt("multi_blocks_pad_from_above", { ox + 3.0, gy + 13.0, oz + 3.5 }, { ox + 3.0, (double)gy, oz + 2.9 });
                {   // glow animations: a row of lamp blocks that blink, each at its own moment; a second row that pulses together
                    BlockId lampB = reg.find("lamp"); std::string lampTex = lampB ? reg.get(lampB).faces[F_PY] : "";
                    if (lampB && !lampTex.empty()) {
                        TexMaterial keep = materials.of(lampTex); bool had = materials.isSet(lampTex);
                        TexMaterial m = keep; if (m.glow <= 0) m.glow = 1; m.anim.kind = GlowAnim::Blink; m.anim.low = 0.05f; m.anim.outOfStep = true; materials.put(lampTex, m); matsDirty = true;
                        for (int k = 0; k < 10; k++) world->set(ox - 2 + k, gy + 1, oz + 8, lampB);
                        Log("glow animations: lamp texture " + lampTex + ", blink, out of step; the light of block 0 now " + std::to_string(glowAt(m.anim, GlowTime(), glowSeedOf(ox - 2, gy + 1, oz + 8))));
                        double keepT = animTime; float keepHour = settings.timeOfDay; settings.timeOfDay = 22.5f; envState.update(0, player.eye(), info.environment, info.zones, true);
                        animTime = 100.0; shotAt("glow_anim_lamps_blinking_out_of_step", { ox + 2.5, gy + 3.5, oz + 14.0 }, { ox + 2.5, gy + 1.0, oz + 8.0 });
                        animTime = 100.6; shotAt("glow_anim_lamps_a_moment_later", { ox + 2.5, gy + 3.5, oz + 14.0 }, { ox + 2.5, gy + 1.0, oz + 8.0 });
                        animTime = keepT; settings.timeOfDay = keepHour; envState.update(0, player.eye(), info.environment, info.zones, true); if (had) materials.put(lampTex, keep); else materials.reset(lampTex); matsDirty = true;
                        for (int k = 0; k < 10; k++) world->set(ox - 2 + k, gy + 1, oz + 8, AIR);
                    }
                }
            }
        }
        {   // cutscenes (before the editor shots: the run has a time limit)
            auto poseAt = [&](const DemoShot& sh) {
                V3 dlt = sh.target - sh.eye; double hz = std::sqrt(dlt.x * dlt.x + dlt.z * dlt.z);
                player.feet = { sh.eye.x, sh.eye.y - player.eyeH, sh.eye.z }; player.yaw = std::atan2(dlt.x, dlt.z); player.pitch = std::atan2(dlt.y, hz); player.vel = { 0, 0, 0 };
                settings.timeOfDay = sh.hour; info.environment = "temperate"; envState.update(0, player.eye(), info.environment, info.zones, true);
                weather.set(findWeather("partly_cloudy"), true); weather.autoChange = false; weather.wetness = 0; weather.puddles = 0; weather.snowCover = 0; weather.flash = 0; weather.boltAge = 99;
            };
            auto frames = [&](int k, const char* name) {
                for (int f = 0; f < k; f++) { FrameBody(1.0 / 60); if (f + 1 < k) { swap->Present(0, 0); retired.clear(); } waitLoaded(); }
                char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, name);
                SaveShot(std::string(path)); swap->Present(0, 0); retired.clear(); Log(std::string(path));
            };
            settings.timeOfDay = 14.5f; info.environment = "temperate"; info.zones.clear();
            // a ship of blocks flies in and lands on a pad, a figure (the test mannequin) drops out and walks off; bars, texts, a fade; then the editor
            bool mq = ImportModelFile(ExeDir() + "assets/examples/Mannequin.fbx");
            auto ground = [&](int x, int z) { for (int y = 60; y > -60; y--) { BlockId v = world->get(x, y, z); if (v != AIR && !reg.get(v).liquid) return y; } return 0; };
            int px = 112, pz = 44; player.feet = { px + 0.5, 40, pz - 20.0 }; waitLoaded();
            int gy = ground(px, pz) + 1;
            BlockId met = reg.find("metal"), cob = reg.find("cobblestone"), gls = reg.find("glass"), lmp = reg.find("lamp");
            for (int x = -6; x <= 6; x++) for (int z = -6; z <= 6; z++) { world->set(px + x, gy - 1, pz + z, std::abs(x) == 6 || std::abs(z) == 6 ? met : cob); for (int y = gy; y < gy + 8; y++) world->set(px + x, y, pz + z, AIR); }
            // the ship: a wedge of metal, a glass cockpit at the front (+Z), lamps for engines at the back
            for (int x = -3; x <= 3; x++) for (int z = -3; z <= 3; z++) world->set(px + x, gy + 1, pz + z, met);
            for (int z = -2; z <= 2; z++) { world->set(px - 2, gy, pz + z, met); world->set(px + 2, gy, pz + z, met); }
            for (int x = -2; x <= 2; x++) for (int z = -3; z <= 2; z++) world->set(px + x, gy + 2, pz + z, met);
            for (int x = -1; x <= 1; x++) { world->set(px + x, gy + 2, pz + 3, gls); world->set(px + x, gy + 3, pz + 2, gls); for (int z = -2; z <= 1; z++) world->set(px + x, gy + 3, pz + z, met); }
            world->set(px - 2, gy + 1, pz - 4, lmp); world->set(px + 2, gy + 1, pz - 4, lmp);
            selA = { px - 3, gy, pz - 4 }; selB = { px + 3, gy + 3, pz + 3 }; selStage = 2; MakeIntoObject("Gunship", true);
            V3 pad = objects.back().pos; std::string ship = objects.back().name; double top = pad.y + 4;
            Cutscene c; c.name = "Arrival"; c.length = 16; c.handOff = true;
            auto ck = [&](float t, V3 p, V3 look, float fov, bool ease = false, bool cut = false) {
                V3 d = look - p; CamKey k; k.t = t; k.pos = p; k.yaw = (float)(std::atan2(d.x, d.z) * 180 / 3.14159265358979); k.pitch = (float)(std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z)) * 180 / 3.14159265358979); k.fov = fov; k.ease = ease; k.cut = cut; c.cam.push_back(k); };
            CutActor sh; sh.name = "Gunship"; sh.object = ship;
            sh.keys = { { 0, pad + V3{ 45, 40, 70 }, 210 }, { 6, pad + V3{ 8, 10, 12 }, 200 }, { 9, pad + V3{ 0, 3.5, 0 }, 182 }, { 10.5f, pad, 180, true } };
            c.actors.push_back(sh);
            ck(0, pad + V3{ -26, 16, -18 }, pad + V3{ 45, 40, 70 }, 55, true); ck(6, pad + V3{ -16, 7, -12 }, pad + V3{ 8, 10, 12 }, 60);
            ck(10.5f, pad + V3{ -8, 1.4, -7 }, pad + V3{ 0, 1.5, 0 }, 62, true);
            ck(11, pad + V3{ 7, 5.5, -6 }, pad + V3{ 0, 4, 0 }, 55, true, true); ck(14, pad + V3{ 7.5, 3.5, -7.5 }, pad + V3{ 2, 1.5, -2 }, 55);
            CutActor sa; sa.name = "Samus"; sa.model = mq ? "Mannequin" : ""; sa.scale = 0.65f; sa.showFrom = 11.2f;
            V3 drop = pad + V3{ 0, 4, -1.5 }, land = pad + V3{ 4, 0, -1.5 }, walkTo = pad + V3{ 4, 0, -3.4 };
            sa.keys = { { 11.2f, drop, 90 }, { 12.3f, drop, 90 }, { 12.6f, pad + V3{ 2.4, 4.7, -1.5 }, 90 }, { 12.95f, land, 90, false, false }, { 14, land, 120, true }, { 14.6f, land, 180 }, { 16, walkTo, 180 } };
            sa.clips = { { 11.2f, 1.1f, "idle" }, { 12.3f, 0.65f, "fall" }, { 12.95f, 1.1f, "land" }, { 14.05f, 2, "walk" } };
            c.actors.push_back(sa);
            ck(16, walkTo + V3{ 0, 1.62, 0.25 }, walkTo + V3{ 0, 1.5, -6 }, 70, true);   // into her visor: the hand-off
            CutText rd; rd.t = 1; rd.length = 4.5f; rd.style = CutTextStyle::Readout; rd.text = "PLANET: UNCHARTED\nOUTPOST: ONLINE\nPHAZON: TRACE SIGNAL"; rd.typeSpeed = 25; c.texts.push_back(rd);
            CutText cm; cm.t = 7; cm.length = 3.2f; cm.style = CutTextStyle::Comms; cm.speaker = "Outpost Control"; cm.text = "Gunship, pad two is clear. Welcome, Hunter."; c.texts.push_back(cm);
            c.fades = { { 0, 1.2f, CutFadeKind::FromBlack } };
            c.events = { { 10.5f, { Do::Shake, "", "", 0.5f } }, { 10.5f, { Do::Particles, ship, "Smoke" } }, { 10.6f, { Do::FlagOn, "", "landed" } } };
            Cutscene v; v.name = "Look up"; v.view = CutView::Visor; v.length = 3; v.lookOnly = true; v.fromPlayer = true; v.blendOut = 0.6f;
            { CamKey k; k.t = 2; k.pitch = 35; k.yaw = 30; k.ease = true; v.cam.push_back(k); }
            v.texts = { { 0.5f, 2.4f, "Something moves above you...", "", CutTextStyle::Subtitle, 0 } };
            Cutscene sp; sp.name = "Space"; sp.length = 6; sp.letterbox = true;   // out in space: a planet, the ship; then burning in; then back to the world
            { CutSpace s1; s1.t = 0; s1.length = 3; s1.yaw = 40; s1.pitch = -4; s1.size = 16; s1.stars = 0.8f; s1.nebula = 0.4f; sp.space.push_back(s1);
              CutSpace s2 = s1; s2.t = 3; s2.length = 2; s2.pitch = -89.5f; s2.size = 70; s2.stars = 0.4f; sp.space.push_back(s2);
              CutActor ss; ss.name = "Gunship"; ss.object = ship;
              ss.keys = { { 0, pad + V3{ 4, 300, 6 }, 90 }, { 3, pad + V3{ 30, 300, 6 }, 90 }, { 3.01f, pad + V3{ 100, 300, 100 }, 90, false, true }, { 5, pad + V3{ 140, 292, 100 }, 90 }, { 5.01f, pad, 180, false, true } };
              sp.actors.push_back(ss);
              CutActor rock; rock.name = "Rock"; rock.model = mq ? "Mannequin" : ""; rock.scale = 2.5f; rock.showTo = 3; rock.keys = { { 0, pad + V3{ -4, 298, 14 }, 30 }, { 3, pad + V3{ -3, 298.3, 14 }, 60 } }; sp.actors.push_back(rock);
              { CamKey k; k.t = 0; k.pos = pad + V3{ -12, 302, -10 }; k.yaw = 40; k.pitch = -3; k.fov = 60; sp.cam.push_back(k); k.t = 3; k.pos = pad + V3{ -11, 302, -9 }; sp.cam.push_back(k); }
              { CamKey k; k.t = 3.01f; k.pos = pad + V3{ 100, 303, 86 }; k.yaw = 0; k.pitch = -6; k.fov = 55; k.cut = true; sp.cam.push_back(k); k.t = 5; k.pos = pad + V3{ 140, 295, 86 }; k.cut = false; sp.cam.push_back(k); }
              { CamKey k; k.t = 5.01f; k.pos = pad + V3{ -14, 6, -12 }; k.yaw = 50; k.pitch = -12; k.fov = 60; k.cut = true; sp.cam.push_back(k); k.t = 6; sp.cam.push_back(k); k.cut = false; }
              CutEffect fe; fe.t = 3; fe.length = 2; fe.actor = "Gunship"; fe.preset = "Re-entry fire"; fe.offset = { 0, 1.5, 0 }; fe.size = 1.2f; sp.effects.push_back(fe); }
            cutscenes = { c, v, sp };
            Log(std::string("cutscene test: the mannequin ") + (mq ? "imported" : "is missing") + ", the ship " + ship);
            StartPlay(false); loadingOn = false; bootOn = false; toastT = 0; player.feet = pad + V3{ -20, 0, -20 }; player.feet.y = gy;
            PlayCutscene("Arrival");
            auto at = [&](double t, int k, const char* name) { cutRun.t = t; cutRt.clear(); frames(k, name); };
            at(2.5, 2, "cutscene_orbit_readout");
            at(10.3, 2, "cutscene_landing_low_angle");
            at(15.2, 3, "cutscene_figure_walks");
            at(15.97, 3, "cutscene_hand_off");
            Log("after the cutscene: " + std::string(cutRun.on ? "still playing" : "over") + ", feet " + std::to_string(player.feet.x - walkTo.x) + " " + std::to_string(player.feet.y - walkTo.y) + " " + std::to_string(player.feet.z - walkTo.z)
                + ", flag landed " + (evRun.flags.count("landed") ? "on" : "off"));
            frames(2, "cutscene_after_hand_off");
            PlayCutscene("Space"); at(1.5, 3, "cutscene_space_planet_and_ship"); at(3.6, 30, "cutscene_space_reentry_fire"); at(5.4, 4, "cutscene_space_back_in_the_world");
            Log(std::string("space: ") + (spaceMode ? "still on" : "off") + ", air " + std::to_string(envState.now.atmosphere) + ", effects " + std::to_string(cutFx.size()) + " (" + std::to_string(cutFx.empty() ? 0 : cutFx[0].ps.size()) + " particles)");
            if (cutRun.on) EndCutscene();
            player.feet = pad + V3{ -10, 0, -10 }; player.feet.y = gy; player.yaw = 0.8; player.pitch = 0;
            PlayCutscene("Look up"); cutRun.t = 2.4; frames(2, "cutscene_visor_view");
            StopPlay(); plainView = false;
            cutsEdOpen = true; focusCutsEd = true; cutEd = 0; cutT = 12.6; CutSelect(2, 1, 2); cutLook = false;
            poseAt(DemoShot{ "c", pad + V3{ -22, 14, -26 }, pad + V3{ 2, 3, 2 }, 14.5f });
            frames(5, "cutscene_editor");
            cutLook = true; cutT = 10.3; frames(3, "cutscene_editor_through_the_camera");
            cutsEdOpen = false; cutLook = false; cutscenes.clear(); cutRt.clear();
            plainView = true;
        }
        {   // the editor around the world, then Play mode's HUD
            auto poseAt = [&](const DemoShot& sh) {
                V3 dlt = sh.target - sh.eye; double hz = std::sqrt(dlt.x * dlt.x + dlt.z * dlt.z);
                player.feet = { sh.eye.x, sh.eye.y - player.eyeH, sh.eye.z }; player.yaw = std::atan2(dlt.x, dlt.z); player.pitch = std::atan2(dlt.y, hz); player.vel = { 0, 0, 0 };
                settings.timeOfDay = sh.hour; info.environment = "temperate"; envState.update(0, player.eye(), info.environment, info.zones, true);
                weather.set(findWeather("partly_cloudy"), true); weather.autoChange = false; weather.wetness = 0; weather.puddles = 0; weather.snowCover = 0; weather.flash = 0; weather.boltAge = 99;
            };
            auto frames = [&](int k, const char* name) {
                for (int f = 0; f < k; f++) { FrameBody(1.0 / 60); if (f + 1 < k) { swap->Present(0, 0); retired.clear(); } waitLoaded(); }
                char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, name);
                SaveShot(std::string(path)); swap->Present(0, 0); retired.clear(); Log(std::string(path));
            };
            info.zones = { { "Space station", "space", { 9, 0, 9 }, { 14, 5, 14 } } };
            info.hasSpawn = true; info.spawn = { -3.5, 0, -5.5 }; info.spawnYaw = 0.6;
            game.name = "Screenshot Game";
            plainView = false; poseAt(demoShots()[0]);
            Select(Sel::Block, (int)reg.find("lamp")); assetKind = 0; assetCat.clear(); toastT = 0;
            frames(10, "editor");
            Select(Sel::Game); assetKind = 2; assetCat = "Slopes";
            frames(3, "editor_game_settings");
            {   // objects: build a little console from blocks, make it into an object, place copies (turned, bigger)
                auto ground = [&](int x, int z) { for (int y = 40; y > -40; y--) { BlockId v = world->get(x, y, z); if (v != AIR && !reg.get(v).liquid) return y; } return 0; };
                int gy = ground(36, 24) + 1;
                BlockId cob = reg.find("cobblestone"), met = reg.find("metal"), lmp = reg.find("lamp"), gls = reg.find("glass"), brk = reg.find("bricks");
                for (int x = 35; x <= 37; x++) for (int z = 24; z <= 25; z++) world->set(x, gy, z, cob);
                for (int x = 35; x <= 37; x++) { world->set(x, gy + 1, 25, met); world->set(x, gy + 2, 25, met); }
                world->set(36, gy + 1, 24, lmp); world->set(35, gy + 3, 25, gls); world->set(37, gy + 3, 25, gls);
                selA = { 34, gy, 23 }; selB = { 38, gy + 4, 26 }; selStage = 2; newModelName = "Console";
                MakeIntoObject("Console", true);
                WorldObject a = objects.back(); a.id = nextObjId++; a.name = UniqueObjectName("Console"); a.pos = { a.pos.x - 6, a.pos.y, a.pos.z + 1 }; a.yaw = 90; objects.push_back(a);
                WorldObject b = objects.back(); b.id = nextObjId++; b.name = "Big console"; b.folder = "Big things"; b.pos = { 45.5, (double)gy, 28 }; b.yaw = -30; b.scale = 2; objects.push_back(b);
                RebuildSolids();
                for (int y = gy; y < gy + 3; y++) for (int x = 30; x <= 31; x++) world->set(x, y, 30, brk);
                toolMode = true; toolSel = 2; sel = Sel::Object; selIndex = (int)objects.size() - 1; placing.clear(); assetKind = 3; assetCat.clear();
                poseAt(DemoShot{ "o", { 36.5, gy + 6.0, 13 }, { 39, gy + 1.5, 27 }, 14.0f });
                frames(6, "objects");
                toolSel = 1; selA = { 30, gy, 30 }; selB = { 31, gy + 2, 30 }; selStage = 2; sel = Sel::Selection; newModelName = "Brick pillar";
                frames(3, "selection_box");
                selStage = 0; toolMode = false; sel = Sel::World;
                // imported models: a Blockbench lamp post, an .obj rock, a glTF crystal
                for (auto& f : writeDemoModels(ExeDir() + "demo_models")) ImportModelFile(f);
                auto place = [&](const std::string& name, V3 pos, double yaw, double scale) { WorldObject o; o.id = nextObjId++; o.name = UniqueObjectName(name); o.model = name; o.pos = pos; o.yaw = yaw; o.scale = scale; objects.push_back(o); };
                place("Lamp post", { 33.5, (double)gy, 21.5 }, 0, 1.6); place("rock", { 41.5, (double)gy, 21.5 }, 20, 1); place("crystal", { 38.5, (double)gy, 20.5 }, 0, 1); place("crystal", { 39.6, (double)gy, 21.4 }, 30, 0.6);
                RebuildSolids();
                viewerModel = "Lamp post"; viewerOpen = true; viewerFit = true; viewerClip = -1; viewerYaw = 0.6f; viewerPitch = 0.3f; sel = Sel::Model; selModel = "Lamp post"; assetKind = 3; assetCat.clear(); placing.clear(); toastT = 0;
                frames(6, "model_viewer");
                viewerOpen = false; sel = Sel::Object; selIndex = (int)objects.size() - 3;
                // the door from Blockbench (FBX): in the viewer half open, and two of them in the world
                if (ImportModelFile(ExeDir() + "assets/examples/DOOR_01.fbx")) {
                    viewerFit = true; viewerYaw = -0.5f; viewerPitch = 0.25f; viewerClip = meshModels["DOOR_01"].findClip("open"); viewerLoop = false; viewerTime = 0.12f;
                    frames(1, "fbx_door_viewer_half_open");
                    viewerOpen = false; viewerClip = -1;
                    place("DOOR_01", { 35.5, (double)gy, 19.5 }, 0, 2.5); place("DOOR_01", { 31.5, (double)gy, 24.5 }, 90, 2);
                    RebuildSolids();
                }
                poseAt(DemoShot{ "i", { 37.5, gy + 3.5, 14 }, { 37.5, gy + 1.2, 22 }, 15.0f });
                frames(4, "imported_models");
                // doors: your door stretched to 2 x 3 (blue), 1 x 1 (purple, morph ball) and 4 x 2 (green)
                if (models.find("DOOR_01") || meshModels.count("DOOR_01")) {
                    auto door = [&](double x, double w, double h, uint32_t col) { WorldObject o; o.id = nextObjId++; o.model = "DOOR_01"; o.name = UniqueObjectName("Door"); MakeDoor(o);
                        o.pos = { x, (double)gy, 40 }; o.door.w = w; o.door.h = h; o.door.color = col; o.door.stayOpen = 5; objects.push_back(o); return o.id; };
                    uint32_t a = door(22, 2, 3, 0x3AA0FF), b = door(26.5, 1, 1, 0xB45AFF), c = door(31, 4, 2, 0x3AFF7A);
                    for (int x = 19; x <= 34; x++) for (int y = gy; y < gy + 4; y++) { bool hole = (x >= 21 && x <= 22 && y < gy + 3) || (x == 26 && y == gy) || (x >= 29 && x <= 32 && y < gy + 2); if (!hole) world->set(x, y, 41, reg.find("bricks")); }
                    RebuildSolids();
                    for (int i = 0; i < (int)objects.size(); i++) if (objects[i].id == a) { sel = Sel::Object; selIndex = i; }
                    toolMode = true; toolSel = 2; placing.clear();
                    poseAt(DemoShot{ "d", { 26.5, gy + 2.6, 31 }, { 26.5, gy + 1.3, 40 }, 15.5f });
                    frames(4, "doors_editor");
                    toolMode = false; sel = Sel::World;
                    StartPlay(false);
                    poseAt(DemoShot{ "d", { 25.5, gy + 1.7, 33 }, { 25.5, gy + 1.3, 40 }, 15.5f });
                    doorRt[a].shoot(0.3f, 0.6f); doorRt[a].t = 0.02f;
                    doorRt[c].state = DoorRuntime::Open; doorRt[c].t = 0;
                    { Shot sh; sh.pos = player.eye() + V3{ 0.4, -0.2, 2.0 }; sh.dir = { 0.07, -0.03, 1 }; this->shots.push_back(sh); }
                    play.health = game.player.maxHealth; toastT = 0;
                    frames(3, "doors_play");
                    StopPlay();
                }
                // your second door (parts inside moving parts): in the viewer mid-way, then in the world with the field on its parts and as sheets in front
                if (ImportModelFile(ExeDir() + "assets/examples/DOOR_02.fbx")) {
                    viewerModel = "DOOR_02"; viewerOpen = true; viewerFit = true; viewerYaw = -0.6f; viewerPitch = 0.25f; viewerClip = meshModels["DOOR_02"].findClip("open"); viewerLoop = false;
                    viewerTime = 0.62f; frames(1, "door2_viewer_turning");
                    viewerTime = 0.9f; frames(1, "door2_viewer_sliding_apart");
                    {   // back to rest, blended: caught part way (a slow crossfade, so the picture shows it), then the default
                        BlendSettings slow; slow.mode = BlendMode::Crossfade; slow.curve = BlendCurve::Smooth; slow.time = 1.2f; animBlends.byModel["DOOR_02"] = slow;
                        frames(1, "door2_viewer_open_before_blend");
                        viewerClip = -1; viewerPlayId++; frames(10, "door2_viewer_blending_back_to_rest");
                        Log(std::string("door blend: ") + (viewerBlend.busy() ? "still blending" : "already done") + " after 10 frames");
                        animBlends.byModel.erase("DOOR_02"); viewerBlend.reset();
                        viewerClip = meshModels["DOOR_02"].findClip("open"); viewerTime = 0.9f;
                    }
                    { PlayerRules keep = game.player; game.player.height = 1.2f; game.player.width = 0.5f; game.player.eyeHeight = 1.05f; game.player.ballSize = 0.75f; viewerClip = -1;
                      frames(1, "viewer_smaller_player_and_ball"); game.player = keep; }
                    viewerOpen = false; viewerClip = -1;
                    auto door2 = [&](double x, bool parts, uint32_t col) { WorldObject o; o.id = nextObjId++; o.model = "DOOR_02"; o.name = UniqueObjectName("Door"); MakeDoor(o);
                        o.pos = { x, (double)gy, 35.5 }; o.door.w = 2; o.door.h = 3; o.door.color = col; o.door.fieldOnParts = parts; o.door.stayOpen = 6; objects.push_back(o); return o.id; };
                    uint32_t p1 = door2(23, true, 0xFF8A3A), p2 = door2(28, false, 0x3AA0FF);
                    RebuildSolids();
                    StartPlay(false);
                    poseAt(DemoShot{ "d", { 25.5, gy + 2.2, 29.5 }, { 25.5, gy + 1.4, 35.5 }, 15.5f });
                    play.health = game.player.maxHealth; toastT = 0;
                    frames(3, "door2_fields_parts_and_sheets");
                    doorRt[p1].shoot(0.5f, 0.5f); doorRt[p2].shoot(0.5f, 0.5f);
                    for (int k = 0; k < 40; k++) { FrameBody(1.0 / 60); swap->Present(0, 0); retired.clear(); }
                    frames(1, "door2_opening_in_play");
                    StopPlay();
                }
                {   // platforms: an elevator built from blocks, and three floating platforms going round a loop
                    auto groundAt = [&](int x, int z) { for (int y = 40; y > -40; y--) { BlockId v = world->get(x, y, z); if (v != AIR && !reg.get(v).liquid) return y; } return 0; };
                    int g2 = groundAt(3, -26) + 1;
                    BlockId met = reg.find("metal"), cob = reg.find("cobblestone");
                    for (int x = 2; x <= 4; x++) for (int z = -27; z <= -25; z++) world->set(x, g2, z, (x == 3 && z == -26) ? met : cob);
                    selA = { 2, g2, -27 }; selB = { 4, g2, -25 }; selStage = 2; MakeIntoObject("Lift", true);
                    WorldObject& lift = objects.back(); MakePlatform(lift); lift.platform.points = { { 0, 0, 0 }, { 0, 6, 0 } }; lift.platform.trigger = PathTrigger::StandOn; lift.platform.wait = 0.4f; lift.platform.comeBack = 6; lift.platform.speed = 3;
                    uint32_t liftId = lift.id;
                    for (int x = 10; x <= 11; x++) for (int z = -27; z <= -26; z++) world->set(x, g2 + 3, z, met);
                    selA = { 10, g2 + 3, -27 }; selB = { 11, g2 + 3, -26 }; selStage = 2; MakeIntoObject("Floater", true);
                    WorldObject& fl = objects.back(); MakePlatform(fl); fl.platform.points = { { 0, 0, 0 }, { 7, 0, 0 }, { 7, 2, 7 }, { 0, 2, 7 } }; fl.platform.mode = PathMode::Loop; fl.platform.copies = 3; fl.platform.speed = 2; fl.platform.wait = 0;
                    RebuildSolids(); selStage = 0;
                    toolMode = true; toolSel = 3; sel = Sel::Object; selIndex = (int)objects.size() - 1;
                    poseAt(DemoShot{ "p", { 7, g2 + 7.5, -40 }, { 9, g2 + 2.5, -24 }, 15.5f });
                    frames(4, "platforms_editor");
                    toolMode = false; sel = Sel::World;
                    StartPlay(false);
                    for (auto& o : objects) if (o.id == liftId) { player.feet = { o.pos.x, g2 + 1.0, o.pos.z }; }
                    { V3 e = player.feet; e.y += player.eyeH; poseAt(DemoShot{ "p", e, { e.x + 8, e.y + 1.0, e.z + 2 }, 15.5f }); player.feet.y = g2 + 1.0; }
                    play.health = game.player.maxHealth; toastT = 0;
                    frames(45, "platforms_play_riding_the_lift");
                    Log("lift ride: feet at " + std::to_string(player.feet.y - g2) + " blocks above the ground");
                    StopPlay();
                }
                {   // pickups, a checkpoint, a teleporter and a trigger zone
                    auto groundAt = [&](int x, int z) { for (int y = 40; y > -40; y--) { BlockId v = world->get(x, y, z); if (v != AIR && !reg.get(v).liquid) return y; } return 0; };
                    int g3 = groundAt(-10, -16) + 1;
                    auto add = [&](const char* model, V3 pos) { WorldObject o; o.id = nextObjId++; o.model = model; ApplyPreset(o); o.name = UniqueObjectName(PresetName(o)); o.pos = pos; objects.push_back(o); return (int)objects.size() - 1; };
                    add("@health", { -13.5, (double)g3, -15.5 }); add("@key", { -11.5, (double)g3, -15.5 }); add("@gem", { -9.5, (double)g3, -15.5 }); add("@gem", { -8.5, (double)g3, -15.5 });
                    add("@checkpoint", { -14.5, (double)g3, -19.5 });
                    int tp = add("@teleporter", { -6.5, (double)g3, -19.5 }); objects[tp].teleport.world = "Level 1";
                    int zn = add("@zone", { -10.5, (double)g3, -12.5 }); objects[zn].size = { 5, 3, 2 }; objects[zn].trigger.text = "Welcome to the test level!";
                    RebuildSolids();
                    toolMode = true; toolSel = 2; sel = Sel::Object; selIndex = zn;
                    poseAt(DemoShot{ "h", { -10, g3 + 4.5, -28 }, { -10, g3 + 0.5, -14 }, 15.5f });
                    frames(4, "pickups_editor");
                    toolMode = false; sel = Sel::World;
                    StartPlay(false);
                    poseAt(DemoShot{ "h", { -10.5, g3 + 1.62, -22 }, { -10.5, g3 + 0.6, -15 }, 15.5f });
                    inv.keys.insert("Red key"); inv.counts["Gem"] = 2; Message("Welcome to the test level!"); play.health = game.player.maxHealth * 0.7f; toastT = 0;
                    frames(3, "pickups_play");
                    StopPlay();
                }
                {   // lights and particles at dusk: a campfire (fire, smoke, embers, its own light), sparks off a machine, a steam vent, magic, a blue spotlight, a pulsing pink light
                    auto groundAt = [&](int x, int z) { for (int y = 40; y > -40; y--) { BlockId v = world->get(x, y, z); if (v != AIR && !reg.get(v).liquid) return y; } return 0; };
                    int g4 = groundAt(-11, -36) + 1;
                    BlockId brk = reg.find("bricks"), met = reg.find("metal"), cob = reg.find("cobblestone");
                    for (int x = -17; x <= -5; x++) for (int y = g4; y < g4 + 4; y++) world->set(x, y, -31, brk);   // a wall behind
                    for (int x = -11; x <= -10; x++) world->set(x, g4, -34, cob);
                    world->set(-14, g4, -33, met); world->set(-14, g4 + 1, -33, met);
                    auto fxObj = [&](const char* model, V3 pos) { WorldObject o; o.id = nextObjId++; o.model = model; ApplyPreset(o); o.name = UniqueObjectName(PresetName(o)); o.pos = pos; objects.push_back(o); return (int)objects.size() - 1; };
                    int fire = fxObj("@emitter", { -10.5, (double)g4 + 1, -33.5 });
                    int smoke = fxObj("@emitter", { -10.5, (double)g4 + 2.2, -33.5 }); objects[smoke].particles = particlePreset("Smoke");
                    int emb = fxObj("@emitter", { -10.5, (double)g4 + 1, -33.5 }); objects[emb].particles = particlePreset("Embers");
                    int spk = fxObj("@emitter", { -14.5, (double)g4 + 2, -33.5 }); objects[spk].particles = particlePreset("Sparks"); objects[spk].particles.burstEvery = 0.5f; objects[spk].particles.dir = { 0.3, 1, 0.6 };
                    int st = fxObj("@emitter", { -7.5, (double)g4, -33.5 }); objects[st].particles = particlePreset("Steam");
                    int mg = fxObj("@emitter", { -16, (double)g4 + 1, -34.5 }); objects[mg].particles = particlePreset("Magic");
                    int sp = fxObj("@light", { -6.5, (double)g4 + 3.5, -36 }); objects[sp].light.type = LightType::Spot; objects[sp].light.color = 0x60A0FF; objects[sp].light.intensity = 4; objects[sp].light.range = 12; objects[sp].light.cone = 25; objects[sp].light.tilt = 35; objects[sp].yaw = 0;
                    int pl = fxObj("@light", { -16.5, (double)g4 + 2.5, -33 }); objects[pl].light.color = 0xFF60C0; objects[pl].light.flicker = Flicker::Pulse; objects[pl].light.range = 7;
                    RebuildSolids();
                    sel = Sel::Object; selIndex = fire; toolMode = false;
                    poseAt(DemoShot{ "l", { -11, g4 + 2.6, -44 }, { -11, g4 + 1.2, -32 }, 19.8f });
                    frames(60, "lights_and_particles");
                    (void)smoke; (void)emb; (void)st; (void)mg; (void)sp; (void)pl;
                    StartPlay(false);
                    poseAt(DemoShot{ "l", { -9.5, g4 + 1.62, -40 }, { -14, g4 + 1.4, -31.2 }, 19.8f });
                    { Shot sh; sh.pos = player.eye() + player.forward() * 0.6; sh.dir = player.forward(); this->shots.push_back(sh); }
                    play.health = game.player.maxHealth; toastT = 0;
                    frames(12, "beam_impact_sparks");
                    StopPlay(); sel = Sel::World;
                    // G3 event cards: the hall lights are off at the start and come on (with a burst of magic) when you walk into the zone
                    objects[sp].name = "Hall light"; objects[pl].name = "Hall light"; objects[fire].name = "Campfire";
                    int hz = fxObj("@zone", { -10.5, (double)g4, -37.5 }); objects[hz].name = "Hall"; objects[hz].trigger.text.clear(); objects[hz].size = { 6, 3, 3 };
                    events.clear();
                    { EventCard c; c.name = "Dark at the start"; c.when = { When::GameStarts }; c.dos = { { Do::LightOff, "Hall light" }, { Do::LightOff, "Campfire" } }; events.push_back(c); }
                    { EventCard c; c.name = "The hall wakes up"; c.when = { When::EnterZone, "Hall" }; c.once = true;
                      c.dos = { { Do::Message, "", "The hall wakes up...", 3 }, { Do::LightOn, "Hall light" }, { Do::Particles, "Hall light", "Magic" }, { Do::Wait, "", "", 0.5f }, { Do::LightOn, "Campfire" } }; events.push_back(c); }
                    { EventCard c; c.name = "Collect 3 gems"; c.when = { When::CountReaches, "Gem", 3 }; c.ifs = { { If::HasKey, "Red key" } };
                      c.dos = { { Do::OpenDoor, FirstName("door") }, { Do::Message, "", "A door opened somewhere", 3 }, { Do::FlagOn, "", "gems-done" } }; events.push_back(c); }
                    events.push_back(Template(2));
                    RebuildSolids();
                    focusEvents = true; evSel = 1; sel = Sel::Object; selIndex = hz;
                    poseAt(DemoShot{ "e", { -11, g4 + 4.6, -48 }, { -11, g4 + 0.8, -33 }, 19.8f });
                    frames(6, "events_editor");
                    evShotPose = 1; frames(4, "events_panel_wide");
                    evShotPose = 2; frames(2, "events_panel_docked_again");
                    StartPlay(false);
                    poseAt(DemoShot{ "e", { -10.5, g4 + 1.62, -44 }, { -12, g4 + 1.4, -31.2 }, 19.8f });
                    play.health = game.player.maxHealth; toastT = 0;
                    frames(20, "events_play_dark");
                    player.feet = { -10.5, (double)g4, -38 };
                    { V3 e = player.feet; e.y += player.eyeH; poseAt(DemoShot{ "e", e, { -12, g4 + 1.4, -31.2 }, 19.8f }); player.feet = { -10.5, (double)g4, -38 }; }
                    frames(50, "events_play_lights_on");
                    Log("event cards: 'hall wakes up' ran " + std::to_string(evRun.firedCount(1)) + " time(s), lights off: " + std::to_string(evOff.size()));
                    StopPlay(); sel = Sel::World; focusAssets = true;
                }
                sel = Sel::World;
            }
            {   // folders you make: textures in Nature/Ground, models in Doors, objects in Level 1/Doors (in the Outliner)
                assetFolders.textures.add("Nature/Ground"); assetFolders.textures.add("Building");
                for (const char* t : { "dirt", "grass_top", "grass_side", "sand" }) assetFolders.textureIn[t] = "Nature/Ground";
                for (const char* t : { "bricks", "stone", "planks" }) assetFolders.textureIn[t] = "Building";
                assetFolders.models.add("Doors/Big ones"); for (const std::string& m : AllModelNames()) if (m.rfind("DOOR", 0) == 0) assetFolders.modelIn[m] = "Doors/Big ones";
                for (auto& o : objects) if (o.kind == ObjKind::Door) o.folder = "Level 1/Doors"; assetFolders.objects.add("Level 1/Doors");
                SaveAssetFolders(); sel = Sel::World; focusAssets = true; assetKind = 1; assetCat = "Nature";
                frames(3, "asset_folders_textures");
                assetKind = 3; assetCat = "Doors"; frames(2, "asset_folders_models");
                Log("folders: " + std::to_string(assetFolders.textures.paths.size()) + " texture folders, " + std::to_string(TextureFolders().count("Nature")) + " textures in Nature");
                assetKind = 0; assetCat.clear();
            }
            {   // the Player editor (HUD): the example visor with two struts (one a mirrored copy), then in Play mode, then while turning (the sway)
                hud = defaultHud(); playerEdOpen = true; focusPlayerEd = true; hudSel = 1; hudPlane = 0; sel = Sel::World;
                poseAt(demoShots()[1]);
                frames(8, "player_editor_hud");
                hudSel = 3; hudPart = 1; hudOrbYaw = 3.6f; hudOrbPitch = 0.25f; hudOrbDist = 2.6f;
                frames(3, "player_editor_mirrored_strut");
                hudSel = 2; hudPlane = 0; hudEl = 2; hudWiggle = 0.25;
                frames(3, "player_editor_element_and_wiggle");
                playerEdOpen = false;
                StartPlay(false); poseAt(demoShots()[1]);
                inv.counts["Missile"] = 25; play.health = game.player.maxHealth * 0.76f; toastT = 0;
                hudSway.reset(); prevPlayYaw = player.yaw; prevPlayPitch = player.pitch;
                frames(4, "hud_play");
                for (int mode = 0; mode < 3; mode++) {   // shadow edges: sharp, smooth, soft like sunlight
                    settings.shadowSoft = mode; const char* nm[] = { "shadows_sharp", "shadows_smooth", "shadows_soft_like_sunlight" };
                    hud.planes[0].visible = false; frames(2, nm[mode]); hud.planes[0].visible = true;
                }
                settings.shadowSoft = 2;
                for (int k = 0; k < 6; k++) { player.yaw += 0.06; FrameBody(1.0 / 60); swap->Present(0, 0); retired.clear(); }
                Log("HUD sway while turning: " + std::to_string(hudSway.yaw) + " degrees");
                frames(1, "hud_play_turning_sway");
                StopPlay(); hud = HudLayout{}; SaveHud(); hudSway.reset();
            }
            {   // weapons: the Weapons tab (the cannon and its three points), then in Play mode: the Power Beam, a missile, the Wave Beam
                hud = defaultHud(); weapons = defaultWeapons(); playerEdOpen = true; focusPlayerEd = true; selectWeaponsTab = true; weapSel = 0; weapPoint = 1;
                poseAt(demoShots()[1]);
                frames(8, "weapons_tab");
                weapPoint = 2; weapYaw = 1.2f; frames(2, "weapons_tab_emitter"); scrollToBeamSounds = true; frames(3, "weapons_tab_sounds");
                selectBodyTab = true; frames(3, "player_body_tab"); selectItemsTab = true; frames(3, "player_items_tab"); selectWeaponsTab = true; frames(2, "back_to_weapons_2");
                {   // sounds: a few made-up WAVs in the project, on the player and on the Power Beam's timelines
                    std::error_code ec; fs::create_directories(fs::u8path(SoundsDir()), ec);
                    auto tone = [&](const char* name, float secs, float f0, float f1, float noise) {
                        WavData w; w.channels = 1; w.rate = 22050; int n = (int)(secs * w.rate); uint32_t r = 99; double ph = 0;
                        for (int i = 0; i < n; i++) { float t = (float)i / n, f = f0 + (f1 - f0) * t; ph += 6.2831853 * f / w.rate; r = r * 1664525u + 1013904223u;
                            float env = std::min(1.f, t * 40) * (1 - t); w.samples.push_back(env * ((1 - noise) * (float)std::sin(ph) + noise * (((r >> 9) & 0xFFFF) / 32768.f - 1)) * 0.6f); }
                        std::vector<uint8_t> b = wavBytes(w); std::ofstream f(fs::u8path(SoundsDir() + "/" + name), std::ios::binary); f.write((const char*)b.data(), (std::streamsize)b.size());
                    };
                    tone("beam zap.wav", 0.25f, 1600, 300, 0.1f); tone("charge hum.wav", 1.4f, 150, 900, 0.05f); tone("charged blast.wav", 0.7f, 500, 60, 0.5f);
                    tone("missile launch.wav", 0.9f, 220, 90, 0.7f); tone("missile click.wav", 0.12f, 900, 700, 0.3f); tone("step.wav", 0.09f, 120, 80, 0.8f); tone("jump.wav", 0.2f, 300, 600, 0.3f); tone("land.wav", 0.3f, 90, 40, 0.8f); tone("ball roll.wav", 1.0f, 70, 70, 0.4f); tone("ball bounce.wav", 0.15f, 400, 200, 0.5f);
                    soundCache.clear();
                    Beam& pb = weapons.beams[0];
                    { SoundClip c; c.sound.file = "beam zap.wav"; pb.timelines[Beam::Fire].sounds = { c }; }
                    { SoundClip c; c.sound.file = "charge hum.wav"; c.sound.pitchVar = 0; pb.timelines[Beam::Charging].sounds = { c }; }
                    { SoundClip c; c.sound.file = "charged blast.wav"; pb.timelines[Beam::Charged].sounds = { c }; }
                    { Timeline& t = pb.timelines[Beam::MissileShot]; t.shotAt = 0.18f; SoundClip a; a.sound.file = "missile click.wav"; a.at = 0; SoundClip b2; b2.sound.file = "missile launch.wav"; b2.at = 0.18f; b2.sound.trimStart = 0.05f; b2.sound.length = 0.6f; t.sounds = { a, b2 }; }
                    { SoundUse a; a.file = "step.wav"; a.pitchVar = 0.12f; SoundUse b3 = a; b3.pitch = 0.9f; playerSounds.step.sounds = { a, b3 }; SoundUse j; j.file = "jump.wav"; playerSounds.jump.sounds = { j }; SoundUse l; l.file = "land.wav"; playerSounds.land.sounds = { l };
                      SoundUse r; r.file = "ball roll.wav"; r.pitchVar = 0; playerSounds.roll.sounds = { r }; SoundUse bb; bb.file = "ball bounce.wav"; playerSounds.ballLand.sounds = { bb }; }
                    weapTimelineView = true; tlKind = Beam::MissileShot; tlSel = 1; weapPoint = 1; weapYaw = 2.3f;
                    frames(3, "weapons_timeline");
                    weapTimelineView = false; selectSoundsTab = true;
                    frames(3, "player_sounds_tab");
                    scrollToRoll = true; frames(3, "player_sounds_morph_ball");
                    selectWeaponsTab = true; frames(1, "back_to_weapons");
                    weapMis = 1; frames(3, "weapons_missile_kind"); weapMis = -1;
                }
                playerEdOpen = false;
                StartPlay(false); poseAt(demoShots()[1]); hudSway.reset(); prevPlayYaw = player.yaw; prevPlayPitch = player.pitch; play.health = game.player.maxHealth; toastT = 0;
                frames(3, "weapons_play_cannon");
                auto run = [&](int n) { for (int k = 0; k < n; k++) { FrameBody(1.0 / 60); swap->Present(0, 0); retired.clear(); } };
                LaunchShot(weapons.beams[0], 0, nullptr); PlayCannonClip(weapons.beams[0].fireClip); firedPending += 1; run(3); LaunchShot(weapons.beams[0], 0, nullptr); firedPending += 1; run(4);
                frames(1, "weapons_power_beam");
                run(40); inv.counts["Missile"]--; LaunchShot(weapons.beams[0], 0, &weapons.missileTypes[0]); PlayCannonClip(weapons.beams[0].missileClip); firedPending += 2.5f; run(5);
                frames(1, "weapons_missile");
                run(40); inv.keys.insert("Super Missile"); inv.counts["Missile"] = 20; weapState.missile = 1; weapState.cooldown = 0; weapState.animLeft = 0;
                { int before = inv.counts["Missile"]; missilePrev = false; forceMissile = true; run(1); forceMissile = false; run(1);
                  Log("super missile: " + std::to_string(before - inv.counts["Missile"]) + " missiles used, kind " + weapons.missileTypes[weapState.missile].name); }
                run(7); frames(1, "weapons_super_missile");
                run(30); frames(1, "weapons_super_missile_hit");
                weapState.missile = 0;
                run(40); weapState.current = 1; LaunchShot(weapons.beams[1], 1, nullptr); firedPending += 1; run(6); LaunchShot(weapons.beams[1], 1, nullptr); firedPending += 1; run(3);
                frames(1, "weapons_wave_beam");
                {   // quick taps (with a slow firing animation and waiting off): every tap is a shot, none waits for the animation
                    run(40); weapState.current = 0; Beam& b0 = weapons.beams[0]; bool keepWait = b0.waitForAnim; b0.waitForAnim = false;
                    int before = shotsLaunched; holdBeam = false; run(2);
                    for (int k = 0; k < 4; k++) { holdBeam = true; run(1); holdBeam = false; run(14); }   // a tap every quarter second (the rate allows 5 a second)
                    Log("quick taps: " + std::to_string(shotsLaunched - before) + " shots from 4 taps");
                    {   // items found: the rules change (2 Energy Tanks, the Space Jump Boots, the Gravity Suit)
                        inv.counts["Energy Tank"] = 2; inv.keys.insert("Space Jump Boots"); inv.keys.insert("Gravity Suit"); UpdateItemRules();
                        char ib[200]; snprintf(ib, sizeof ib, "items: health %.0f, air jumps %d, damage taken x%.2f, free in water %d", playRules.maxHealth, playRules.airJumps, playRules.damageTaken, (int)playRules.freeInLiquid); Log(ib);
                        inv.counts.erase("Energy Tank"); inv.keys.erase("Space Jump Boots"); inv.keys.erase("Gravity Suit"); UpdateItemRules();
                    }
                    b0.waitForAnim = keepWait; run(20);
                }
                run(40); weapState.current = 0; holdBeam = true; run(80);
                frames(1, "weapons_charging");
                Log("charge: " + std::to_string(weapState.charge) + (chargedOn ? ", full: the charging sound stopped, 'done' and the charged loop started" : ", NOT full yet"));
                holdBeam = false; run(5);
                frames(1, "weapons_charged_shot");
                run(40); weapons.aimMode = 1; freeAim.x = 0.55f; freeAim.y = 0.3f; run(20);   // free aim: the cursor up and to the right, the cannon turns to it
                LaunchShot(weapons.beams[0], 0, nullptr); firedPending += 1; run(5);
                frames(1, "weapons_free_aim");
                Log("free aim: cannon turned " + std::to_string(aimYaw) + " / " + std::to_string(aimPitch) + " degrees; sounds " + (audioOk ? "on" : "off (no device)"));
                weapons.aimMode = 0;
                {   // close-ups in the open air: shots held still in front of the camera (movement is off here, so nothing falls)
                    V3 keepF = player.feet; double ky = player.yaw, kp = player.pitch;
                    this->shots.clear(); spheres.clear(); player.feet.y += 7; player.yaw += 1.1; player.pitch = -0.12; hudSway.reset(); run(2);
                    V3 e = player.eye(), f = player.forward(), r = Norm(cross({ 0, 1, 0 }, f)), u = cross(f, r);
                    auto still = [&](int bi, int mi, bool charged, V3 at, V3 dir) {
                        Shot sh; sh.pos = at; sh.dir = Norm(dir); sh.speed = 0; sh.beam = bi; sh.charged = charged;
                        if (mi >= 0) { const MissileType& m = weapons.missileTypes[mi]; sh.mtype = mi; sh.missile = true; sh.size = m.size; sh.tint = m.color; }
                        else { const Beam& b = weapons.beams[bi]; sh.orb = true; sh.size = b.size * (charged ? b.chargeSize : 1.f); sh.tint = b.color; }
                        sh.color = Linear(sh.tint) * (charged ? 6.0 : 3.0); sh.trail.s.rate = 0; sh.trail.s.burst = 0; this->shots.push_back(sh);
                    };
                    still(0, -1, false, e + f * 1.3 - r * 0.32 - u * 0.05, f); still(1, -1, false, e + f * 1.9 + r * 0.05 + u * 0.1, f); still(0, -1, true, e + f * 2.6 + r * 0.75 + u * 0.05, f);
                    run(1); frames(2, "beam_orbs_closeup");
                    this->shots.clear();
                    still(0, 0, false, e + f * 1.25 - r * 0.35 + u * 0.08, r * 1.0 + f * 0.35); still(0, 1, false, e + f * 1.9 + r * 0.25 - u * 0.05, r * 1.0 - f * 0.25);
                    run(1); frames(2, "missile_models_closeup");
                    this->shots.clear();
                    AddSphere(e + f * 7 - r * 1.5, 4.5f, 0xFF8A3A, 1.4f); AddSphere(e + f * 9 + r * 3, 3.5f, 0x60FF70, 1.4f); run(14);
                    frames(1, "impact_sphere_plasma");
                    spheres.clear(); player.feet = keepF; player.yaw = ky; player.pitch = kp; hudSway.reset(); run(2);
                }
                weapons.switchMode = 2; paused = true; Capture(false); frames(2, "pause_menu_pick_beam"); paused = false; weapons.switchMode = 0;
                weapons.switchMode = 1; inv.keys.insert("Wave Beam"); run(2); Log(std::string("no switching: using the ") + weapons.beams[weapState.current].name + " (the best one owned)"); weapons.switchMode = 0;
                Log("weapons: " + std::to_string(shots.size()) + " shots flying, missiles left " + std::to_string(inv.counts["Missile"]));
                StopPlay(); hud = HudLayout{}; weapons = WeaponSet{}; SaveHud();
            }
            {   // a texture's material, next to the texture list
                BlockId mb = reg.find("metal"); matTex = mb ? reg.get(mb).faces[0] : std::string("stone");
                inventory = true; selectTexturesTab = true; frames(2, "textures_material"); selectTexturesTab = false; frames(1, "textures_material_settled");
                Log("material of " + matTex + ": metal " + std::to_string(materials.of(matTex).metal) + ", shiny " + std::to_string(materials.of(matTex).shine));
                inventory = false; matTex.clear();
            }
            {   // breakable blocks, the morph ball and bombs: mark a little wall in the editor, then roll up to it and bomb it
                poseAt(demoShots()[1]);
                V3 e = player.eye(), fw = player.forward(); fw.y = 0; fw = Norm(fw); V3 side = Norm(cross({ 0, 1, 0 }, fw));
                int sx = (int)std::lround(side.x), sz = (int)std::lround(side.z);
                int gx = (int)std::floor(e.x + fw.x * 4.5), gz = (int)std::floor(e.z + fw.z * 4.5), gyy = (int)std::floor(e.y);
                while (gyy > e.y - 12 && world->get(gx, gyy - 1, gz) == AIR) gyy--;
                BlockId stone = reg.find("stone");
                for (int i = -1; i <= 1; i++) for (int j = 0; j < 2; j++) { world->set(gx + sx * i, gyy + j, gz + sz * i, stone); breakables.mark(gx + sx * i, gyy + j, gz + sz * i, i == 0 && j == 0 ? "Bomb" : j == 1 ? "" : "Missile"); }
                world->set(gx + sx * 2, gyy, gz + sz * 2, stone);   // one more that is not marked
                toolMode = true; toolSel = 4; sel = Sel::Tool; breakTool = "Bomb";
                frames(6, "breakable_tool");
                toolMode = false; sel = Sel::World;
                StartPlay(false); poseAt(demoShots()[1]); play.health = game.player.maxHealth; toastT = 0;
                player.feet = { gx + 0.5 - fw.x * 1.0, (double)gyy, gz + 0.5 - fw.z * 1.0 }; player.vel = { 0, 0, 0 }; player.pitch = -0.25;
                auto run = [&](int n) { for (int k = 0; k < n; k++) { FrameBody(1.0 / 60); swap->Present(0, 0); retired.clear(); } };
                OnKey('C', false); run(30);   // the real key, the way a player presses it
                Log(std::string("C key in play mode: ") + (player.ball ? "rolled up" : "NOT rolled up"));
                { V3 keep = player.feet; int before = rollTests; std::string why;   // a little roll backwards (away from the walls), to check the rolling loop wants to play
                  bool cap = captured; captured = true; run(10); before = rollTests;   // movement only runs with the mouse captured (as when really playing); settle on the ground first
                  player.vel.x = -fw.x * 5.0; player.vel.z = -fw.z * 5.0;
                  for (int k = 0; k < 4; k++) { run(1);
                      char b[96]; snprintf(b, sizeof b, " [speed %.2f ground %d ball %d paused %d]", std::sqrt(player.vel.x * player.vel.x + player.vel.z * player.vel.z), (int)player.onGround, (int)player.ball, (int)paused); why += b; }
                  Log("roll loop wanted on " + std::to_string(rollTests - before) + " of 4 rolling frame(s)" + why); captured = cap; player.feet = keep; player.vel = { 0, 0, 0 }; run(10); }
                frames(1, "morph_ball");
                holdBeam = true; run(2); holdBeam = false; run(25);
                frames(1, "bomb_laid");
                run(30);
                frames(1, "bomb_went_off");
                run(6); frames(1, "bomb_impact_sphere_growing");
                run(30); ToggleBall(); run(10); AddSphere(player.eye() + fw * 4.5 + V3{ 0, -0.3, 0 }, 3.5f, 0xFF8A3A, 0.55f); run(9);
                frames(1, "impact_sphere_missile_size");
                ToggleBall();
                Log("bomb: " + std::to_string(broken.size()) + " block(s) broken, ball " + (player.ball ? "rolled up" : "standing"));
                ToggleBall(); StopPlay();
                for (int i = -1; i <= 2; i++) for (int j = 0; j < 2; j++) { world->set(gx + sx * i, gyy + j, gz + sz * i, AIR); breakables.unmark(gx + sx * i, gyy + j, gz + sz * i); }
            }
            {   // tools: sculpt a little landscape with the terrain brush, then show it with the brush options open
                auto ground = [&](int x, int z) { for (int y = 40; y > -40; y--) { BlockId v = world->get(x, y, z); if (v != AIR && !reg.get(v).liquid) return y; } return 0; };
                int gy = ground(-34, 26); BrushStroke st;
                auto dab = [&](BrushShape sh, BrushOp op, int r, float strength, I3 c, BlockId mat, int fy, int times) {
                    BrushSettings b; b.shape = sh; b.op = op; b.radius = r; b.height = 3; b.strength = strength;
                    for (int k = 0; k < times; k++) st.apply(*world, brushEdits(*world, b, c, mat, fy, 3 + k));
                };
                dab(BrushShape::Sphere, BrushOp::Raise, 7, 1, { -36, gy, 30 }, AIR, 0, 6);
                dab(BrushShape::Sphere, BrushOp::Smooth, 8, 0.6f, { -36, ground(-36, 30), 30 }, AIR, 0, 2);
                dab(BrushShape::Dome, BrushOp::Paint, 3, 0, { -36, ground(-36, 30), 30 }, reg.find("cobblestone"), 0, 1);
                dab(BrushShape::Sphere, BrushOp::Roughen, 4, 1, { -40, ground(-40, 34), 34 }, reg.find("stone"), 0, 1);
                dab(BrushShape::Sphere, BrushOp::Paint, 6, 0, { -24, gy, 22 }, reg.find("sand"), 0, 1);
                dab(BrushShape::Sphere, BrushOp::Remove, 4, 0, { -24, gy, 22 }, AIR, 0, 1);
                dab(BrushShape::Cylinder, BrushOp::Fill, 4, 0, { -24, gy - 1, 22 }, reg.find("water"), gy - 1, 1);
                history.push(st.finish());
                toolMode = true; toolSel = 0; sel = Sel::Tool; brush = BrushSettings{}; brush.radius = 5;
                poseAt(DemoShot{ "t", { -27.5, gy + 9.0, 9.5 }, { -32, (double)gy, 28 }, 15.5f });
                frames(6, "terrain_tools");
                brushMenu = true; frames(3, "terrain_brush_options");
                brushMenu = false; toolMode = false; sel = Sel::World;
            }
            {   // the map: look around a little (what you see goes on the map), then a Map Station wakes its camera; the hologram after each
                const WorldObject* d0 = nullptr; for (const WorldObject& o : objects) if (o.kind == ObjKind::Door) { d0 = &o; break; }
                V3 base = d0 ? d0->pos : V3{ 26, 0, 40 };
                DemoShot look{ "m", { base.x + 3, base.y + player.eyeH, base.z - 11 }, { base.x + 3, base.y + 1.2, base.z }, 15.5f };
                HudLayout keepHud0 = hud; hud = defaultHud();   // the starter visor: it stays on the map screen (its frame, energy, helmet struts)
                WorldObject cam; cam.id = nextObjId++; cam.model = "@map-camera"; ApplyPreset(cam); cam.name = UniqueObjectName("Map camera"); cam.pos = { base.x + 4, base.y + 2.5, base.z + 8 }; cam.map.id = 7; cam.map.range = 40; objects.push_back(cam);
                WorldObject st; st.id = nextObjId++; st.model = "@map-station"; ApplyPreset(st); st.name = UniqueObjectName("Map Station"); st.pos = { base.x - 3.5, base.y, base.z - 8.5 }; st.map.id = 7; objects.push_back(st);
                RebuildSolids(); sel = Sel::Object; selIndex = (int)objects.size() - 1;
                poseAt(look); frames(4, "map_station_and_camera_editor"); sel = Sel::World;
                StartPlay(false); poseAt(look); play.health = game.player.maxHealth; toastT = 0;
                auto runM = [&](int k) { for (int f = 0; f < k; f++) { FrameBody(1.0 / 60); swap->Present(0, 0); retired.clear(); } };
                double y0 = player.yaw, p0 = player.pitch;
                for (int k = 0; k < 120; k++) { player.yaw = y0 + std::sin(k * 0.06) * 1.0; player.pitch = p0 - 0.1 + std::sin(k * 0.13) * 0.25; UpdateMapSight(); uiClock += 1.0 / 60; }   // (the eyes only: no need to draw each frame)
                player.yaw = y0; player.pitch = p0; runM(2);
                Log("map after looking around: " + std::to_string(Seen().total) + " blocks, " + std::to_string(Seen().doors.size()) + " door(s) seen");
                OnKey('M', false); runM(1); Log(std::string("M key: map ") + (mapOpen ? "open" : "NOT open"));
                uiClock += 3; frames(2, "map_seen_by_looking");   // (as if a few seconds went by: the map has built up)
                mapYaw += 0.9f; mapPitch = 1.05f; mapDist = 48; frames(2, "map_seen_by_looking_turned");
                OnKey(VK_ESCAPE, false); runM(2);
                size_t beforeSt = Seen().total;
                player.feet = { st.pos.x, st.pos.y, st.pos.z - 1.7 }; player.vel = { 0, 0, 0 }; player.yaw = 0; player.pitch = -0.3; runM(3);   // step up to the station
                Log(std::string("station in reach: ") + (StationInReach() ? "yes" : "NO")); frames(2, "map_station_press_e");
                OnKey('E', false); runM(1);   // E: download
                Log("map station: " + std::to_string(Seen().total - beforeSt) + " blocks added, map " + (mapOpen ? "opened" : "NOT opened"));
                frames(6, "map_station_download_building");
                uiClock += 3; frames(2, "map_station_download");
                mapYaw += 0.7f; mapPitch = 0.6f; mapDist = 30; mapCenter = base + V3{ 0, 1.5, 0 }; frames(2, "map_doors_closeup");
                CloseMap();
                {   // the minimap on the HUD: see-through, around you (blue: seen, orange: from the station)
                    HudLayout keepHud = hud; hud = defaultHud(); poseAt(look); player.yaw += 0.5; hudSway.reset(); toastT = 0;
                    frames(3, "minimap_hud");
                    for (auto& pl : hud.planes) for (auto& el : pl.elements) if (el.kind == HudKind::Minimap) { el.mapTilt = 90; el.mapRange = 34; }
                    frames(3, "minimap_hud_top_down");
                    Log("minimap: " + std::to_string(miniDW) + " x " + std::to_string(miniDH) + " pixels; map " + std::to_string(Seen().total) + " blocks, " + std::to_string(Seen().mineTotal) + " seen yourself");
                    for (auto& pl : hud.planes) for (auto& el : pl.elements) if (el.kind == HudKind::Minimap) { el.mapTilt = 55; el.mapRange = 22; el.onPause = false; }
                    paused = true; Capture(false); frames(3, "pause_menu_visor_stays");   // paused: the visor stays, the minimap (set not to) does not
                    MenuMouseCheck("pause menu");
                    paused = false;
                    hud = keepHud;
                }
                StopPlay(); hud = keepHud0;
                objects.erase(std::remove_if(objects.begin(), objects.end(), [&](const WorldObject& o) { return o.id == cam.id || o.id == st.id; }), objects.end()); RebuildSolids();
            }
            {   // visors and scanning: markers, a scan and its text, the menu's tabs (the Logbook: the scan index), the other visors' looks, the editor tabs
                const WorldObject* d0 = nullptr; for (const WorldObject& o : objects) if (o.kind == ObjKind::Door) { d0 = &o; break; }
                V3 base = d0 ? d0->pos : V3{ 26, 0, 40 };
                DemoShot look{ "s", { base.x + 3, base.y + player.eyeH, base.z - 12 }, { base.x + 3, base.y + 1.2, base.z }, 15.5f };
                HudLayout keepHud = hud; hud = defaultHud(); MenuLayout keepMenu = menu; menu = defaultMenu(); ItemSet keepItems = items;
                for (ItemDef& d : items.items) if (d.type == ItemType::ThermalVisor || d.type == ItemType::XRayVisor) d.used = true;
                int n = 0; std::vector<uint32_t> scanned; ScanLibrary keepLib = scanLib; scanLib = ScanLibrary{};
                ScanDef dd; dd.name = "Blast Shield"; dd.text = "A heavy door. Its lock is still working."; int doorId = scanLib.add(dd);
                dd.name = "Wave Door"; dd.important = true; dd.text = "A door sealed by a wave of energy.\nOnly a Wave Beam shot can open it."; int waveId = scanLib.add(dd);
                dd.name = "Chozo Terminal"; dd.important = false; dd.category = "Lore"; dd.text = "A Chozo data terminal, still humming.\n\nThe glyphs speak of a great darkness that fell from the sky, and of the hunter who would one day come to end it.\n\nThe lower rows are worn away by time. What is left tells of a temple in the north, sealed by twelve keys, and of a poison that crept into the water and the stone.\n\nThe last line is newer than the rest, carved in haste: \"It is awake. Do not open the door.\"";
                int termId = scanLib.add(dd);
                for (WorldObject& o : objects) if (o.kind == ObjKind::Door && n < 4) { o.scan.on = true; o.scan.id = n == 1 ? waveId : doorId; scanned.push_back(o.id); n++; }   // three doors share one entry
                WorldObject tm; tm.id = nextObjId++; tm.model = "@map-station"; ApplyPreset(tm); tm.kind = ObjKind::Prop; tm.name = UniqueObjectName("Chozo Terminal"); tm.pos = { base.x + 3, base.y, base.z - 6.5 };
                tm.scan.on = true; tm.scan.id = termId;
                objects.push_back(tm); RebuildSolids();
                sel = Sel::Object; selIndex = (int)objects.size() - 1; poseAt(look); frames(4, "scan_entry_inspector"); sel = Sel::World;
                StartPlay(false); poseAt(look); play.health = game.player.maxHealth; toastT = 0;
                inv.keys.insert("Thermal Visor"); inv.keys.insert("X-Ray Visor");   // (as if found)
                auto runS = [&](int k) { for (int f = 0; f < k; f++) { FrameBody(1.0 / 60); swap->Present(0, 0); retired.clear(); } };
                auto aimAt = [&](V3 c) { V3 d = c - player.eye(); player.yaw = std::atan2(d.x, d.z); player.pitch = std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z)); };
                OnKey('V', false); runS(20); Log(std::string("V: ") + visorName((VisorKind)visor) + ", " + std::to_string(scanCands.size()) + " scannable in view");
                frames(2, "scan_visor_markers");
                aimAt(tm.pos + V3{ 0, 1.0, 0 }); runS(2);
                holdScan = true; runS(30); frames(1, "scan_visor_scanning");
                runS(60); holdScan = false; Log(std::string("scan: ") + (scanOpen ? "done, " : "NOT done, ") + std::to_string(scanLog.entries.size()) + " in the index");
                frames(3, "scan_result");
                menuScroll[0] = 1e6f; frames(2, "scan_result_scrolled_down");   // (the wheel / W / S: all the way down)
                CloseScan(); runS(2);
                for (const WorldObject& o : objects) if (o.kind == ObjKind::Door && o.scan.id == waveId) { V3 c, ac; if (DoorRect(o, c, ac)) aimAt(c); }
                holdScan = true; runS(100); holdScan = false; frames(2, "scan_result_important"); CloseScan(); runS(2);
                for (const WorldObject& o : objects) if (o.kind == ObjKind::Door && o.scan.id == doorId) { V3 c, ac; if (DoorRect(o, c, ac)) { aimAt(c); break; } }
                holdScan = true; runS(100); holdScan = false; CloseScan(); runS(2);
                poseAt(look); runS(3);
                { int blue = 0, all = 0; for (const ScanSeen& sc : scanCands) if (sc.scanId == doorId) { all++; if (sc.done) blue++; }
                  Log("one Blast Shield scanned: " + std::to_string(blue) + " of " + std::to_string(all) + " Blast Shield doors in view count as scanned"); }
                frames(2, "scan_one_door_marks_all");
                Log("scan index: " + std::to_string(scanLog.entries.size()) + " entries in " + std::to_string(scanLog.categories().size()) + " categories");
                poseAt(look); runS(2);
                OnKey(VK_ESCAPE, false); runS(1); menuSlideT = 10; frames(3, "menu_main");
                MenuMouseCheck("menu");
                GoToPage(1); menuSlideT = 0.08; frames(1, "menu_sliding_to_inventory"); menuSlideT = 10; frames(2, "menu_inventory");
                GoToPage(2); menuScan = 0; for (int i = 0; i < (int)scanLog.entries.size(); i++) if (scanLog.entries[i].name == "Chozo Terminal") menuScan = i;
                menuSlideT = 10; frames(4, "menu_logbook");
                if (int op = menu.optionsPage(); op >= 0) {   // the Options page: Sound, Graphics (shadow resolution), Controls (setting a key)
                    Settings keepSet = settings;
                    auto pickRow = [&](int kind, int arg) { for (int i = 0; i < (int)menuHits.size(); i++) if (menuHits[i].kind == kind && menuHits[i].arg == arg) { menuSel = i; return true; } return false; };
                    MenuHit go{ 0, ImVec4(0, 0, 0, 0), 0, 0, MenuAct::Settings, "" }; MenuDo(go); menuOptGroup = 0; menuSel = -2; menuSlideT = 10; runS(1); pickRow(5, findOption("vol_weapons")); frames(3, "menu_options_sound");
                    MenuMouseCheck("options");
                    menuOptGroup = 1; menuSel = -2; frames(3, "menu_options_graphics");
                    int sr = findOption("shadow_res"); bool found = pickRow(5, sr); frames(3, "menu_options_shadow_res");
                    optionStep(settings, optionDefs()[sr], 1); frames(3, "menu_options_shadow_res_3072");
                    Log("options: shadow resolution row " + std::string(found ? "reached" : "NOT reached") + " (it scrolls into view), now " + optionText(settings, optionDefs()[sr]) + ", the shadow maps are " + std::to_string(shadowSize) + " px");
                    menuOptGroup = 2; menuSel = -2; frames(3, "menu_options_controls");
                    pickRow(7, findOption("key_jump")); menuBindSlot = 1; StartBindCapture((int)Act::Jump, 1); frames(2, "menu_options_key_waiting");
                    bindCapture = -1; settings.keys.set(Act::Jump, 1, 'X'); frames(2, "menu_options_key_set");
                    Log(std::string("options: Jump is now ") + KeyLabel(settings.keys.key[(int)Act::Jump][0]) + " / " + KeyLabel(settings.keys.key[(int)Act::Jump][1]) + ", Lock-on " + KeyLabel(settings.keys.key[(int)Act::LockOn][0]));
                    settings = keepSet; settings.save(settingsPath); menuOptGroup = 0;
                }
                OnKey(VK_ESCAPE, false); runS(2);
                SetVisor(2); visorFlash = 0; frames(2, "visor_thermal");
                SetVisor(3); visorFlash = 0; frames(2, "visor_xray");
                SetVisor(0); visorFlash = 0;
                StopPlay();
                showSettings = true; frames(3, "settings_window"); showSettings = false;
                playerEdOpen = true; focusPlayerEd = true; selectMenuTab = true; menuEdAlways = false; menuEdPage = 2; menuEdPane = 0; menuEdItem = 2; frames(5, "menu_editor_tab");
                menuEdPage = 0; menuEdPane = 0; menuEdItem = 4; frames(3, "menu_editor_button");
                selectVisorsTab = true; visorEd = 1; frames(4, "visors_tab_scan");
                visorEd = 2; frames(2, "visors_tab_thermal");
                playerEdOpen = false; frames(1, "after_visor_tabs");
                for (WorldObject& o : objects) if (std::find(scanned.begin(), scanned.end(), o.id) != scanned.end()) o.scan = ScanInfo{};
                scanLib = keepLib;
                objects.erase(std::remove_if(objects.begin(), objects.end(), [&](const WorldObject& o) { return o.id == tm.id; }), objects.end()); RebuildSolids();
                hud = keepHud; menu = keepMenu; items = keepItems;
            }
            {   // turned blocks turn their textures: a test block with an arrow (pointing up) on each face, in six turns; a log and grass tipped over
                const WorldObject* d0 = nullptr; for (const WorldObject& o : objects) if (o.kind == ObjKind::Door) { d0 = &o; break; }
                V3 base = d0 ? d0->pos : V3{ 26, 0, 40 }; int bx = (int)std::floor(base.x) - 14, by = (int)std::floor(base.y), bz = (int)std::floor(base.z) - 8;
                static const uint32_t fc[6] = { 0xD03030, 0x702020, 0x30B040, 0x206028, 0x3060D0, 0x203470 };
                BlockId test = AIR;
                ChangeBlocks([&] {
                    BlockDef d; d.name = "turn test"; d.category = "Test";
                    for (int f = 0; f < 6; f++) {
                        std::vector<uint8_t> px(16 * 16 * 4);
                        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
                            bool arrow = (y >= 2 && y <= 7 && std::abs(x - 7.5f) <= (y - 1.5f)) || (y > 7 && y <= 13 && x >= 6 && x <= 9);   // an arrow pointing to the top of the texture
                            bool mark = x <= 2 && y >= 13;   // a dot in the bottom-left corner
                            uint32_t c = arrow ? 0xFFFFFF : mark ? 0xFFE040 : fc[f]; uint8_t* q = &px[(y * 16 + x) * 4];
                            q[0] = (c >> 16) & 255; q[1] = (c >> 8) & 255; q[2] = c & 255; q[3] = 255;
                        }
                        std::string n = "turntest_" + std::to_string(f); reg.setTexture(n, 16, 16, px); d.faces[f] = n;
                    }
                    test = reg.add(d);
                });
                int turns[6] = { 0, Shapes::turn(0, 1), Shapes::turn(Shapes::turn(0, 1), 1), Shapes::turn(0, 0), Shapes::turn(0, 2), Shapes::turn(Shapes::turn(0, 0), 1) };
                for (int i = 0; i < 6; i++) world->set(bx + i * 2, by, bz, makeBlock(test, 0, turns[i]));
                BlockId log = reg.find("log"), grass = reg.find("grass");
                world->set(bx, by, bz + 3, log); world->set(bx + 2, by, bz + 3, makeBlock(log, 0, Shapes::turn(0, 0))); world->set(bx + 4, by, bz + 3, makeBlock(log, 0, Shapes::turn(0, 2)));
                world->set(bx + 6, by, bz + 3, grass); world->set(bx + 8, by, bz + 3, makeBlock(grass, 0, Shapes::turn(0, 0))); world->set(bx + 10, by, bz + 3, makeBlock(grass, 0, Shapes::turn(0, 2)));
                {   // and one placed the way you do it: R (turn) and Shift+R (tip) while holding it, then a click
                    BlockId keepHeld = hotbar[hotSel]; hotbar[hotSel] = test; manualRot = true; manRot = Shapes::turn(Shapes::turn(0, 1), 2);
                    player.feet = { bx + 12.5, (double)by, bz - 1.5 }; player.yaw = 0; player.pitch = -0.6; player.flying = true; hoverValid = world->raycast(player.eye(), player.forward(), 6.0, hover); UpdateTarget();
                    if (targetValid) { world->set(tx, ty, tz, targetValue); Log("placed with R / Shift+R: rotation " + std::to_string(rotOf(targetValue)) + " at " + std::to_string(tx) + " " + std::to_string(ty) + " " + std::to_string(tz)); }
                    else Log("placing with R: no target");
                    manualRot = false; hotbar[hotSel] = keepHeld;
                }
                for (int i = 0; i < 6; i++) Log("turn test " + std::to_string(i) + ": rotation " + std::to_string(rotOf(world->get(bx + i * 2, by, bz))));
                DemoShot sh{ "t", { bx + 6.0, by + 4.5, bz - 5.0 }, { bx + 6.0, by + 0.5, bz + 1.5 }, 12.f };
                poseAt(sh); frames(8, "turned_block_textures");
                DemoShot sh2{ "t2", { bx - 3.0, by + 3.5, bz + 6.5 }, { bx + 5.0, by + 0.5, bz + 1.0 }, 12.f };
                poseAt(sh2); frames(4, "turned_block_textures_other_side");
            }
            {   // enemies: the six placeholder types placed, moving, shooting, hit, dying (explode / fracture), a Skree dropping, what they leave, the Enemies tab
                const WorldObject* d0 = nullptr; for (const WorldObject& o : objects) if (o.kind == ObjKind::Door) { d0 = &o; break; }
                V3 base = d0 ? d0->pos : V3{ 26, 0, 40 }; int ax = (int)std::floor(base.x) + 34, ay = (int)std::floor(base.y), az = (int)std::floor(base.z) - 34;
                EnemySet keepEnemies = enemies; enemies = defaultEnemies(); HudLayout keepHud = hud; hud = defaultHud();
                BlockId stone = reg.find("stone");
                for (int y = 0; y < 3; y++) world->set(ax + 1, ay + y, az + 6, stone);                      // a pillar for the Zoomer
                for (int x = -2; x <= 2; x++) for (int z = -2; z <= 2; z++) world->set(ax + 9 + x, ay + 5, az + 4 + z, stone);   // a ceiling for the Skree
                std::vector<uint32_t> placed;
                auto put = [&](const char* model, V3 at, double yaw) { WorldObject o; o.id = nextObjId++; o.model = model; ApplyPreset(o); o.name = UniqueObjectName(PresetName(o)); o.pos = at; o.yaw = yaw; objects.push_back(o); placed.push_back(o.id); return o.id; };
                uint32_t zoomer = put("@enemy-crawler", { ax + 1.5, ay + 3.0, az + 6.5 }, 90);
                uint32_t hornoad = put("@enemy-hopper", { ax + 4.5, (double)ay, az + 3.5 }, 0);
                uint32_t reo = put("@enemy-flyer", { ax + 6.5, (double)ay, az + 8.5 }, 0);
                uint32_t trooper = put("@enemy-walker", { ax + 3.5, (double)ay, az + 10.5 }, 180);
                uint32_t skree = put("@enemy-skree", { ax + 9.5, (double)ay, az + 4.5 }, 0);
                uint32_t turret = put("@enemy-turret", { ax + 12.5, (double)ay, az + 7.5 }, -90);
                RebuildSolids();
                DemoShot look{ "e", { ax + 6.5, ay + player.eyeH + 0.5, az - 4.0 }, { ax + 6.5, ay + 1.5, az + 6.0 }, 15.5f };
                poseAt(look); sel = Sel::Object; selIndex = (int)objects.size() - 3; frames(4, "enemies_placed_editor"); sel = Sel::World;
                StartPlay(false); poseAt(look); play.health = game.player.maxHealth; toastT = 0;
                auto runE = [&](int k) { for (int f = 0; f < k; f++) { FrameBody(1.0 / 60); swap->Present(0, 0); retired.clear(); } };
                runE(90);
                for (uint32_t id : placed) { auto it = enemyRt.find(id); const WorldObject* o = ObjById(id); if (it != enemyRt.end() && o) { const EnemyState& es = it->second;
                    Log("enemy " + o->name + ": at " + std::to_string(es.pos.x - ax).substr(0, 5) + " " + std::to_string(es.pos.y - ay).substr(0, 5) + " " + std::to_string(es.pos.z - az).substr(0, 5) + ", mode " + std::to_string((int)es.mode) + (es.attached ? ", clinging" : "")); } }
                frames(2, "enemies_moving");
                runE(30); frames(1, "enemies_moving_later");
                Log("enemy shots in the air: " + std::to_string(enemyShots.size()) + ", health " + std::to_string((int)play.health));
                {   // lock-on: the marker on what a press would pick, locked (the view swings to it), circling it, a missile steering after it, a dash
                    DemoShot off{ "l", { ax + 11.5, ay + player.eyeH, az + 0.5 }, { ax + 7.0, ay + 1.4, az + 9.0 }, 15.5f };   // the turret to the right (it stands still: good to circle)
                    if (auto it = enemyRt.find(reo); it != enemyRt.end()) { it->second.pos = { ax + 3.5, ay + 3.0, az + 14.5 }; it->second.vel = { 0, 0, 0 }; }   // (the Reo out of the way)
                    WeaponSet keepWeapons = weapons; weapons = defaultWeapons(); weapState = WeaponState{};   // (this demo has no weapons: the starter ones)
                    weapState.missile = 0; inv.counts[weapons.missileCounter] = 5; playerInvuln = 30;
                    poseAt(off); runE(3); frames(1, "lockon_marker");
                    { const WorldObject* h = ObjById(lockHint); Log("lock-on: a press would pick " + std::string(h ? h->name : "nothing")); }
                    holdLock = true; demoDrive = true; demoCtl = Controls{}; runE(1); lockId = turret; lockAge = 0; runE(3); frames(1, "lockon_locking");
                    runE(20); frames(1, "lockon_locked");
                    V3 rc; double d0 = LockPoint(lockId, rc) ? std::hypot(player.feet.x - rc.x, player.feet.z - rc.z) : -1;
                    Log("lock-on: locked onto " + std::string(ObjById(lockId) ? ObjById(lockId)->name : "nothing") + ", " + std::to_string(angleTo(player.eye(), player.yaw, player.pitch, rc)).substr(0, 4) + " deg off the middle");
                    demoCtl.right = true; V3 st = player.feet;
                    runE(60); frames(1, "lockon_circling");
                    double d1 = LockPoint(lockId, rc) ? std::hypot(player.feet.x - rc.x, player.feet.z - rc.z) : -1;
                    Log("lock-on: circled " + std::to_string(length(player.feet - st)).substr(0, 4) + " blocks; distance " + std::to_string(d0).substr(0, 4) + " -> " + std::to_string(d1).substr(0, 4) + ", " + std::to_string(angleTo(player.eye(), player.yaw, player.pitch, rc)).substr(0, 4) + " deg off the middle");
                    demoCtl.right = false; missilePrev = false; forceMissile = true; runE(1); forceMissile = false;
                    { const MissileType* mt = CurrentMissile(); Log("lock-on: missile button: " + std::to_string(inv.counts[weapons.missileCounter]) + " left, kind " + (mt ? mt->name : "-") + (mt && OwnsMissile(*mt) ? " (owned)" : " (not owned)") + ", cooldown " + std::to_string(weapState.cooldown).substr(0, 4) + ", anim " + std::to_string(weapState.animLeft).substr(0, 4) + ", missiles in the air " + std::to_string(std::count_if(this->shots.begin(), this->shots.end(), [](const Shot& q) { return q.missile; })));
                    }
                    runE(9); int homing = 0; for (const Shot& sh : this->shots) if (sh.homeId) homing++;
                    frames(1, "lockon_missile_steering");
                    Log("lock-on: shots steering after it: " + std::to_string(homing));
                    runE(30);
                    if (lockId) {   // (the missile may have got it: lock onto what is left)
                        V3 s0 = player.feet; demoCtl.right = true; demoCtl.jump = true; runE(1); demoCtl.jump = false; runE(9); frames(1, "lockon_dash");
                        runE(40); Log("lock-on: dash went " + std::to_string(length(player.feet - s0)).substr(0, 4) + " blocks (lands: " + (player.dashT <= 0 ? "yes" : "no") + ")");
                    } else {
                        Log("lock-on: the turret is gone, the lock let go"); holdLock = false; runE(1); holdLock = true; runE(3);
                        V3 s0 = player.feet; demoCtl.right = true; demoCtl.jump = true; runE(1); demoCtl.jump = false; runE(9); frames(1, "lockon_dash");
                        runE(40); Log("lock-on: (relocked " + std::string(lockId ? "yes" : "no") + ") dash went " + std::to_string(length(player.feet - s0)).substr(0, 4) + " blocks");
                    }
                    holdLock = false; demoDrive = false; demoCtl = Controls{}; runE(1);
                    Log(std::string("lock-on: let go: ") + (lockId ? "still locked" : "free"));
                    if (auto it = enemyRt.find(turret); it != enemyRt.end() && it->second.alive()) it->second.health = enemies.find(it->second.type)->health;   // (whole again for the tests below)
                    weapons = keepWeapons; weapState = WeaponState{};
                    poseAt(look); play.health = game.player.maxHealth; playerInvuln = 0; runE(2);
                }
                {   // shoot the turret with the beam: immune (only missiles, charge and bombs hurt it)
                    auto it = enemyRt.find(turret); float before = it != enemyRt.end() ? it->second.health : -1;
                    DamageEnemy(turret, 10, "Power Beam", false, false, false, player.eye());
                    float after = it != enemyRt.end() ? it->second.health : -1;
                    DamageEnemy(turret, 30, "Missile", true, false, false, player.eye());
                    Log("turret: a beam shot " + std::to_string((int)before) + " -> " + std::to_string((int)after) + " (immune), a missile -> " + std::to_string((int)(it != enemyRt.end() ? it->second.health : -1)));
                }
                DamageEnemy(hornoad, 8, "Power Beam", false, false, false, player.eye()); frames(1, "enemy_hit_flash");
                DamageEnemy(trooper, 999, "Missile", true, false, false, player.eye()); runE(4); frames(1, "enemy_fracture");
                DamageEnemy(zoomer, 999, "Power Beam", false, true, false, player.eye()); runE(3); frames(1, "enemy_explode");
                runE(20); frames(1, "enemy_debris_falling");
                Log("debris pieces flying: " + std::to_string(debris.size()) + ", drops: " + std::to_string(enemyDrops.size()));
                {   // walk under the Skree
                    DemoShot side{ "s", { ax + 9.5, ay + player.eyeH, az - 1.5 }, { ax + 9.5, ay + 2.2, az + 4.5 }, 15.5f };
                    poseAt(side); runE(2); frames(1, "skree_hanging");
                    auto it = enemyRt.find(skree); Log("Skree: " + std::string(it != enemyRt.end() && it->second.mode == EnemyMode::Idle ? "hanging" : "not hanging") + " at " + std::to_string(it != enemyRt.end() ? it->second.pos.y - ay : -1).substr(0, 5));
                    player.feet = { ax + 9.5, (double)ay, az + 4.0 }; runE(1);   // a step under it ...
                    poseAt(side); playerInvuln = 0;                               // ... and back
                    runE(14); frames(1, "skree_falling");
                    runE(30); frames(1, "skree_digging_in");
                    runE(25); Log(std::string("Skree: ") + (it != enemyRt.end() && !it->second.alive() ? "burst" : "still there") + ", health " + std::to_string((int)play.health));
                    frames(1, "skree_burst");
                }
                for (auto& kv : enemyRt) if (kv.second.alive()) { const EnemyType* t = enemies.find(kv.second.type); const WorldObject* o = ObjById(kv.first); if (t && o) KillEnemy(*o, kv.second, *t); }
                for (EnemyDropRt& d : enemyDrops) d.life = 11;
                poseAt(look); runE(60); frames(2, "enemy_drops");
                StopPlay();
                playerEdOpen = true; focusPlayerEd = true; selectEnemiesTab = true; enemyEd = 4; frames(5, "enemies_tab");
                enemyEd = 5; frames(2, "enemies_tab_skree");
                playerEdOpen = false;
                objects.erase(std::remove_if(objects.begin(), objects.end(), [&](const WorldObject& o) { return std::find(placed.begin(), placed.end(), o.id) != placed.end(); }), objects.end()); RebuildSolids();
                enemies = keepEnemies; hud = keepHud;
            }
            poseAt(demoShots()[1]);
            StartPlay(false); play.health = game.player.maxHealth * 0.65f; play.hurtFlash = 0.25; toastT = 0;
            frames(4, "play_hud");
            StopPlay();
        }
        {   // the start screen: the project manager
            std::string a = Projects::create(ProjectsRoot(), "Space Pirates"), b = Projects::create(ProjectsRoot(), "Cozy Village");
            for (const char* w : { "Ship", "Asteroid base", "Moon" }) { WorldInfo wi; wi.name = w; wi.save(a + "/worlds/" + w); }
            CloseProject(); projSel = 0;
            for (int f = 0; f < 4; f++) { FrameBody(1.0 / 60); if (f < 3) { swap->Present(0, 0); retired.clear(); } }
            char path[256]; snprintf(path, sizeof path, "%s/%02d_project_manager.png", shotDir.c_str(), ++n);
            SaveShot(std::string(path)); swap->Present(0, 0); retired.clear(); Log(std::string(path));
            Projects::remove(a); Projects::remove(b);
        }
        Projects::remove(shotProject);
        Log("done in " + std::to_string((int)std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()) + " s");
    }

void App::FrameBody(double dt) {   // everything but showing the picture (screenshots grab it before)
        CpuBegin(); frameDt = dt;
        if (audioOk) { UpdateAudio(); UpdateMusic(dt); }
        CpuMark("resizing, textures");
        ApplyFullscreen();
        if (resized) OnResize();
        if (pending) { auto f = std::move(pending); pending = nullptr; f(); }
        bool ev = EditorView();
        dsFrame = settings.renderMode == 1 && screen == Screen::Game && playMode && !ev && !mapOpen && !CurScreen() && !VrBench() && !FlatBench() && !bench.on && !bench.loading;
        if (dsFrame) DsLayout();
        int wantW = ev ? (int)viewSize.x : cw, wantH = ev ? (int)viewSize.y : ch;   // the editor draws the world at the viewport panel's size
        if (dsFrame) { wantW = (int)dsTop[2]; wantH = (int)dsTop[3]; }   // (the DS: the top screen's size)
        if (VrBench()) { wantW = VrW(); wantH = VrH(); }   // (the VR benchmark: each eye at the headset's size)
        else if (FlatBench()) { wantW = BENCH_RES[benchRes][0]; wantH = BENCH_RES[benchRes][1]; }   // (the benchmark: a real screen's size)
        wantW = std::max(16, wantW); wantH = std::max(16, wantH);
        if (settings.targetFps > 0 && screen == Screen::Game && gpuT.total > 0) {   // auto resolution: by the graphics card's time per frame
            dynT += dt; double budget = 1000.0 / settings.targetFps;
            if (dynT > 1.5 && gpuT.total > budget * 0.95 && dynScale > 0.5f) { dynScale = std::max(0.5f, dynScale - 0.1f); dynT = 0; }   // (calm: each change remakes the pictures,
            else if (dynT > 5.0 && gpuT.total < budget * 0.65 && dynScale < 1.f) { dynScale = std::min(1.f, dynScale + 0.05f); dynT = 0; }   //  so it doesn't go up and down all the time)
        } else if (settings.targetFps <= 0) dynScale = 1.f;
        {   // render scale: the world's own targets at the scaled size, the screen's at the screen's
            float sc = VrBench() ? std::clamp(vrDraw, 0.4f, 1.f) : std::clamp(settings.renderScale * dynScale, 0.25f, 2.f);
            if (dsFrame) sc = std::min(1.f, std::clamp(settings.dsHeight, 144, 720) / (float)wantH);   // DS: the world this many pixels tall (hard-edged when enlarged)
            else if (settings.renderMode == 2 && screen == Screen::Game && !ev && !VrBench() && !FlatBench()) sc = std::min(1.f, 720.f / wantH);   // Wee: at 720p
            int sW = std::max(16, (int)std::lround(wantW * sc)), sH = std::max(16, (int)std::lround(wantH * sc));
            if (wantW != rw || wantH != rh || sW != sceneW || sH != sceneH || dispDW != wantW || dispDH != wantH) {
                rw = sW; rh = sH; MakeTargets(); sceneW = sW; sceneH = sH;
                rw = wantW; rh = wantH; MakeDisplayTargets();
            }
        }
        if (!ev) vx = vy = 0;
        if (dsFrame) { vx = dsTop[0]; vy = dsTop[1]; }   // (the DS: the 3D picture sits in the top screen)
        if (captureNext && screen == Screen::Game) { captureNext = false; Capture(true); }
        if (toastT > 0) toastT -= dt;
        uiClock += dt; menuSlideT += dt;
        fpsAcc += dt; fpsN++; if (fpsAcc > 0.5) { fps = fpsN / fpsAcc; fpsAcc = 0; fpsN = 0; }
        PollTextures(dt);
        if (screen == Screen::Game) {
            CpuMark("game: replay's keys");
            if (bench.replay && bench.on) ReplayStep(dt);   // (a replay: this moment's keys and presses, before the game sees them)
            CpuMark("game: player, objects");
            float slow = DeathNow().slow; double gdt = dt * slow; UpdateGame(gdt);
            RecordFrame(dt);   // (recording a replay: this frame)
            if (bench.loading) { if (bench.replay) ReplayPlace(); else BenchPlace();
                if (!loadingOn) { bench.loading = false; bench.on = true; bench.t = 0; playClock = 0;
                    Toast(bench.replay ? "Replay benchmark: " + bench.replayName + " - hands off ..." : bench.cost ? "Cost check: each effect off in turn, hands off ..." : "Benchmark: 30 seconds, hands off ..."); } }   // (loaded: now the flight / the replay)
            else if (bench.on && bench.cost) CostStep();   // (the cost check: standing still, one effect off after the other)
            else if (bench.on && !bench.replay) { bench.t += dt; BenchPlace(); if (bench.t >= BENCH_LEN) FinishBench(); }   // (the benchmark's flight: the camera where it should be now)
            CpuMark("screens, death");
            if (slow < 1 && playMode && !paused && play.dead()) play.deadFor += dt - gdt;   // (slow motion: the world slows, the sequence does not)
            DeathSkip(); UpdateDeathSounds();
            UpdateScreens(dt); UpdateStart(dt); CheckDeathScreen(); if (playMode && !paused && !CurScreen()) playTime += dt;
            CookBakeStep();
            CpuMark("far copies"); UpdateLod(); }

        CpuMark("building menus, HUD, editor");
        ImGui::GetStyle().FontScaleMain = settings.uiScale;
        ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();
        if (emissionDirty && !ImGui::IsAnyItemActive()) { emissionDirty = false; ChangeBlocks([] {}); }   // an emission map or its light changed: textures, block light and models again
        ev = EditorView();
        if (screen == Screen::Title) ProjectManager();
        else if (ev) {
            menuPreview = false; previewVisor = -1;   // (the Menu / Visors tabs turn these on while they are open)
            EditorUI();
            if (showF3) DrawF3();
            if (inventory) InventoryScreen();
            if (shapeMenu) ShapeMenu();
            if (brushMenu) BrushMenu();
            ModelViewer();
            PlayerEditor(); CrosshairEditor();
            ScreensEditor(); CutscenesEditor(); GeneratorWindow(); PlanetsEditor(); AudioEditor(); CookWindow(); BuildWindow(); RoomsWindow(); BenchWindow(); DrawVrEyes();
        } else {
            if (dsFrame) DsShow(ImGui::GetBackgroundDrawList());   // the two screens (the HUD goes over the top one)
            DrawSavedBanner(ImGui::GetForegroundDrawList());
            if (!mapOpen && !CurScreen()) { DrawHud(ImGui::GetForegroundDrawList()); if (!Frozen() && !CutHidesHud()) { DrawScanMarkers(ImGui::GetForegroundDrawList()); DrawLockMarkers(ImGui::GetForegroundDrawList()); DrawGrappleMarker(ImGui::GetForegroundDrawList()); } }
            if (showF3) DrawF3();
            if (CurScreen()) { if (!showSettings) ScreenInput(); }
            else if (mapOpen) MapScreen();
            else if (scanOpen) ScanInput();
            else if (paused && !showSettings) PauseMenu();
        }
        if (showSettings) SettingsWindow();
        Popups();
        BuildHudLists(); BuildMenuLists();
        if (dsFrame) BuildDsBottom(dt);
        if (mc::Screen* sc = CurScreen(); sc && !ev) BuildScreenList(*sc, cw, ch, true);
        if (float bl = BlackLevel(); bl > 0.001f && !ev) ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2((float)cw, (float)ch), IM_COL32(0, 0, 0, (int)(bl * 255)));   // starting a file: to black and back
        if (ev && screensEdOpen) BuildScreenPreview();
        ImGui::Render();
        GpuBegin(); GpuMark("minimap, HUD and menu pictures");   // (each mark: the graphics card's time and the processor's)
        RenderMinimap();
        RenderHudPlanes(); RenderScanModel(); RenderEnemyView(); RenderBallEditor(); RenderItemModel(); RenderMenuPanes(); RenderPlanetPreview();

        const float bg[4] = { 0.10f, 0.11f, 0.13f, 1 };
        if (screen == Screen::Game && !playMode) RenderRoomView();   // (the Rooms window's 3D view, when it shows)
        if (screen == Screen::Game && rw > 0 && mapOpen && !ev) { RenderMap(); RenderMapScreen(backRTV.Get()); }   // the map screen: the map instead of the world, the visor over it
        else if (screen == Screen::Game && rw > 0 && CurScreen() && !ev) {   // a screen (main menu, death...): its background, items and compositor
            mc::Screen* sc = CurScreen(); bool world = sc->bg.kind == BgKind::World || sc->bg.kind == BgKind::Game;
            if (world) RenderWorld(sceneRTV.Get());
            RenderScreenPicture(*sc, backRTV.Get(), cw, ch, screenList.get(), sc->fadeIn > 0.01f && sc->in.kind == TransKind::None ? (float)std::clamp(screenT / sc->fadeIn, 0.0, 1.0) : 1.f, world);   // (a screen with a transition: no fade of its own)
        }
        else if (screen == Screen::Game && rw > 0 && VrBench() && !bench.loading) {   // the VR benchmark: each eye drawn whole, one after the other (as a simple VR renderer would)
            VrTargets();
            for (int e = 0; e < 2; e++) { vrEye = e; RenderWorld(vrRTV[e].Get()); }
            vrEye = -1;
        }
        else if (screen == Screen::Game && rw > 0) RenderWorld(ev || dsFrame ? sceneRTV.Get() : backRTV.Get());
        if (dsFrame) RenderDsBottom();
        if (ev) { RenderViewer(); RenderHudViews(); RenderWeaponView(); RenderScreenPreview(); }
        ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr);
        if (screen != Screen::Game || ev) ctx->ClearRenderTargetView(backRTV.Get(), bg);
        else if (dsFrame) { const float black[4] = { 0, 0, 0, 1 }; ctx->ClearRenderTargetView(backRTV.Get(), black); }
        D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v);
        GpuMark("editor and interface");
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        GpuMark("screen transitions"); TransitionStep(dt, ev);
        GpuEnd();
    }

void App::Frame(double dt) {
        FrameBody(dt);
        CpuMark("waiting for the screen (VSync) or the card");
        swap->Present(settings.vsync ? 1 : 0, (!settings.vsync && tearing) ? DXGI_PRESENT_ALLOW_TEARING : 0);
        retired.clear();
        CpuMark("frame cap (waiting on purpose)"); FrameCap();
        CpuEnd(); NoteFrame(); BenchNote();
    }

void App::VrTargets() {   // the two eyes' pictures (at the eye's size)
        if (vrTex[0] && vrTexW == rw && vrTexH == rh) return;
        for (int e = 0; e < 2; e++) {
            if (vrSRV[e]) retired.push_back(vrSRV[e]);
            vrTex[e].Reset(); vrRTV[e].Reset(); vrSRV[e].Reset();
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)rw; d.Height = (UINT)rh; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture2D(&d, nullptr, &vrTex[e])); HR(dev->CreateRenderTargetView(vrTex[e].Get(), nullptr, &vrRTV[e])); HR(dev->CreateShaderResourceView(vrTex[e].Get(), nullptr, &vrSRV[e]));
        }
        vrTexW = rw; vrTexH = rh;
    }

void App::DrawVrEyes() {   // over everything: both eyes side by side, fitted to the window (the normal benchmark: its picture, fitted)
        if (FlatBench() && !bench.loading && sceneSRV) {
            ImDrawList* dl = ImGui::GetForegroundDrawList(); ImVec2 ds = ImGui::GetIO().DisplaySize;
            dl->AddRectFilled(ImVec2(0, 0), ds, IM_COL32(0, 0, 0, 255));
            float k = std::min(ds.x / std::max(1, rw), ds.y / (float)std::max(1, rh)), w = rw * k, h = rh * k;
            dl->AddImage((ImTextureID)(intptr_t)sceneSRV.Get(), ImVec2((ds.x - w) * 0.5f, (ds.y - h) * 0.5f), ImVec2((ds.x + w) * 0.5f, (ds.y + h) * 0.5f));
            char b[96]; snprintf(b, sizeof b, "Benchmark: %d x %d  -  %.0f s", rw, rh, BENCH_LEN - bench.t); dl->AddText(ImVec2(12, 10), IM_COL32(120, 230, 255, 255), b);
            return;
        }
        if (!VrBench() || !vrSRV[0] || bench.loading) return;
        ImDrawList* dl = ImGui::GetForegroundDrawList(); ImVec2 ds = ImGui::GetIO().DisplaySize;
        dl->AddRectFilled(ImVec2(0, 0), ds, IM_COL32(0, 0, 0, 255));
        float k = std::min(ds.x * 0.5f / vrTexW, ds.y / (float)vrTexH), w = vrTexW * k, h = vrTexH * k, y0 = (ds.y - h) * 0.5f;
        for (int e = 0; e < 2; e++) { float x0 = ds.x * 0.5f * e + (ds.x * 0.5f - w) * 0.5f; dl->AddImage((ImTextureID)(intptr_t)vrSRV[e].Get(), ImVec2(x0, y0), ImVec2(x0 + w, y0 + h)); }
        char b[160]; snprintf(b, sizeof b, "VR benchmark: %s x %.2f  -  %d x %d per eye  -  %.0f s", VR_SETS[vrSet].name, vrScale, vrTexW, vrTexH, BENCH_LEN - bench.t);
        dl->AddText(ImVec2(12, 10), IM_COL32(120, 230, 255, 255), b);
    }

void App::StartBench(bool vr, bool cost) {
        if (playMode || !world) return;
        bench = Bench{}; bench.vr = vr; bench.cost = cost; bench.keepS = settings; bench.loading = true; bench.keepFeet = player.feet; bench.keepYaw = player.yaw; bench.keepPitch = player.pitch; bench.keepFly = player.flying;
        bench.start = info.hasSpawn ? info.spawn + V3{ 0, 0.5, 0 } : player.feet; bench.yaw0 = info.hasSpawn ? info.spawnYaw : player.yaw;
        Capture(false); BenchPlace();   // (at the start of the flight: everything around it loaded first, the same way every run)
        BeginLoading(false);
    }

void App::BenchPlace() {   // where the camera is now on the flight
        double t = bench.t, PI = 3.14159265358979; V3 f{ std::sin(bench.yaw0), 0, std::cos(bench.yaw0) };
        V3 pos = bench.start; double yaw = bench.yaw0, pitch = -0.08;
        if (t < 8) yaw = bench.yaw0 + t / 8 * 2 * PI;
        else if (t < 19) { double u = (t - 8) / 11; u = u * u * (3 - 2 * u); pos = bench.start + f * (u * 80); }
        else { double u = std::min(1.0, (t - 19) / 11); double e = u * u * (3 - 2 * u); pos = bench.start + f * (80 * (1 - e)) + V3{ 0, 24 * std::sin(e * PI), 0 }; yaw = bench.yaw0 + PI * std::min(1.0, u * 3); pitch = -0.25; }
        player.flying = true; player.feet = pos; player.yaw = yaw; player.pitch = pitch; player.vel = { 0, 0, 0 };
    }

void App::BenchNote() {   // after each frame: its time, and where it went
        if (!bench.on || cpuT.acc.empty()) return;
        double ms = 0; std::vector<std::pair<const std::string*, float>> fr; fr.reserve(cpuT.acc.size());
        for (auto& kv : cpuT.acc) { ms += kv.second; auto it = bench.cpuSum.try_emplace(kv.first, 0.0).first; it->second += kv.second; fr.push_back({ &it->first, (float)kv.second }); }
        if (bench.cost) { if (bench.measuring) { bench.cAcc += ms; bench.cN++; } return; }
        if (bench.t > 0.5) { bench.ms.push_back((float)ms); bench.frames.push_back(std::move(fr)); bench.cascSum += cascDrawnShown; bench.upSum += meshUpFrame; bench.triViewSum += (double)triViewShown; bench.triSunSum += (double)triSunShown; bench.chunkSum += drawnChunks; bench.lodSum += lodDrawnShown; bench.partSum += partsDrawnShown; bench.noteN++; }   // (the first half second: settling)
        meshUpFrame = 0;
    }

void App::FinishBench() {
        bench.on = false;
        if (bench.replay) { replayHeld = nullptr; weather.autoChange = playWeatherAuto; StopPlay(); }   // (a replay: back to the editor)
        else { player.feet = bench.keepFeet; player.yaw = bench.keepYaw; player.pitch = bench.keepPitch; player.flying = bench.keepFly; }
        std::vector<float> v = bench.ms; if (v.size() < 10) { Toast("Benchmark: too few frames"); return; }
        std::sort(v.begin(), v.end()); double sum = 0; for (float x : v) sum += x;
        double avg = sum / v.size(), med = v[v.size() / 2], p99 = v[std::min(v.size() - 1, (size_t)(v.size() * 0.99))], p999 = v[std::min(v.size() - 1, (size_t)(v.size() * 0.999))], mx = v.back();
        int spikes = 0; for (float x : v) if (x > std::max(med * 2, med + 8)) spikes++;
        std::vector<float> g = bench.gms; std::sort(g.begin(), g.end()); double gavg = 0; for (float x : g) gavg += x; gavg = g.empty() ? 0 : gavg / g.size();
        auto top = [&](const std::map<std::string, double>& m, size_t n, double frames) {
            std::vector<std::pair<double, std::string>> t; for (auto& kv : m) t.push_back({ kv.second / std::max(1.0, frames), kv.first });
            std::sort(t.rbegin(), t.rend()); std::string s; for (size_t i = 0; i < t.size() && i < n; i++) { char b[128]; snprintf(b, sizeof b, "    %6.2f ms  %s\n", t[i].first, t[i].second.c_str()); s += b; } return s; };
        char b[512];
        snprintf(b, sizeof b, "%zu frames: %.0f fps on average (%.2f ms), middle %.2f ms\nslowest 1%%: %.1f ms (%.0f fps), slowest 0.1%%: %.1f ms, slowest %.1f ms, %d spikes\ngraphics card: %.2f ms a frame on average\n",
                 v.size(), 1000 / avg, avg, med, p99, 1000 / std::max(0.1, p99), p999, mx, spikes, gavg);
        std::string res = b;
        if (bench.replay) { snprintf(b, sizeof b, "replay: %s (%.0f s, recorded %s with build %s)\n", bench.replayName.c_str(), playRep.length(), playRep.when.c_str(), playRep.build.c_str()); res = b + res; }
        if (bench.vr) {   // a headset shows every frame: how many came too late, at each refresh rate
            res += "VR: " + std::string(VR_SETS[vrSet].name); snprintf(b, sizeof b, ", scale %.2f: %d x %d per eye, both eyes every frame, drawn at %.2f%s\n", vrScale, vrTexW, vrTexH, vrDraw, vrDraw < 0.999f ? " (PrimeScaler)" : ""); res += b;
            snprintf(b, sizeof b, "graphics card per eye: %.2f ms\n", gavg * 0.5); res += b;
            for (double hz : { 90.0, 120.0, 144.0 }) {
                double budget = 1000.0 / hz; size_t late = 0; for (float x : v) if (x > budget) late++;
                snprintf(b, sizeof b, "    %3.0f Hz (%.1f ms): %5.1f%% of frames too late  %s\n", hz, budget, 100.0 * late / v.size(), late * 100 <= v.size() ? "- ok" : late * 20 <= v.size() ? "- close" : "- not yet");
                res += b;
            }
        }
        res += "processor, per frame:\n" + top(bench.cpuSum, 18, (double)bench.ms.size());
        {   // the spikes: what they were made of (on average, in a spike frame), and the slowest frame on its own
            std::map<std::string, double> inSpikes; int ns = 0; size_t worst = 0; double thr = std::max(med * 2, med + 8);
            for (size_t i = 0; i < bench.ms.size() && i < bench.frames.size(); i++) {
                if (bench.ms[i] > bench.ms[worst]) worst = i;
                if (bench.ms[i] <= thr) continue; ns++;
                for (auto& st : bench.frames[i]) inSpikes[*st.first] += st.second;
            }
            if (ns > 0) res += "in a spike frame, on average (" + std::to_string(ns) + " spikes):\n" + top(inSpikes, 8, (double)ns);
            if (worst < bench.frames.size()) { std::map<std::string, double> w; for (auto& st : bench.frames[worst]) w[*st.first] += st.second; res += "the slowest frame:\n" + top(w, 6, 1.0); }
        }
        if (!bench.slow.empty()) {   // single things that took 8 ms or more: the hitches' names
            std::vector<std::pair<std::string, std::pair<int, double>>> v(bench.slow.begin(), bench.slow.end());
            std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second.second > b.second.second; });
            res += "slow single things (8 ms or more):\n";
            for (size_t i = 0; i < v.size() && i < 10; i++) { snprintf(b, sizeof b, "  %8.2f ms  %s%s\n", v[i].second.second, v[i].first.c_str(), v[i].second.first > 1 ? (" (" + std::to_string(v[i].second.first) + " times)").c_str() : ""); res += b; }
        }
        if (!bench.gpuSum.empty()) res += "graphics card, per frame:\n" + top(bench.gpuSum, 10, (double)std::max<size_t>(1, bench.gms.size()));
        if (bench.noteN > 0) { snprintf(b, sizeof b, "sun shadow maps drawn: %.2f a frame (of 4), chunk meshes taken in: %.2f a frame\n", bench.cascSum / bench.noteN, bench.upSum / bench.noteN); res += b; }
        if (bench.noteN > 0) { snprintf(b, sizeof b, "triangles a frame: %.2f million in the view (depth pass and lit pass together), %.2f million into the sun's maps\n", bench.triViewSum / bench.noteN / 1e6, bench.triSunSum / bench.noteN / 1e6); res += b;
            snprintf(b, sizeof b, "drawn a frame: %.0f chunks, %.0f far-copy groups, %.0f model parts\n", bench.chunkSum / bench.noteN, bench.lodSum / bench.noteN, bench.partSum / bench.noteN); res += b; }
        {   // the graphics card's own memory: when what the game needs passes what Windows gives it, its biggest pictures (shadow maps) go to slow system memory
            ComPtr<IDXGIDevice> dd; ComPtr<IDXGIAdapter> ad; ComPtr<IDXGIAdapter3> ad3;
            if (SUCCEEDED(dev.As(&dd)) && SUCCEEDED(dd->GetAdapter(&ad)) && SUCCEEDED(ad.As(&ad3))) {
                DXGI_QUERY_VIDEO_MEMORY_INFO lo{}, nl{};
                ad3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &lo); ad3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &nl);
                DXGI_ADAPTER_DESC dsc{}; ad->GetDesc(&dsc);
                snprintf(b, sizeof b, "graphics memory: this game uses %.0f MB of the %.0f MB Windows lets it have (card: %.0f MB)%s; in system memory: %.0f MB\n",
                         lo.CurrentUsage / 1048576.0, lo.Budget / 1048576.0, dsc.DedicatedVideoMemory / 1048576.0, lo.CurrentUsage > lo.Budget ? " - OVER: the card swaps to system memory (slow)" : "", nl.CurrentUsage / 1048576.0);
                res += b;
            }
        }
        if (!bench.vr) { snprintf(b, sizeof b, "drawn at %d x %d\n", BENCH_RES[benchRes][0], BENCH_RES[benchRes][1]); res += b; }
        res += std::string("build ") + PRIM_BUILD + "\n";
        { SYSTEM_POWER_STATUS ps{}; if (GetSystemPowerStatus(&ps) && ps.ACLineStatus == 0) res += "POWER: ON BATTERY - laptops slow down a lot unplugged (these numbers are not comparable)\n";
          else if (ps.ACLineStatus == 1) res += "power: plugged in\n"; }
        snprintf(b, sizeof b, "settings: render distance %d, distant detail %d, render scale %.2f, shadows %d (%d), lamp shadows %d at %d, reflections %d, frame cap %d, vsync %d",
                 settings.renderDistance, settings.distantDetail, settings.renderScale, settings.shadowQuality, settings.shadowRes, settings.lightShadows, lshRes, settings.reflections, settings.maxFps, settings.vsync ? 1 : 0);
        res += b;
        bench.result = res; bench.show = true;
        if (!projectDir.empty()) {   // kept, newest last: compare one run with the one before
            std::time_t now = std::time(nullptr); char tb[64]; std::strftime(tb, sizeof tb, "%Y-%m-%d %H:%M", std::localtime(&now));
            std::ofstream f(fs::u8path(projectDir + "/benchmarks.txt"), std::ios::app); f << "==== " << tb << "  " << CurrentWorld() << (bench.vr ? "  (VR)" : "") << (bench.replay ? "  (replay: " + bench.replayName + ")" : std::string()) << "\n" << res << "\n\n";
        }
    }

void App::BenchWindow() {
        if (!bench.show) return;
        ImGui::SetNextWindowSize(ImVec2(560 * settings.uiScale, 0), ImGuiCond_Appearing);
        if (ImGui::Begin("Benchmark", &bench.show)) {
            ImGui::TextUnformatted(bench.result.c_str());
            ImGui::Separator(); ImGui::TextDisabled("Kept in the project's benchmarks.txt (every run, newest last).");
            if (ImGui::Button("Run it again") && !bench.on && !bench.loading) { bench.show = false; if (bench.replay) StartReplay(bench.replayPath); else StartBench(bench.vr); }
            ImGui::SameLine(); if (ImGui::Button("Copy")) ImGui::SetClipboardText(bench.result.c_str());
        }
        ImGui::End();
    }

void App::FrameCap() {
        int cap = settings.maxFps; auto now = std::chrono::steady_clock::now();
        if (cap <= 0) { capPrev = now; return; }
        auto period = std::chrono::nanoseconds((long long)(1e9 / cap)); std::chrono::steady_clock::time_point target = capPrev + std::chrono::duration_cast<std::chrono::steady_clock::duration>(period);
        if (now >= target) { capPrev = now; return; }   // (late already: no waiting, and no catching up)
        auto left = target - now;
        if (left > std::chrono::microseconds(1500)) {
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
            if (!capTimer) capTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
            if (!capTimer) capTimer = CreateWaitableTimerW(nullptr, TRUE, nullptr);
            if (capTimer) {
                LARGE_INTEGER due; due.QuadPart = -(LONGLONG)(std::chrono::duration_cast<std::chrono::nanoseconds>(left - std::chrono::microseconds(1000)).count() / 100);
                if (SetWaitableTimer(capTimer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(capTimer, 50);
            }
        }
        while (std::chrono::steady_clock::now() < target) YieldProcessor();
        capPrev = target;
    }

void App::NoteFrame() {
        if (!settings.showFps || cpuT.acc.empty()) return;
        double ms = 0; for (auto& kv : cpuT.acc) ms += kv.second;
        std::vector<float> v; for (int i = 0; i < frameHistN; i++) v.push_back(frameHist[i]);
        frameHist[frameHistAt] = (float)ms; frameHistAt = (frameHistAt + 1) % FRAMEHIST; frameHistN = std::min(FRAMEHIST, frameHistN + 1);
        if (v.size() < 60) return;
        std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); double med = v[v.size() / 2];
        if (ms > std::max(med * 1.5, med + 3.0)) {   // a slow frame: what took the time in it
            Spike sp; sp.at = uiClock; sp.ms = ms;
            for (auto& kv : cpuT.acc) sp.top.push_back({ kv.second, kv.first });
            std::sort(sp.top.rbegin(), sp.top.rend()); if (sp.top.size() > 4) sp.top.resize(4);
            spikes.push_front(sp); if (spikes.size() > 5) spikes.pop_back();
        }
    }

float App::DrawFrameGraph(ImDrawList* dl, ImVec2 topRight) {
        float ui = settings.uiScale, w = 300 * ui, h = 46 * ui, x0 = topRight.x - w, y = topRight.y; if (frameHistN < 2) return y;
        float lh = ImGui::GetTextLineHeight() + 2;
        int rows = 2 + (int)spikes.size() + (gpuWorst.ms > 0 && uiClock - gpuWorst.at < 3 ? 1 : 0);
        dl->AddRectFilled(ImVec2(x0 - 6, y - 3), ImVec2(topRight.x + 6, y + h + lh * rows + 6), IM_COL32(0, 0, 0, 150), 4);
        std::vector<float> v; double sum = 0; for (int i = 0; i < frameHistN; i++) { v.push_back(frameHist[i]); sum += frameHist[i]; }
        float top = 1000.f / 50; for (float f : v) top = std::max(top, f); top = std::min(top, 100.f);
        for (float fpsLine : { 60.f, 120.f }) { float yy = y + h - h * (1000.f / fpsLine) / top; if (yy > y) { dl->AddLine(ImVec2(x0, yy), ImVec2(topRight.x, yy), IM_COL32(255, 255, 255, 50)); char b[16]; snprintf(b, sizeof b, "%.0f", fpsLine); dl->AddText(ImVec2(x0 + 2, yy - lh + 3), IM_COL32(255, 255, 255, 90), b); } }
        float bw = w / FRAMEHIST;
        for (int i = 0; i < frameHistN; i++) {   // oldest on the left
            int k = (frameHistAt - frameHistN + i + FRAMEHIST) % FRAMEHIST; float f = frameHist[k], bh = std::min(h, h * f / top);
            ImU32 c = f > 1000.f / 50 ? IM_COL32(255, 100, 80, 220) : f > 1000.f / 100 ? IM_COL32(255, 210, 100, 200) : IM_COL32(110, 230, 160, 200);
            float bx = x0 + (FRAMEHIST - frameHistN + i) * bw; dl->AddRectFilled(ImVec2(bx, y + h - bh), ImVec2(bx + std::max(1.f, bw - 0.3f), y + h), c);
        }
        y += h + 3;
        std::vector<float> srt = v; std::sort(srt.begin(), srt.end()); float p99 = srt[std::min(srt.size() - 1, (size_t)(srt.size() * 0.99))];
        char b[160]; snprintf(b, sizeof b, "frames: %.2f ms on average, slowest 1%%: %.1f ms (%.0f fps)", sum / v.size(), p99, 1000.0 / std::max(0.1f, p99));
        dl->AddText(ImVec2(x0, y), IM_COL32(200, 220, 235, 230), b); y += lh;
        dl->AddText(ImVec2(x0, y), IM_COL32(200, 220, 235, 160), spikes.empty() ? "slow frames: none lately" : "slow frames (newest first) - what took the time:"); y += lh;
        for (const Spike& sp : spikes) {
            std::string t = std::to_string((int)std::lround(sp.ms)) + " ms (" + std::to_string((int)(uiClock - sp.at)) + " s ago): ";
            for (size_t i = 0; i < sp.top.size() && i < 3; i++) { char q[96]; snprintf(q, sizeof q, "%s%s %.1f", i ? ", " : "", sp.top[i].second.c_str(), sp.top[i].first); t += q; }
            dl->AddText(ImVec2(x0, y), IM_COL32(255, 200, 150, 230), t.c_str()); y += lh;
        }
        if (gpuWorst.ms > 0 && uiClock - gpuWorst.at < 3) {
            std::string t = "slowest card frame: " + std::to_string((int)std::lround(gpuWorst.ms)) + " ms: ";
            for (size_t i = 0; i < gpuWorst.top.size() && i < 3; i++) { char q[96]; snprintf(q, sizeof q, "%s%s %.1f", i ? ", " : "", gpuWorst.top[i].second.c_str(), gpuWorst.top[i].first); t += q; }
            dl->AddText(ImVec2(x0, y), IM_COL32(180, 200, 255, 230), t.c_str()); y += lh;
        }
        return y + 12;
    }

std::vector<App::CostItem> App::CostItems() {   // what the cost check turns off, one at a time (each: back as it was before the next)
        return {
            { "Bumps (generated normals)", [](Settings& s) { if (s.bumps <= 0) return false; s.bumps = 0; return true; } },
            { "Coat (fine noise on textures)", [](Settings& s) { if (s.coat <= 0) return false; s.coat = 0; return true; } },
            { "Materials (shine, metal, glow)", [](Settings& s) { if (!s.materials) return false; s.materials = false; return true; } },
            { "Sun shadows", [](Settings& s) { if (s.shadowQuality <= 0) return false; s.shadowQuality = 0; return true; } },
            { "Soft sun shadow edges", [](Settings& s) { if (s.shadowSoft <= 0 || s.shadowQuality <= 0) return false; s.shadowSoft = 0; return true; } },
            { "Lamp shadows", [](Settings& s) { if (s.lightShadows <= 0) return false; s.lightShadows = 0; return true; } },
            { "Reflections", [](Settings& s) { if (s.reflections <= 0) return false; s.reflections = 0; return true; } },
            { "Reflections at half size", [](Settings& s) { if (s.reflections <= 0 || s.reflectRes >= 2) return false; s.reflectRes = 2; return true; } },
            { "Rays through the blocks", [](Settings& s) { if (!s.rayTracing) return false; s.rayTracing = false; return true; } },
            { "Mirror floors (planar)", [](Settings& s) { if (!s.planarFloors) return false; s.planarFloors = false; return true; } },
            { "Bounce light", [](Settings& s) { if (s.bounce <= 0) return false; s.bounce = 0; return true; } },
            { "Light probes", [](Settings& s) { if (s.probes <= 0) return false; s.probes = 0; return true; } },
            { "Ambient occlusion", [](Settings& s) { if (s.ambientOcclusion <= 0) return false; s.ambientOcclusion = 0; return true; } },
            { "Smooth fog (3D grid)", [](Settings& s) { if (!s.fogGrid) return false; s.fogGrid = false; return true; } },
            { "Lights glow in the air", [](Settings& s) { if (!s.lightFog) return false; s.lightFog = false; return true; } },
            { "Ground fog", [](Settings& s) { if (s.groundFog <= 0) return false; s.groundFog = 0; return true; } },
            { "God rays", [](Settings& s) { if (s.godrays <= 0) return false; s.godrays = 0; return true; } },
            { "Cloud shadows", [](Settings& s) { if (!s.cloudShadows) return false; s.cloudShadows = false; return true; } },
            { "Grass blades", [](Settings& s) { if (s.grassDistance <= 0) return false; s.grassDistance = 0; return true; } },
            { "Swaying plants", [](Settings& s) { if (!s.swaying) return false; s.swaying = false; return true; } },
            { "Water caustics", [](Settings& s) { if (s.waterCaustics <= 0) return false; s.waterCaustics = 0; return true; } },
            { "Water foam", [](Settings& s) { if (!s.waterFoam) return false; s.waterFoam = false; return true; } },
            { "Distant detail (far copies)", [](Settings& s) { if (s.distantDetail <= 0) return false; s.distantDetail = 0; return true; } },
            { "Bloom", [](Settings& s) { if (s.bloom <= 0) return false; s.bloom = 0; return true; } },
            { "Motion blur", [](Settings& s) { if (s.motionBlur <= 0) return false; s.motionBlur = 0; return true; } },
            { "Eye adaptation", [](Settings& s) { if (!s.eyeAdapt) return false; s.eyeAdapt = false; return true; } },
            { "Film grain and fringes", [](Settings& s) { if (!s.filmFx) return false; s.filmFx = false; return true; } },
            { "Lens flares", [](Settings& s) { if (!s.lensFlares) return false; s.lensFlares = false; return true; } },
            { "PrimeScaler (Sharp instead)", [](Settings& s) { if (s.upscaler == 0) return false; s.upscaler = 0; return true; } },
            { "(for comparison) render scale 75%", [](Settings& s) { if (s.renderScale <= 0.76f) return false; s.renderScale = 0.75f; return true; } },
        };
    }

void App::CostStep() {   // a frame of the cost check: settle, measure, next
        BenchPlace();   // (bench.t stays 0: the start's view, standing still)
        // settle: 120 frames and at least 0.8 s - switching an effect makes work for a while (the kept sun maps redrawn, the far land
        // rebuilt...), and 24 frames was too short: the last one's switching back landed in the next one's measuring (costs below zero)
        const int SETTLE = 120, MEASURE = 60;
        static const std::vector<CostItem> items = CostItems();
        bench.frame++; if (bench.frame == 1) bench.costWait = 0; bench.costWait += ImGui::GetIO().DeltaTime;
        if (!bench.measuring && bench.frame >= SETTLE && bench.costWait >= 0.8) { bench.measuring = true; bench.gAcc = bench.cAcc = 0; bench.gN = bench.cN = 0; bench.frame = SETTLE; }
        if (!bench.measuring || bench.frame < SETTLE + MEASURE) return;
        bench.measuring = false;
        double g = bench.gN ? bench.gAcc / bench.gN : 0, c = bench.cN ? bench.cAcc / bench.cN : 0;
        std::string nm = bench.item < 0 ? "(everything on, at the start)" : bench.item >= (int)items.size() ? "(everything on, at the end)" : items[bench.item].name;
        bench.costRes.push_back({ nm, { g, c } });
        settings = bench.keepS; bench.frame = 0;
        for (bench.item++; bench.item < (int)items.size(); bench.item++) { Settings s = settings; if (items[bench.item].off(s)) { settings = s; return; } }   // (the next one that is on now)
        if (bench.item == (int)items.size()) return;   // (the last round: everything on again, to see the drift)
        FinishCost();
    }

void App::FinishCost() {
        bench.on = false; settings = bench.keepS; player.feet = bench.keepFeet; player.yaw = bench.keepYaw; player.pitch = bench.keepPitch; player.flying = bench.keepFly;
        if (bench.costRes.size() < 3) { Toast("Cost check: too few measurements"); return; }
        double g0 = (bench.costRes.front().second.first + bench.costRes.back().second.first) * 0.5, c0 = (bench.costRes.front().second.second + bench.costRes.back().second.second) * 0.5;
        std::vector<std::tuple<double, double, std::string>> v;
        for (size_t i = 1; i + 1 < bench.costRes.size(); i++) v.push_back({ g0 - bench.costRes[i].second.first, c0 - bench.costRes[i].second.second, bench.costRes[i].first });
        std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return std::get<0>(a) > std::get<0>(b); });
        char b[256]; std::string res;
        snprintf(b, sizeof b, "Cost check%s: standing at the start, each effect turned off in turn\neverything on: graphics card %.2f ms, processor %.2f ms a frame (start %.2f, end %.2f: the drift)\n\n",
                 bench.vr ? " (VR)" : "", g0, c0, bench.costRes.front().second.first, bench.costRes.back().second.first); res += b;
        res += "  saves (graphics card)   processor   turned off\n";
        for (auto& e : v) { snprintf(b, sizeof b, "  %6.2f ms  %4.0f%%        %6.2f ms   %s\n", std::get<0>(e), g0 > 0 ? std::get<0>(e) / g0 * 100 : 0.0, std::get<1>(e), std::get<2>(e).c_str()); res += b; }
        snprintf(b, sizeof b, "\n(differences under ~0.05 ms are measuring noise)\ndrawn at %d x %d%s", bench.vr ? VrW() : BENCH_RES[benchRes][0], bench.vr ? VrH() : BENCH_RES[benchRes][1], bench.vr ? " per eye (both eyes)" : ""); res += b;
        bench.result = res; bench.show = true;
        if (!projectDir.empty()) {
            std::time_t now = std::time(nullptr); char tb[64]; std::strftime(tb, sizeof tb, "%Y-%m-%d %H:%M", std::localtime(&now));
            std::ofstream f(fs::u8path(projectDir + "/benchmarks.txt"), std::ios::app); f << "==== " << tb << "  " << CurrentWorld() << "  (cost check)\n" << res << "\n\n";
        }
    }
