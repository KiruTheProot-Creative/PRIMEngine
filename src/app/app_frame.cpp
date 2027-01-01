// app_frame.cpp : part of App (app.h)
#include "app.h"

// the interface's drawing as it is (every triangle, which picture it takes, the letters' own sheet), packed into a picture file: replayed
// elsewhere with the game's own pictures, which the test machine doesn't have
void App::SaveDraw(const std::string& path) {
        const ImDrawData* dd = ImGui::GetDrawData(); if (!dd) return; std::vector<uint8_t> o; auto raw = [&](const void* p, size_t n) { const uint8_t* q = (const uint8_t*)p; o.insert(o.end(), q, q + n); }; auto num = [&](uint32_t v) { raw(&v, 4); };
        num(0x31445549); num((uint32_t)dd->DisplaySize.x); num((uint32_t)dd->DisplaySize.y); IronLoad();
        auto texOf = [&](const ImDrawCmd& c) -> uint32_t { if (c.TexRef._TexData) return 1000 + (uint32_t)c.TexRef._TexData->UniqueID; for (size_t i = 0; i < ironTex.size(); i++) if ((ImTextureID)(intptr_t)ironTex[i].srv.Get() == c.TexRef._TexID) return (uint32_t)i; uint32_t n = 3000; for (const auto& kv : codexPics) { if (kv.second.t.srv && (ImTextureID)(intptr_t)kv.second.t.srv.Get() == c.TexRef._TexID) return n; n++; } n = 4000; for (const auto& kv : itemPics) { if (kv.second.srv && (ImTextureID)(intptr_t)kv.second.srv.Get() == c.TexRef._TexID) return n; n++; } return 999; };
        { std::string l; uint32_t n = 3000; for (const auto& kv : codexPics) l += " " + std::to_string(n++) + "=" + kv.first; n = 4000; for (const auto& kv : itemPics) { std::string k = kv.first; std::replace(k.begin(), k.end(), ' ', '_'); l += " " + std::to_string(n++) + "=" + k + "|" + std::to_string(kv.second.w) + "|" + std::to_string(kv.second.h); } Log("pictures of " + std::filesystem::u8path(path).filename().u8string() + l); }   // (which picture has which number)
        const auto& tx = ImGui::GetPlatformIO().Textures; num((uint32_t)tx.Size); for (ImTextureData* t : tx) { num(1000 + (uint32_t)t->UniqueID); num((uint32_t)t->Width); num((uint32_t)t->Height); num((uint32_t)t->BytesPerPixel); if (t->Pixels) raw(t->Pixels, (size_t)t->Width * t->Height * t->BytesPerPixel); else o.resize(o.size() + (size_t)t->Width * t->Height * t->BytesPerPixel); }
        num((uint32_t)dd->CmdLists.Size); for (const ImDrawList* l : dd->CmdLists) {
            num((uint32_t)l->VtxBuffer.Size); raw(l->VtxBuffer.Data, l->VtxBuffer.Size * sizeof(ImDrawVert)); num((uint32_t)l->IdxBuffer.Size); num((uint32_t)sizeof(ImDrawIdx)); raw(l->IdxBuffer.Data, l->IdxBuffer.Size * sizeof(ImDrawIdx)); num((uint32_t)l->CmdBuffer.Size);
            for (const ImDrawCmd& c : l->CmdBuffer) { raw(&c.ClipRect, 16); num(c.VtxOffset); num(c.IdxOffset); num(c.UserCallback ? 0 : c.ElemCount); num(!c.UserCallback ? texOf(c) : c.UserCallback == PointSampling ? 2001 : 2000); }
        }
        const size_t n = o.size(); const int w = 1024, h = (int)(n / (w * 3) + 2); std::vector<uint8_t> px((size_t)w * h * 4, 255); for (int k = 0; k < 3; k++) px[k] = (uint8_t)(n >> (8 * k)); for (size_t i = 0; i < n; i++) { const size_t q = i + 3; px[q / 3 * 4 + q % 3] = o[i]; }
        if (!writePng(path, w, h, px)) Log("could not write " + path);
    }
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
        if (!path.empty() && !writePng(path, (int)d.Width, (int)d.Height, px)) Log("could not write " + path);
        if (keep) *keep = std::move(px);
    }

int App::RunQuickLook() {
        noFades = true;   // (pictures of the moment: nothing half faded in)
        // the safety net for every build: a few small pictures of the demo place, each checked for what a broken renderer shows -
        // no colour (everything grey), no light, blown out, broken (black) pixels, and the lighting styles looking like CLASSIC
        auto t0 = std::chrono::steady_clock::now();
        Log("PRIMEngine quick look, drawing with: " + driverName + ", " + std::to_string(cw) + "x" + std::to_string(ch));
        settings = Settings{}; settings.reflectWater = false; settings.renderDistance = 4; settings.verticalDistance = 2; settings.blockPreview = false; cloudTime = 37;
        plainView = true; ImGui::GetIO().IniFilename = nullptr;
        OpenProject(Projects::create(ProjectsRoot(), "Quick Look"));
        BlockId lampB = reg.find("lamp");
        if (lampB) for (auto c : { std::make_pair("blue lamp", 0x3070FFu), std::make_pair("red lamp", 0xFF2A20u), std::make_pair("green lamp", 0x40FF60u) }) {
            BlockDef d = reg.get(lampB); d.name = c.first; d.lightColor = c.second; if (!reg.find(c.first)) reg.add(d);
        }
        CreateWorld("Quick look", 0); Capture(false); buildDemo(*world, reg);
        std::string blocked;   // (a wrong one fails the quick look, below)
        {   // a freeze says where it stands; a question that opens while the game has the mouse can be answered
            HangStart(); HangAfter(700); HangBeat(); Sleep(2600); HangBeat(); Sleep(600); HangAfter(1 << 30); std::ifstream hf(shotDir + "/hang.txt"); std::string ht((std::istreambuf_iterator<char>(hf)), std::istreambuf_iterator<char>()); if (ht.find("RunQuickLook") == std::string::npos || ht.find("went on by itself") == std::string::npos) blocked = "a freeze wasn't reported: " + ht;
            mc::logFlush(); { std::ifstream lf(shotDir + "/logs/latest.log", std::ios::binary); const std::string t((std::istreambuf_iterator<char>(lf)), std::istreambuf_iterator<char>()); const size_t a = t.find("THE MAIN LOOP STANDS STILL"); if (a == std::string::npos || t.find("RunQuickLook", a) == std::string::npos || t.find("it stood still for") == std::string::npos || t.find("Graphics card:") == std::string::npos || t.find("Windows:") == std::string::npos) blocked += " the running log misses the freeze or the start: " + t.substr(0, 3000); }
            for (int f = 0; f < 3; f++) { FrameBody(1 / 60.0); swap->Present(0, 0); retired.clear(); }
            const bool cap0 = captured, play0 = playMode; captured = true; ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouse; newName = "Test"; wantPopup = "New world"; bool opened = false, freed = false;
            for (int f = 0; f < 4; f++) { FrameBody(1 / 60.0); swap->Present(0, 0); retired.clear(); opened = opened || ImGui::GetTopMostPopupModal() != nullptr; } freed = !captured && !(ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NoMouse);
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape, true); for (int f = 0; f < 3; f++) { FrameBody(1 / 60.0); swap->Present(0, 0); retired.clear(); } ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape, false); const bool closed = !ImGui::GetTopMostPopupModal();
            ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, true); ImGui::GetIO().AddKeyEvent(ImGuiKey_LeftCtrl, true); for (int f = 0; f < 3; f++) { FrameBody(1 / 60.0); swap->Present(0, 0); retired.clear(); } ImGui::GetIO().AddKeyEvent(ImGuiKey_Tab, true); bool veil = false; for (int f = 0; f < 20; f++) { FrameBody(1 / 60.0); swap->Present(0, 0); retired.clear(); veil = veil || ImGui::GetCurrentContext()->NavWindowingTarget; }
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Tab, false); ImGui::GetIO().AddKeyEvent(ImGuiKey_LeftCtrl, false); ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false); for (int f = 0; f < 3; f++) { FrameBody(1 / 60.0); swap->Present(0, 0); retired.clear(); }
            if (!opened || !freed || !closed || veil) blocked += " the interface can be blocked (question opened " + std::to_string(opened) + ", mouse freed " + std::to_string(freed) + ", Esc closes it " + std::to_string(closed) + ", Ctrl+Tab veil " + std::to_string(veil) + ")";
            {   // minimised: the panels keep their size
                const float w0 = ImGui::GetMainViewport()->Size.x; asleep = true; for (int f = 0; f < 3; f++) { FrameBody(1 / 60.0); swap->Present(0, 0); retired.clear(); } asleep = false; if (std::fabs(ImGui::GetMainViewport()->Size.x - w0) > 1) blocked += " minimising squashes the panels";
            }
            {   // Alt and F10: pressed and let go, the window goes on at once and no menu of Windows' opens
                double slow = 0; bool menu = false; for (WPARAM k : { (WPARAM)VK_MENU, (WPARAM)VK_F10, (WPARAM)VK_MENU }) for (int up = 0; up < 2; up++) {
                    const auto t0 = std::chrono::steady_clock::now(); SendMessageA(hwnd, up ? WM_SYSKEYUP : WM_SYSKEYDOWN, k, up ? 0xC0380001 : 0x20380001); MSG q; while (PeekMessageA(&q, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&q); DispatchMessageA(&q); } slow = std::max(slow, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                    GUITHREADINFO gi{}; gi.cbSize = sizeof gi; if (GetGUIThreadInfo(GetCurrentThreadId(), &gi)) menu |= (gi.flags & GUI_INMENUMODE) != 0; FrameBody(1 / 60.0); swap->Present(0, 0); retired.clear(); }
                Log("Alt and F10: " + std::to_string(slow) + " ms at most, menu " + std::to_string(menu)); if (menu || slow > 150) blocked += " Alt stops the window";
            }
            {   // a click into the picture beside an open Q menu: the menu is over, the keys and the mouse work again
                const Screen s0 = screen; playMode = false; paused = false; captured = false; shapeMenu = true; screen = Screen::Game; Capture(true); const bool plays = Playing(); Capture(false); shapeMenu = false; screen = s0;
                heard.keys = 0; SendMessageA(hwnd, WM_KEYDOWN, VK_F13, 1); SendMessageA(hwnd, WM_KEYUP, VK_F13, 0xC0000001); Log("Input: plays after a click beside a menu " + std::to_string(plays) + ", keys heard " + std::to_string(heard.keys)); if (!plays || heard.keys != 1) blocked += " a click beside an open menu leaves him deaf, or the keys aren't counted";
            }
            {   // in the background, with nothing coming in for longer than Windows' patience (5 s): still alive for Windows, and messages still arrive
                HWND other = CreateWindowA("STATIC", "in front", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 100, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr); SetForegroundWindow(other); int beats = 0; const auto t0 = std::chrono::steady_clock::now(); bool dead = false;
                while (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 8) { PumpMessages(); RestFor(1 / 30.0); beats++; dead = dead || IsHungAppWindow(hwnd); } heard.keys = 0; PostMessageA(hwnd, WM_KEYDOWN, VK_F13, 1); PostMessageA(hwnd, WM_KEYUP, VK_F13, 0xC0000001); PumpMessages(); DestroyWindow(other);
                Log("In the background for 8 s: " + std::to_string(beats) + " rounds, dead for Windows " + std::to_string(dead) + ", keys heard after it " + std::to_string(heard.keys)); if (dead || heard.keys != 1 || beats > 2000) blocked += " Windows takes it for dead in the background";
            }
            captured = cap0; playMode = play0; paused = false; Log(blocked.empty() ? "freezes are reported, questions can always be answered: yes" : "FAILED: " + blocked);
        }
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
        std::vector<EnvZone> shotZones; std::string shotLook;   // (the next picture's zones and colour look: the dark zones, Ashen)
        auto take = [&](const DemoShot& sh, const std::string& name, LightStyle style, bool night) {
            SetLightStyle(style);
            V3 dl = sh.target - sh.eye; double hz = std::sqrt(dl.x * dl.x + dl.z * dl.z);
            player.feet = { sh.eye.x, sh.eye.y - player.eyeH, sh.eye.z }; player.yaw = std::atan2(dl.x, dl.z); player.pitch = std::atan2(dl.y, hz); player.vel = { 0, 0, 0 };
            settings.timeOfDay = sh.hour; info.environment = sh.env; info.zones = shotZones; envState.update(0, player.eye(), info.environment, info.zones, true);
            { std::string keepLook = info.look; if (!shotLook.empty()) info.look = shotLook; UpdateLook(0, true); info.look = keepLook; DarkZoneStep(1.0); }
            int wi = findWeather(sh.weather); weather.set(wi < 0 ? 1 : wi, true); weather.autoChange = false;
            weather.wetness = weather.now.rain > 0.1f ? 1.f : 0.f; weather.puddles = shotPuddles >= 0 ? shotPuddles : weather.now.rain > 0.5f ? 0.6f : 0.f; weather.snowCover = 0; weather.flash = 0; weather.boltAge = 99;
            waitLoaded();
            for (int f = 0; f < 3; f++) { RenderWorld(backRTV.Get()); if (f < 2) { swap->Present(0, 0); retired.clear(); } }   // (a few frames: what builds over frames settles a little)
            char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, name.c_str());
            Pic p; p.name = name; p.night = night; SaveShot(path, &p.px); swap->Present(0, 0); retired.clear(); pics.push_back(std::move(p)); Log(path);
        };
        std::vector<DemoShot> ds = demoShots(); auto find = [&](const char* nm) { for (auto& d : ds) if (d.name == nm) return d; return ds[0]; };
        take(find("house_noon"), "day_classic", LightStyle::Classic, false);
        for (int k = 0; k < 2; k++) {   // depth of field: the near arches sharp, the rest soft; then the same with something right before the camera out of focus
            const float keepF = settings.focusBlur; settings.focusBlur = 1; focusShow[0] = k ? 60.f : 11.f; focusShow[1] = k ? 9.f : 0.3f;
            take(find("arches_afternoon"), k ? "focus_far" : "focus_near", LightStyle::Classic, false); settings.focusBlur = keepF; focusShow[0] = 0;
        }
        bool fogMissing = false;
        {   // the fog and the god rays must hold still: how much each frame jumps away from the way the picture was going (the middle one of three against its neighbours:
            // a smooth change is none), without falling drops and film grain. The sun's shafts through the tree; then rain with hill fog (which must be there at all)
            const HillFog keepH = info.hillFog; const bool keepFilm = settings.filmFx; const double keepDt = frameDt; frameDt = 1.0 / 60;
            HillFog wetFog; wetFog.amount = 1; wetFog.low = -6; wetFog.high = 6; wetFog.cover = 1;
            for (int sc = 0; sc < 2; sc++) {
                DemoShot sh = find(sc ? "foggy" : "foggy_morning_light_shafts"); if (sc) sh.weather = "rain"; info.hillFog = sc ? wetFog : HillFog{};
                take(sh, sc ? "rain_fog" : "god_rays", LightStyle::Classic, false); noDrops = true; settings.filmFx = false; double jump[2] = {}; std::vector<uint8_t> last[3];
                for (int k = 0; k < (sc ? 3 : 2); k++) {   // 0 as it was, 1 now, 2 without the hill fog (is it there at all?)
                    fogSteady = k == 0 ? 0.f : 1.f; if (k == 2) info.hillFog.amount = 0; fogHistOk = false; std::vector<uint8_t> p1, p2, heat; double sum = 0; int got = 0; const int warm = k == 2 ? 3 : 9;
                    for (int f = 0; f < warm + (k == 2 ? 1 : 5); f++) {
                        frameNo++; RenderWorld(backRTV.Get()); if (f < warm) { swap->Present(0, 0); retired.clear(); continue; }
                        std::vector<uint8_t> px; SaveShot(f == warm ? shotDir + (sc ? "/rain_fog_" : "/god_rays_") + (k == 0 ? "was" : k == 1 ? "now" : "none") + ".png" : "", &px); swap->Present(0, 0); retired.clear();
                        if (p2.size() == px.size() && !px.empty()) {
                            if (heat.empty()) heat.assign(px.size(), 0); double s = 0;
                            for (size_t q = 0; q < px.size(); q++) { if ((q & 3) == 3) { heat[q] = 255; continue; } const double d = std::abs(p1[q] - (p2[q] + px[q]) * 0.5); s += d; heat[q] = (uint8_t)std::min(255.0, heat[q] + d * 8); }
                            sum += s / (px.size() * 0.75); got++;
                        }
                        last[k] = px; p2 = std::move(p1); p1 = std::move(px);
                    }
                    if (k < 2) { jump[k] = got ? sum / got : -1; if (!heat.empty()) writePng(shotDir + "/flicker_" + std::to_string(sc) + (k ? "_now.png" : "_was.png"), cw, ch, heat); }
                }
                noDrops = false; settings.filmFx = keepFilm;
                char t[200]; snprintf(t, sizeof t, "flicker, %s: %.3f as it was, %.3f now", sc ? "rain and hill fog" : "god rays", jump[0], jump[1]); Log(t);
                if (sc) {
                    auto apart = [&](int a, int c) { double s = 0; for (size_t q = 0; q < last[a].size() && q < last[c].size(); q++) s += std::abs((int)last[a][q] - (int)last[c][q]); return s / std::max<size_t>(1, last[a].size()); };
                    const double was = apart(0, 2), now = apart(1, 2); fogMissing = now < was * 0.5; snprintf(t, sizeof t, "hill fog: it changes the picture by %.2f as it was, by %.2f now%s", was, now, fogMissing ? " - FAILED" : ""); Log(t);
                }
            }
            for (int k = 0; k < 3; k++) {   // a thin layer on the ground: from the side, from above, and from above without it (smooth and full: no specks, no rings)
                DemoShot sh = find("house_noon"); info.hillFog = HillFog{}; if (k < 2) { info.hillFog.amount = 1; info.hillFog.low = -2; info.hillFog.high = 2; info.hillFog.cover = 1; info.hillFog.patch = 400; }
                if (k) { sh.target = sh.eye + V3{ 1, 0, 1 }; sh.eye.y += 30; } take(sh, k == 0 ? "ground_fog" : k == 1 ? "ground_fog_above" : "ground_fog_none", LightStyle::Classic, false);
            }
            frameDt = keepDt; fogSteady = 1; info.hillFog = keepH; fogHistOk = false;
        }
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
        std::string sunProblem;
        {   // the sun moving on: its maps drawn a slice a frame, never one whole; and at the end the same picture as with every map drawn at once
            const float hour0 = settings.timeOfDay; auto one = [&] { RenderWorld(backRTV.Get()); swap->Present(0, 0); retired.clear(); }; noFades = false; for (int f = 0; f < 4; f++) one(); sunWhole = sunSwaps = 0; sunSliceMost = 0; uint64_t most = 0; const auto t0 = std::chrono::steady_clock::now();
            for (int f = 0; f < 160; f++) { settings.timeOfDay += (float)(24.0 / (60 * 20) / 60); one(); most = std::max(most, triSunShown); }   // (a day of 20 minutes at 60 frames a second)
            const int wholes = sunWhole, swaps = sunSwaps; const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); int rest = 0; for (; rest < 200 && (rest < 8 || sunBuild.on); rest++) one();
            std::vector<uint8_t> a, b; char path[256]; RenderWorld(backRTV.Get()); snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, "sun_moved"); SaveShot(path, &a); swap->Present(0, 0); retired.clear(); noFades = true; for (bool& o : cascStaticOk) o = false; one(); one(); const uint64_t whole = triSunShown; for (bool& o : cascStaticOk) o = false; one(); const uint64_t allAt = triSunShown;
            RenderWorld(backRTV.Get()); snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, "sun_moved_at_once"); SaveShot(path, &b); swap->Present(0, 0); retired.clear(); double diff = 0; size_t many = 0; for (size_t i = 0; i < std::min(a.size(), b.size()); i++) { const int d = std::abs((int)a[i] - (int)b[i]); diff += d; many += d > 24; } diff /= std::max<size_t>(1, a.size()); const double bad = 100.0 * many / std::max<size_t>(1, a.size());
            const bool good = wholes == 0 && swaps >= 4 && a.size() == b.size() && diff < 1.5 && bad < 1.0; char s[320]; snprintf(s, sizeof s, "sun moving: %s, %d maps drawn whole, %d in slices, most triangles in a frame %llu (all at once: %llu), settled after %d frames, differs by %.3f, %.2f%% clearly, %.0f ms a frame", good ? "yes" : "FAILED", wholes, swaps, (unsigned long long)most, (unsigned long long)std::max(whole, allAt), rest, diff, bad, sec / 160 * 1000); Log(s); if (!good) sunProblem = "the sun's shadow maps in slices are wrong"; settings.timeOfDay = hour0;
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
                {   // a meadow with grass blades: as the game draws them, then with nothing skipped - the same picture, and what each costs
                    const BlockDef g0 = reg.get(G); auto redo = [&] { latestSeq.clear(); for (int x = -3; x <= 3; x++) for (int z = -3; z <= 3; z++) for (int y = -1; y <= 1; y++) world->dirty.insert(chunkOf(px + x * 16, gy + y * 16, pz + z * 16)); };
                    { BlockDef g = g0; g.grass = true; g.grassHeight = 0.35f; g.grassDensity = 0.65f; reg.put(G, g); } redo();
                    DemoShot ms{ "meadow", { px - 0.5, gy + 2.6, pz - 9.5 }, { px + 0.5, gy + 1.0, (double)pz }, 13.0f }; bool keepFps = settings.showFps;
                    for (int how = 0; how < 3; how++) {
                        grassAll = how == 1; if (how == 2) settings.grassDistance = 0;
                        if (how < 2) take(ms, how ? "grass_blades_nothing_skipped" : "grass_blades", LightStyle::Classic, false);
                        settings.showFps = true; gpuT.ms.clear(); for (int f = 0; f < 40; f++) { GpuBegin(); RenderWorld(backRTV.Get()); GpuEnd(); swap->Present(0, 0); retired.clear(); CollectMeshes(); }
                        Log(std::string("grass blades, ") + (how == 0 ? "as the game draws them" : how == 1 ? "nothing skipped" : "off") + ": " + std::to_string(gpuT.ms["grass blades"]) + " ms, with the blocks " + std::to_string(gpuT.ms["blocks and models"] + gpuT.ms["grass blades"]) + " ms, on " + std::to_string(grassDrawn) + " grass tops, " + std::to_string(grassBlades) + " blades");
                    }
                    settings.showFps = keepFps; settings.grassDistance = keepG; grassAll = false; reg.put(G, g0); redo();
                }
                if (BlockId M = reg.find("metal"), Lm = reg.find("lamp"); M && Lm) {   // a metal hall with lamps in its roof and an open end. Reusing reflections must not show: standing still two frames are the same (it flickered), walking backwards it is the picture every pixel traced gives (lamps dragged stripes)
                    std::vector<std::pair<I3, BlockId>> was; const int h0 = gy + 14; for (int x = -7; x <= 7; x++) for (int y = 0; y <= 9; y++) for (int z = -12; z <= 12; z++) { const bool wall = std::abs(x) == 7 || y == 0 || y == 9 || z == -12; was.push_back({ I3{ px + x, h0 + y, pz + z }, world->get(px + x, h0 + y, pz + z) }); world->set(px + x, h0 + y, pz + z, !wall ? AIR : y == 9 && std::abs(x) % 4 == 0 && (z + 12) % 5 == 3 ? Lm : M); }
                    DemoShot hs{ "hall", { px + 0.5, h0 + 4.5, pz + 9.5 }, { px + 0.5, h0 + 3.0, pz - 12.0 }, 11.0f }; const int keepR = settings.reflections; const bool keepU = settings.reflectReuse, keepF = settings.filmFx, keepN = noFades, keepRT = settings.rayTracing; settings.reflections = 1; settings.rayTracing = true; settings.filmFx = false; noDrops = true; noFades = false; floorAge = 9;
                    settings.reflectReuse = true; take(hs, "metal_hall", LightStyle::Classic, false); const V3 f0 = player.feet; auto frames = [&](int k, double step, std::vector<uint8_t>* a, std::vector<uint8_t>* b) { noFades = true; for (int f = 0; f < 4; f++) { lampScanAge = 9; camPos = player.eye(); UpdateLampProxies(0.1); RenderWorld(backRTV.Get()); swap->Present(0, 0); retired.clear(); } noFades = false;   // (first its sun shadows and its lamps, whole)
                        for (int f = 0; f < k; f++) { player.feet.z += step; RenderWorld(backRTV.Get()); if (a && f == k - 2) SaveShot("", a); if (b && f == k - 1) SaveShot("", b); swap->Present(0, 0); retired.clear(); } };
                    auto off = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, double& big) { double s = 0; size_t n = 0, far1 = 0; if (a.size() != b.size() || a.empty()) return -1.0; for (size_t q = 0; q < a.size(); q++) { if ((q & 3) == 3) continue; const int d = std::abs((int)a[q] - (int)b[q]); s += d; far1 += d > 20; n++; } big = 100.0 * far1 / n; return s / n; };
                    double still[2], walk = 0, big[3] = {}; std::vector<uint8_t> a, b, c; for (int k = 0; k < 2; k++) { settings.reflectReuse = k == 0; player.feet = f0; frames(24, 0, &a, &b); still[k] = off(a, b, big[k]); }
                    settings.reflectReuse = true; player.feet = f0; player.feet.z -= 24 * 0.08; frames(24, 0.08, nullptr, &a); settings.reflectReuse = false; player.feet = f0; player.feet.z -= 24 * 0.08; frames(24, 0.08, nullptr, &c); walk = off(a, c, big[2]); writePng(shotDir + "/metal_hall_walking.png", cw, ch, a); writePng(shotDir + "/metal_hall_walking_all_traced.png", cw, ch, c);
                    const bool good = still[0] >= 0 && still[0] < still[1] + 0.1 && big[0] < big[1] + 0.05 && walk >= 0 && walk < 2.5; char t[260]; snprintf(t, sizeof t, "metal hall: standing still a frame changes %.3f (%.3f %% a lot), every pixel traced %.3f (%.3f %%); walking, reused against traced %.3f (%.3f %% a lot)%s", still[0], big[0], still[1], big[1], walk, big[2], good ? "" : " - PROBLEM"); Log(t);
                    player.feet = f0; settings.reflectWater = true; frames(2, 0, nullptr, &a); writePng(shotDir + "/metal_hall_water_only.png", cw, ch, a); Log(std::string("metal hall, reflections only on water: the mirror is ") + (lastMirror.valid ? "STILL DRAWN" : "not drawn")); if (lastMirror.valid && quickProblem.empty()) quickProblem = "a metal floor is mirrored though only water should be"; settings.reflectWater = false;
                    settings.reflections = keepR; settings.reflectReuse = keepU; settings.filmFx = keepF; settings.rayTracing = keepRT; noDrops = false; noFades = keepN; floorAge = 9; for (size_t k = was.size(); k-- > 0;) world->set(was[k].first.x, was[k].first.y, was[k].first.z, was[k].second);
                }
                if (BlockId W = reg.find("water")) {   // a lake, with the whole mirror picture and with rays alone; what the water costs the card with each
                    std::vector<std::pair<I3, BlockId>> was; auto put = [&](int x, int y, int z, BlockId b) { was.push_back({ I3{ x, y, z }, world->get(x, y, z) }); world->set(x, y, z, b); };
                    for (int x = -13; x <= 13; x++) for (int z = -13; z <= 13; z++) {
                        const bool shore = std::max(std::abs(x), std::abs(z)) > 11, step = std::max(std::abs(x), std::abs(z)) == 11;
                        for (int y = gy - 4; y <= gy + 8; y++) put(px + x, y, pz + z, y > gy ? AIR : shore || y == gy - 4 || (step && y < gy) ? S : W);
                    }
                    for (int k = -1; k <= 1; k++) for (int y = 1; y <= 4 + k; y++) put(px + k * 5, gy + y, pz + 12, k ? C : S);   // (three pillars on the far shore: to mirror)
                    DemoShot ls{ "lake", { px + 0.5, gy + 3.2, pz - 12.5 }, { px + 0.5, gy + 0.5, (double)pz + 4 }, 15.0f }; const bool keepP = settings.planarFloors, keepShow = settings.showFps; const int keepR = settings.reflections; settings.reflections = 1;
                    for (int how = 0; how < 2; how++) {
                        settings.planarFloors = how == 0; floorAge = 9; take(ls, how ? "lake_rays" : "lake_mirror", LightStyle::Classic, false);
                        settings.showFps = true; gpuT.ms.clear(); for (int f = 0; f < 30; f++) { GpuBegin(); RenderWorld(backRTV.Get()); GpuEnd(); swap->Present(0, 0); retired.clear(); CollectMeshes(); } settings.showFps = keepShow;
                        Log(std::string("lake, ") + (how ? "with rays: " : "with the mirror picture: ") + std::to_string(gpuT.ms["water"]) + " ms, the mirror view " + std::to_string(gpuT.ms["mirror view"]) + " ms, mirror " + (lastMirror.valid ? "on" : "off"));
                    }
                    {   // the mirrored world drawn only where the lake shows: the same picture as with all of it (twice, to know what the waves change by themselves); and nothing drawn looking away
                        settings.planarFloors = true; decltype(Pic::px) pic[3]; double ms[3] = {}; settings.showFps = true;
                        for (int k = 0; k < 3; k++) { mirrorNarrow = k == 2; floorAge = 9; take(ls, k == 2 ? "lake_cut" : "lake_whole", LightStyle::Classic, false); pic[k] = pics.back().px; pics.pop_back(); gpuT.ms.clear(); for (int f = 0; f < 20; f++) { GpuBegin(); RenderWorld(backRTV.Get()); GpuEnd(); swap->Present(0, 0); retired.clear(); } ms[k] = gpuT.ms["mirror view"]; }
                        auto differ = [&](int i, int j) { size_t off = 0; const size_t n = std::min(pic[i].size(), pic[j].size()); for (size_t q = 0; q < n; q++) off += std::abs((int)pic[i][q] - (int)pic[j][q]) > 12; return n ? 100.0 * (double)off / (double)n : 100.0; };
                        const double alone = differ(0, 1), cut = differ(1, 2); char l[240]; snprintf(l, sizeof l, "lake, the mirror only where it shows: %.3f %% of the picture differs (by itself %.3f %%), the mirror view %.2f ms instead of %.2f", cut, alone, ms[2], ms[1]); Log(l);
                        if (cut > alone * 3 + 0.2 && quickProblem.empty()) quickProblem = "the lake's mirror cut to where it shows changes the picture";
                        DemoShot away = ls; away.target = { ls.eye.x, ls.eye.y + 3, ls.eye.z - 12 }; floorAge = 9; take(away, "lake_away", LightStyle::Classic, false); pics.pop_back(); Log(std::string("looking away from the lake: the mirror is ") + (lastMirror.valid ? "STILL DRAWN" : "not drawn")); if (lastMirror.valid && quickProblem.empty()) quickProblem = "the lake's mirror is drawn though no water shows"; settings.showFps = keepShow; mirrorNarrow = true;
                    }
                    settings.planarFloors = true; settings.reflectWater = true; floorAge = 9; take(ls, "lake_water_only", LightStyle::Classic, false); Log(std::string("lake, reflections only on water: its mirror is ") + (lastMirror.valid ? "on" : "OFF")); if (!lastMirror.valid && quickProblem.empty()) quickProblem = "only water should be mirrored, and it isn't"; settings.reflectWater = false;
                    settings.planarFloors = true;   // the foam round the banks, close: along your own bank and round a stone; then from above
                    put(px - 7, gy, pz - 8, S); put(px - 7, gy + 1, pz - 8, S); put(px - 6, gy, pz - 8, S);
                    take(DemoShot{ "shore", { px - 11.5, gy + 2.7, pz - 12.5 }, { px - 6.5, gy + 0.5, pz - 7.0 }, 13.0f }, "lake_foam", LightStyle::Classic, false);
                    take(DemoShot{ "shore", { px + 0.5, gy + 14.0, pz - 9.0 }, { px + 0.5, gy + 0.5, pz + 0.5 }, 13.0f }, "lake_foam_above", LightStyle::Classic, false);
                    if (BlockId L = reg.find("lava")) {   // the same as a pool of lava, with a fall
                        for (int x = -11; x <= 11; x++) for (int z = -11; z <= 11; z++) for (int y = gy - 3; y <= gy; y++) if (world->get(px + x, y, pz + z) == W) put(px + x, y, pz + z, L);
                        for (int k = 0; k < 3; k++) { for (int y = 1; y <= 5; y++) put(px - 1 + k, gy + y, pz + 12, S); for (int y = 1; y <= 5; y++) put(px - 1 + k, gy + y, pz + 11, L); }
                        take(DemoShot{ "lava", { px + 0.5, gy + 4.2, pz - 11.5 }, { px + 0.5, gy + 0.5, pz + 2.0 }, 17.0f }, "lake_lava", LightStyle::Classic, false);
                        take(DemoShot{ "lava", { px + 4.5, gy + 3.2, pz + 3.0 }, { px + 0.5, gy + 1.5, pz + 11.0 }, 23.0f }, "lake_lava_night", LightStyle::Classic, true);
                    }
                    settings.planarFloors = keepP; settings.reflections = keepR; floorAge = 9; for (size_t k = was.size(); k-- > 0;) world->set(was[k].first.x, was[k].first.y, was[k].first.z, was[k].second);
                }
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
        {   // Ashen (the Dark Souls look and air), then Lorey's dark zones: at the edge, deep inside, and their wall of fog from outside
            DemoShot ash = find("house_noon"); ash.env = "ashen"; ash.weather = "overcast"; ash.hour = 14.5f; shotLook = "Ashen";
            take(ash, "ashen_day", LightStyle::Classic, false); pics.back().loose = true;
            ash.hour = 18.4f; take(ash, "ashen_dusk", LightStyle::Classic, false); pics.back().loose = true;
            V3 e = ash.eye, d = ash.target - ash.eye;
            {   // a background to judge the fog by (Lorey's concept: far shapes stay readable): dead trees and a ruined tower behind the house
                BlockId L = reg.find("log"), T = reg.find("cobblestone"); double hl = std::sqrt(d.x * d.x + d.z * d.z); V3 f{ d.x / hl, 0, d.z / hl }, r{ f.z, 0, -f.x };
                auto ground = [&](int x, int z) { for (int y = 40; y > -40; y--) { BlockId v = world->get(x, y, z); if (v != AIR && !reg.get(v).liquid) return y + 1; } return 0; };
                const double at[7][2] = { { 14, -9 }, { 19, 7 }, { 25, -4 }, { 31, 11 }, { 38, -13 }, { 46, 3 }, { 55, -7 } };
                if (L) for (int i = 0; i < 7; i++) {
                    V3 p = ash.target + f * at[i][0] + r * at[i][1]; int x = ifloor(p.x), z = ifloor(p.z), g = ground(x, z), h = 6 + (i * 5) % 4;
                    for (int y = 0; y < h; y++) world->set(x, g + y, z, L);
                    for (int k = 1; k <= 2; k++) { world->set(x + k, g + h - 2 + k / 2, z, L); world->set(x - 1, g + h - 1 - k / 2, z + k, L); }   // (two bare branches)
                }
                if (T) { V3 p = ash.target + f * 36 + r * -2; int x0 = ifloor(p.x), z0 = ifloor(p.z), g = ground(x0, z0);
                    for (int y = 0; y < 13; y++) for (int dx = 0; dx < 3; dx++) for (int dz = 0; dz < 3; dz++) if ((dx != 1 || dz != 1) && !(y > 9 && (dx + dz + y) % 3 == 0)) world->set(x0 + dx, g + y, z0 + dz, T); }
                waitLoaded();
            }
            EnvZone z; z.name = "A swallowed place"; z.env = "dark"; z.look = "Dark zone"; z.dark = true;
            z.lo = { ifloor(e.x) - 60, ifloor(e.y) - 24, ifloor(e.z) - 60 }; z.hi = { ifloor(e.x) + 60, ifloor(e.y) + 40, ifloor(e.z) + 60 };
            z.deep = 240; shotZones = { z }; ash.hour = 14.5f;
            take(ash, "dark_zone_edge", LightStyle::Classic, false); pics.back().loose = true;
            shotZones[0].deep = 12; take(ash, "dark_zone_deep", LightStyle::Classic, false); pics.back().loose = true;
            EnvZone w = z; w.deep = 40;   // (from outside: its near side 6 blocks ahead, across the view)
            if (std::fabs(d.x) > std::fabs(d.z)) { int s = d.x > 0 ? 1 : -1; int nearX = ifloor(e.x) + 6 * s; w.lo.x = s > 0 ? nearX : nearX - 120; w.hi.x = s > 0 ? nearX + 120 : nearX; }
            else { int s = d.z > 0 ? 1 : -1; int nearZ = ifloor(e.z) + 6 * s; w.lo.z = s > 0 ? nearZ : nearZ - 120; w.hi.z = s > 0 ? nearZ + 120 : nearZ; }
            w.hi.y = ifloor(e.y) + 10; shotZones = { w };
            if (BlockId L = reg.find("log")) {   // two pillars with a face exactly on its border, one just inside and one just outside (faces there once flickered between in and out)
                const bool alongX = std::fabs(d.x) > std::fabs(d.z); const int sg = (alongX ? d.x : d.z) > 0 ? 1 : -1, at = ifloor(alongX ? e.x : e.z) + 6 * sg, y0 = ifloor(e.y) - 4;
                for (int y = 0; y < 8; y++) for (int w2 = 0; w2 < 2; w2++) { int i0 = ifloor(alongX ? e.z : e.x);
                    if (alongX) { world->set(at, y0 + y, i0 - 3 - w2, L); world->set(at - sg, y0 + y, i0 + 3 + w2, L); } else { world->set(i0 - 3 - w2, y0 + y, at, L); world->set(i0 + 3 + w2, y0 + y, at - sg, L); } }
                waitLoaded();
            }
            take(ash, "dark_zone_wall", LightStyle::Classic, false); pics.back().loose = true;
            shotZones = { z }; shotZones[0].deep = 30; { double hl = std::sqrt(d.x * d.x + d.z * d.z); shotLantern = true; shotLanternAt = ash.eye + V3{ d.x / hl, 0, d.z / hl } * 3.2 + V3{ d.z / hl, 0, -d.x / hl } * 1.6 + V3{ 0, -0.6, 0 }; }   // (the light at his side, as in play)
            take(ash, "dark_zone_lantern", LightStyle::Classic, false); pics.back().loose = true; shotLantern = false;
            {   // a drawn outline (an L), its corner ahead, seen from outside; then its beacon lit: the light half way through it
                const double hl = std::sqrt(d.x * d.x + d.z * d.z); const V3 f{ d.x / hl, 0, d.z / hl }, r{ f.z, 0, -f.x }; EnvZone o = z; o.deep = 20; o.pts.clear();
                for (auto& q : { std::pair<double, double>{ 7, 2 }, { 7, 60 }, { 60, 60 }, { 60, -60 }, { 24, -60 }, { 24, 2 } }) { V3 p = e + f * q.first + r * q.second; o.pts.push_back({ p.x, p.z }); } o.fit(); o.hi.y = ifloor(e.y) + 14;
                shotZones = { o }; take(ash, "dark_zone_drawn", LightStyle::Classic, false); pics.back().loose = true;
                EnvZone l = z; l.deep = 30; const V3 bq = e + f * 9 + r * 2.4; I3 g{ ifloor(bq.x), ifloor(e.y) + 6, ifloor(bq.z) }; while (g.y > e.y - 14 && !SolidAt(g.x, g.y - 1, g.z)) g.y--;
                WorldObject b; b.id = nextObjId++; b.model = "@beacon"; ApplyPreset(b); b.pos = { g.x + 0.5, (double)g.y, g.z + 0.5 }; objects.push_back(b); RebuildSolids(); l.lift(LightAt(b), 1e6); l.front = 26; shotZones = { l };
                take(ash, "dark_zone_lifting", LightStyle::Classic, false); pics.back().loose = true; objects.pop_back(); RebuildSolids();
            }
            shotZones.clear(); shotLook.clear(); UpdateLook(0, true);
        }
        {   // the built-in chest and lever: shut, half open, open; up, down
            DemoShot s = find("house_noon"); s.env = "temperate"; s.weather = "clear"; s.hour = 10.5f; const size_t n0 = objects.size(); const int gx = ifloor(s.eye.x) + 30, gz = ifloor(s.eye.z) + 30, gy = 60; const BlockId fl = reg.find("cobblestone");
            for (int x = -5; x <= 5; x++) for (int z = -4; z <= 5; z++) world->set(gx + x, gy - 1, gz + z, fl);
            const float at[5] = { 0, 0.5f, 1, 0, 1 }; const float off[5] = { -2.4f, -1.2f, 0, 1.2f, 2.1f };
            for (int k = 0; k < 5; k++) { WorldObject o; o.id = nextObjId++; o.model = k < 3 ? "@chest" : "@lever"; ApplyPreset(o); o.pos = { gx + 0.5 + off[k], (double)gy, gz + 0.5 }; o.yaw = 155; objects.push_back(o);
                const MeshModel& m = meshModels[o.model]; if (at[k] > 0 && !m.clips.empty()) { ModelGpu& g = doorGpu[o.id]; UploadMeshVerts(g, m, m.posed(0, at[k] * m.clips[0].length)); g.mesh = true; g.tex = GpuModel(o.model).tex; } }
            RebuildSolids(); waitLoaded(); s.eye = { gx + 0.3, gy + 1.7, gz - 2.9 }; s.target = { gx + 0.4, gy + 0.45, gz + 0.5 }; take(s, "chest_and_lever", LightStyle::Classic, false); pics.back().loose = true;
            objects.resize(n0); doorGpu.clear(); RebuildSolids();
        }
        {   // a beacon in a dark zone, just lit: its bowl, its fire, the light on its way through the pillars
            DemoShot s = find("house_noon"); s.env = "dark"; s.weather = "clear"; s.hour = 13; const size_t n0 = objects.size(); const int gx = ifloor(s.eye.x) + 30, gz = ifloor(s.eye.z) - 40, gy = 60; const BlockId fl = reg.find("cobblestone"), wl = reg.find("stone");
            for (int x = -22; x <= 22; x++) for (int z = -6; z <= 40; z++) world->set(gx + x, gy - 1, gz + z, fl);
            for (int k = 0; k < 5; k++) for (int y = 0; y < 6; y++) for (int q = -1; q <= 1; q += 2) world->set(gx + q * 5, gy + y, gz + 4 + k * 7, wl);
            WorldObject b; b.id = nextObjId++; b.model = "@beacon"; ApplyPreset(b); b.pos = { gx + 0.5, (double)gy, gz + 6.5 }; objects.push_back(b); RebuildSolids(); waitLoaded();
            EnvZone z; z.name = "Beacon test"; z.env = "dark"; z.look = "Dark zone"; z.dark = true; z.deep = 14; z.lo = { gx - 40, gy - 10, gz - 40 }; z.hi = { gx + 40, gy + 30, gz + 60 }; z.lift(LightAt(b), 1e6); z.front = 15; for (int k = 0; k < 90; k++) UpdateParticles(1 / 60.0);
            shotZones = { z }; shotLook = "Dark zone"; s.eye = { gx + 1.6, gy + 2.2, gz + 0.6 }; s.target = { gx + 0.5, gy + 2.0, gz + 6.5 }; take(s, "beacon_lit", LightStyle::Classic, false); pics.back().loose = true;
            shotZones.clear(); shotLook.clear(); UpdateLook(0, true); objects.resize(n0); RebuildSolids();
        }
        {   // contraptions: a windmill part of the way round, a drawbridge half up (picked and made as the tool does it)
            DemoShot s = find("house_noon"); s.env = "temperate"; s.weather = "clear"; s.hour = 10.5f; const size_t n0 = objects.size(); const int gx = ifloor(s.eye.x) - 40, gz = ifloor(s.eye.z) - 40, gy = 60; const BlockId fl = reg.find("cobblestone"), wl = reg.find("stone"), wd = reg.find("planks"), lg = reg.find("log");
            for (int x = -10; x <= 10; x++) for (int z = -6; z <= 8; z++) if (!(x >= 3 && x <= 5 && z >= -3 && z <= 2)) world->set(gx + x, gy - 1, gz + z, fl);
            for (int y = 0; y < 9; y++) for (int x = -7; x <= -4; x++) for (int z = 1; z <= 4; z++) world->set(gx + x, gy + y, gz + z, wl);
            auto make = [&](std::array<int, 3> pv, double deg) { turnOwn = false; turnPivotAt = pv; turnPivotOn = true; turnTool = turnGuess(turnPick, pv); const size_t k = objects.size(); MakeContraption(); if (objects.size() > k) { TurnRun r; r.set = true; r.a = deg; turnRun[objects.back().id] = r; } };
            for (int k = -4; k <= 4; k++) for (int a = 0; a < 2; a++) { std::array<int, 3> c{ gx - 6 + (a ? 0 : k), gy + 6 + (a ? k : 0), gz }; world->set(c[0], c[1], c[2], k ? wd : lg); turnPick.insert(c); if (std::abs(k) > 1) { std::array<int, 3> d{ c[0] + (a ? 1 : 0), c[1] + (a ? 0 : 1), c[2] }; world->set(d[0], d[1], d[2], wd); turnPick.insert(d); } }
            make({ gx - 6, gy + 6, gz }, 25);
            for (int x = 3; x <= 5; x++) for (int z = -3; z <= 2; z++) { world->set(gx + x, gy - 1, gz + z, wd); turnPick.insert({ gx + x, gy - 1, gz + z }); }
            make({ gx + 4, gy - 1, gz + 2 }, 0); if (objects.size() == n0 + 2) turnRun[objects.back().id].a = objects.back().turn.angle * 0.45;
            const bool two = objects.size() == n0 + 2 && objects[n0].turn.how == 0 && objects[n0 + 1].turn.how == 1; Log(std::string("contraptions: ") + (two ? "a windmill and a drawbridge made" : "making them FAILED"));
            previewPlatforms = true; RebuildSolids(); waitLoaded(); s.eye = { gx + 0.5, gy + 3.6, gz - 12.0 }; s.target = { gx - 0.5, gy + 3.0, gz + 0.0 }; take(s, "contraptions", LightStyle::Classic, false); pics.back().loose = true;
            previewPlatforms = false; ContraptionsStop(); objects.resize(n0); RebuildSolids(); sel = Sel::World; selIndex = -1;
            {   // the tool as a hand uses it: "Make" without a pivot, P with the mouse free, the pivot by a click; then a button in the world works what was made
                std::string bad; const bool cap = captured, tm = toolMode, tv = toolValid; const int ts = toolSel; const Hit th = toolHit; captured = false; toolMode = true; toolSel = 10; turnOwn = false; turnPivotOn = false; turnPick.clear(); turnTool = TurnSettings{}; MakeContraption(); if (objects.size() != n0) bad += " made one of nothing;";
                for (int x = 0; x < 4; x++) for (int z = 0; z < 2; z++) { world->set(gx + x, gy + 12, gz + z, wd); turnPick.insert({ gx + x, gy + 12, gz + z }); } MakeContraption(); const bool made = objects.size() == n0 + 1 && objects.back().kind == ObjKind::Contraption;
                if (!made || !turnPick.empty() || world->get(gx + 1, gy + 12, gz) != AIR) bad += " no contraption without a pivot;"; else { const V3 pv = objects.back().turn.pivot; if (std::fabs(pv.x - 2) + std::fabs(pv.y - 0.5) + std::fabs(pv.z - 1) > 1e-6) bad += " it doesn't turn round its middle;"; }
                toolHit = Hit{}; toolHit.x = gx; toolHit.y = gy + 12; toolHit.z = gz; toolValid = true; turnPivotOn = false; OnKey('P', false); if (!turnPivotOn || turnPivotAt[0] != gx) bad += " P does nothing while the mouse is free;";
                turnPivotOn = false; turnPivotNext = true; TurnToolClick(true, false, true); if (!turnPivotOn || turnPivotNext || !turnPick.empty()) bad += " choosing the pivot by a click;";
                if (made) { WorldObject& c = objects.back(); c.turn.how = 1; c.turn.on = false; const uint32_t id = c.id; WorldObject b; b.id = nextObjId++; b.kind = ObjKind::Button; b.use.opens = c.name; WorkThings(b, 2, true); if (!evHeld.count(id)) bad += " a button doesn't work it;"; WorkThings(b, 2, true); if (evHeld.count(id)) bad += " a second press doesn't bring it back;"; evHeld.erase(id); }
                Log("the contraption tool: " + (bad.empty() ? std::string("made without a pivot, P with the mouse free, the pivot by a click, a button works it") : "FAILED:" + bad)); if (!bad.empty()) quickProblem = "the contraption tool:" + bad;
                turnPick.clear(); turnPivotOn = turnLastOn = turnOwn = turnPivotNext = false; turnTool = TurnSettings{}; captured = cap; toolMode = tm; toolSel = ts; toolValid = tv; toolHit = th; ContraptionsStop(); objects.resize(n0); RebuildSolids(); sel = Sel::World; selIndex = -1;
            }
            {   // stairs turned on their way from one place to the next, a gate half up in its frame, the two buttons and a floor plate
                for (int k = 0; k < 6; k++) for (int w = 0; w < 2; w++) for (int y = 0; y <= k; y++) if (y >= k - 1) { world->set(gx - 1 - k, gy + y, gz + w, wl); turnPick.insert({ gx - 1 - k, gy + y, gz + w }); }
                turnOwn = true; turnPivotAt = { gx, gy, gz }; turnPivotOn = true; turnTool = TurnSettings{}; turnTool.how = 3; turnTool.axis = 1; MakeContraption(); const bool a = objects.size() == n0 + 1; if (a) { TurnRun r; r.set = true; r.a = 35; turnRun[objects.back().id] = r; }
                for (int y = 0; y < 5; y++) for (int x : { 4, 8 }) world->set(gx + x, gy + y, gz + 1, wl);
                for (int x = 5; x <= 7; x++) { world->set(gx + x, gy + 5, gz + 1, wl); for (int y = 0; y < 4; y++) { world->set(gx + x, gy + y, gz + 1, lg); turnPick.insert({ gx + x, gy + y, gz + 1 }); } }
                turnOwn = true; turnPivotOn = false; turnTool = TurnSettings{}; turnTool.how = 4; turnTool.on = false; turnTool.slide = { 0, 4, 0 }; MakeContraption(); const bool b = objects.size() == n0 + 2; if (b) { TurnRun r; r.set = true; r.a = 1.8; turnRun[objects.back().id] = r; }
                int k = 0; for (const char* m : { "@button", "@button-wall", "@plate" }) { WorldObject o; o.id = nextObjId++; o.model = m; ApplyPreset(o); o.yaw = 180; o.pos = k == 0 ? V3{ gx + 1.5, (double)gy, gz - 4.5 } : k == 1 ? V3{ gx + 4.5, gy + 1.2, gz + 1.0 } : V3{ gx + 3.5, (double)gy, gz - 5.0 }; objects.push_back(o); k++; }
                previewPlatforms = true; RebuildSolids(); waitLoaded(); Log(std::string("contraptions: stairs and a gate ") + (a && b ? "made" : "FAILED")); s.eye = { gx + 1.5, gy + 4.4, gz - 11.0 }; s.target = { gx + 1.0, gy + 1.6, gz + 0.5 }; take(s, "contraption_places", LightStyle::Classic, false); pics.back().loose = true;
                previewPlatforms = false; ContraptionsStop(); objects.resize(n0); RebuildSolids(); sel = Sel::World; selIndex = -1;
            }
        }
        {   // a loading zone: a doorway in a wall, the black spilling out - from the front, from the side
            DemoShot s = find("house_noon"); s.env = "temperate"; s.weather = "clear"; s.hour = 10.5f; const size_t n0 = objects.size(); const int gx = ifloor(s.eye.x) - 40, gz = ifloor(s.eye.z) + 40, gy = 60; const BlockId fl = reg.find("cobblestone"), wl = reg.find("stone");
            for (int x = -7; x <= 7; x++) for (int z = -9; z <= 4; z++) { world->set(gx + x, gy - 1, gz + z, fl); if (z >= 0) for (int y = 0; y < 7; y++) if (std::abs(x) > 1 || y > 3 || z > 3) world->set(gx + x, gy + y, gz + z, wl); }
            WorldObject o; o.id = nextObjId++; o.model = "@loadzone"; ApplyPreset(o); o.pos = { gx + 0.5, (double)gy, gz + 1.5 }; o.yaw = 180; objects.push_back(o); RebuildSolids(); waitLoaded();
            s.eye = { gx + 0.5, gy + 2.0, gz - 7.0 }; s.target = { gx + 0.5, gy + 1.8, gz + 0.0 }; take(s, "loading_zone", LightStyle::Classic, false); pics.back().loose = true;
            {   // (the shot from the side stays the last one: the play tests begin where the camera was) far off in the fog: it sinks into it as everything does (it was pitch black at any distance); near, it is black. And a dark zone's wall, near and far
                const HillFog keepF = info.hillFog; const std::string clear = s.weather; auto mid = [&](double x, double y) { const std::vector<uint8_t>& p = pics.back().px; double v = 0; int c = 0; for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) { const size_t q = ((size_t)(ch * y + j) * cw + (size_t)(cw * x + i)) * 4; if (q + 2 < p.size()) { v += (p[q] + p[q + 1] + p[q + 2]) / 3.0; c++; } } return c ? v / c : -1; }; const double closeBy = mid(0.5, 0.5);   // (the picture before: near, clear air)
                s.weather = find("foggy").weather; info.hillFog = HillFog{}; info.hillFog.amount = 1; info.hillFog.low = (float)gy - 3; info.hillFog.high = (float)gy + 5; info.hillFog.cover = 1; info.hillFog.patch = 400;
                s.eye = { gx + 0.5, gy + 2.0, gz - 3.5 }; s.target = { gx + 0.5, gy + 1.8, gz + 0.0 }; take(s, "loading_zone_near_fog", LightStyle::Classic, false); pics.back().loose = true;
                s.eye = { gx + 0.5, gy + 2.0, gz - 60.0 }; take(s, "loading_zone_far_fog", LightStyle::Classic, false); pics.back().loose = true; const double farOff = mid(0.5, 0.5);
                const std::vector<EnvZone> keepS = shotZones; EnvZone z; z.name = "Far wall"; z.env = "dark"; z.look = "Dark zone"; z.dark = true; z.deep = 40; z.lo = { gx - 200, gy - 60, gz - 1 }; z.hi = { gx + 200, gy + 30, gz + 200 }; shotZones = { z };
                s.eye = { gx + 0.5, gy + 4.0, gz - 12.0 }; s.target = { gx + 12.0, gy + 4.0, gz + 0.0 }; take(s, "dark_wall_near_fog", LightStyle::Classic, false); pics.back().loose = true; s.eye = { gx + 0.5, gy + 4.0, gz - 110.0 }; s.target = { gx + 20.0, gy + 6.0, gz + 0.0 }; take(s, "dark_wall_far_fog", LightStyle::Classic, false); pics.back().loose = true;
                shotZones = {}; take(s, "dark_wall_none", LightStyle::Classic, false); pics.back().loose = true; shotZones = keepS; info.hillFog = keepF; s.weather = clear;
                const bool ok = closeBy >= 0 && closeBy < 4 && farOff > 60; char t[200]; snprintf(t, sizeof t, "loading zone in the fog: %.1f near, %.1f far off%s", closeBy, farOff, ok ? "" : " - FAILED"); Log(t); if (!ok) sunProblem = "a loading zone doesn't stand in the fog";
            }
            s.eye = { gx + 5.0, gy + 2.2, gz - 4.5 }; s.target = { gx + 0.5, gy + 1.0, gz - 0.5 }; take(s, "loading_zone_side", LightStyle::Classic, false); pics.back().loose = true;
            objects.resize(n0); RebuildSolids();
        }
        std::string titleProblem = blocked.empty() ? sunProblem : blocked;
        if (titleProblem.empty()) titleProblem = quickProblem;
        {   // the title screen, drawn through the interface as the game does (its fog shader too); then New Game all the way into play (it once crashed there)
            auto uiFrame = [&](float dt) {
                titleOld.clear();
                ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();
                if (titleOn) TitleFrame(dt);
                else if (playMode) { DrawHud(ImGui::GetForegroundDrawList()); ShrineFrame(ImGui::GetForegroundDrawList(), dt); GameMenu(dt); ZoneCover(ImGui::GetForegroundDrawList()); }   // (in play: the HUD too - bars, minimap, quest - and the game menu when open)
                TitleBlackFade(dt); ImGui::Render(); RenderMenuHero(dt);
                const float black[4] = { 0, 0, 0, 1 }; ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(backRTV.Get(), black);
                D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v);
                ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            };
            int uiPics = 0; auto uiBig = [&](const char* name, const std::function<void(ImDrawList*)>& own = nullptr) {   // the same at 1920 x 1080: only what it draws is kept
                const int w0 = rw, h0 = rh; rw = 1920; rh = 1080;
                for (int f = 0; f < 3; f++) {
                    titleOld.clear(); ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::GetIO().DisplaySize = ImVec2(1920, 1080); ImGui::NewFrame();
                    if (own) own(ImGui::GetForegroundDrawList()); else if (titleOn) TitleFrame(1 / 60.f); else if (playMode) { DrawHud(ImGui::GetForegroundDrawList()); ShrineFrame(ImGui::GetForegroundDrawList(), 1 / 60.f); GameMenu(1 / 60.f); }
                    ImGui::Render(); if (f == 2) { SaveDraw(shotDir + "/ui_" + name + ".png"); uiPics++; } RenderMenuHero(1 / 60.f); ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); swap->Present(0, 0); retired.clear();
                }
                rw = w0; rh = h0;
            };
            {   // the map editor: a dark zone drawn as its tool does it, a new beacon tied to it
                const std::vector<EnvZone> keepZones = info.zones; const size_t n0 = objects.size(); const float keepUi = settings.uiScale; info.zones.clear(); mapEdWin = true; mapEdZoom = 2; const float keepFont = ImGui::GetStyle().FontScaleMain; ImGui::GetStyle().FontScaleMain = keepFont * 0.55f; settings.uiScale = 0.6f; mapEdQueued = 0; mapEdQueue.clear();
                auto mapFrame = [&]() { titleOld.clear(); ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame(); ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(ImVec2((float)rw, (float)rh)); MapEditorWindow(); ImGui::Render(); const float black[4] = { 0, 0, 0, 1 }; ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(backRTV.Get(), black); D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); };
                for (int f = 0; f < 700 && (f < 4 || !mapEdQueue.empty()); f++) { mapFrame(); swap->Present(0, 0); retired.clear(); }
                const double x = mapEdCX, y = mapEdCZ; WorldObject b; b.id = nextObjId++; b.model = "@beacon"; ApplyPreset(b); b.name = "Hill beacon"; b.pos = { x + 6, 40, y - 4 }; objects.push_back(b); ZoneFromMap({ { x - 40, y - 24 }, { x - 6, y - 34 }, { x + 30, y - 20 }, { x + 22, y + 10 }, { x - 4, y + 4 }, { x - 20, y + 26 }, { x - 44, y + 12 } });
                const bool good = info.zones.size() == 1 && info.zones[0].drawn() && info.zones[0].beacon == b.id && mapEdSelKind == 4 && info.zones[0].hi.y - info.zones[0].lo.y >= 64; Log(std::string("map editor: a dark zone drawn, ") + (good ? "tied to the beacon inside it, heights " + std::to_string(info.zones[0].lo.y) + " to " + std::to_string(info.zones[0].hi.y) : "FAILED")); if (!good) titleProblem = "drawing a dark zone on the map didn't work";
                for (int f = 0; f < 3; f++) { mapFrame(); if (f < 2) { swap->Present(0, 0); retired.clear(); } }
                char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, "map_editor_dark_zone"); SaveShot(std::string(path)); swap->Present(0, 0); retired.clear(); Log(path);
                mapEdWin = false; if (world) { world->trackColumns = false; world->columnsChanged.clear(); } objects.resize(n0); info.zones = keepZones; ZonesSave(); mapEdSel = -1; mapEdSelKind = 0; settings.uiScale = keepUi; ImGui::GetStyle().FontScaleMain = keepFont;
            }
            for (int tab = 0; tab < 2; tab++) {   // the Player window's Echo and Animation sounds tabs
                const float keepFont = ImGui::GetStyle().FontScaleMain, keepUi = settings.uiScale; ImGui::GetStyle().FontScaleMain = keepFont * 0.55f; settings.uiScale = 0.6f; char path[256]; const ClipSounds keepCS = clipSounds;
                if (tab) clipSounds.read("{\"fps\":24,\"sets\":{\"step_rock\":{\"files\":[\"a.wav\",\"b.wav\"]},\"sword_swing\":{\"files\":[\"c.wav\"]}},\"clips\":{\"walk\":[]}}"); clipMissing = -1;
                for (int f = 0; f < 3; f++) {
                    titleOld.clear(); ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame(); ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(ImVec2((float)rw, (float)rh)); ImGui::Begin("Player - sounds test"); if (tab) ClipSoundsTab(); else { RoomTab(); UpdateRoom(1 / 60.0); } ImGui::End(); ImGui::Render();
                    const float black[4] = { 0, 0, 0, 1 }; ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(backRTV.Get(), black); D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
                    if (f == 2) { snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, tab ? "animation_sounds" : "echo_tab"); SaveShot(std::string(path)); Log(path); } swap->Present(0, 0); retired.clear();
                }
                clipSounds = keepCS; clipMissing = -1; roomTab = 0; roomProbe.clear(); ImGui::GetStyle().FontScaleMain = keepFont; settings.uiScale = keepUi;
            }
            {   // the Playtest gear tab: picked gear, his picture beside it (a chest stands in for him here)
                const PlayGear keepGear = game.playGear; const std::string bodyWas = game.player.bodyModel, pathWas = gamePath; gamePath.clear(); if (!meshModels.count(bodyWas)) game.player.bodyModel = "@chest"; game.playGear = PlayGear{}; game.playGear.on = true;
                for (int s = 0; s < (int)EquipSlot::Count; s++) for (const ItemDef& d : items.defs) if (slotTakes((EquipSlot)s, d.kind)) { game.playGear.eq.slot[s] = d.id; break; }
                const float keepFont = ImGui::GetStyle().FontScaleMain, keepUi = settings.uiScale; ImGui::GetStyle().FontScaleMain = keepFont * 0.55f; settings.uiScale = 0.6f; char path[256];
                for (int f = 0; f < 4; f++) {
                    titleOld.clear(); ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame(); ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(ImVec2((float)rw, (float)rh)); ImGui::Begin("Player - test"); PlayGearTab(); ImGui::End(); ImGui::Render(); RenderMenuHero(1 / 60.f);
                    const float black[4] = { 0, 0, 0, 1 }; ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(backRTV.Get(), black); D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
                    if (f == 3) { snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, "playtest_gear"); SaveShot(std::string(path)); Log(path); } swap->Present(0, 0); retired.clear();
                }
                const bool good = !bag.eq[EquipSlot::Weapon].empty() && bag.eq.slot == game.playGear.eq.slot && !gearShow && menuHeroSRV; Log(std::string("playtest gear: ") + (good ? "on him, as picked" : "FAILED")); if (!good) titleProblem = "the Playtest gear tab didn't work";
                game.playGear = keepGear; game.player.bodyModel = bodyWas; gamePath = pathWas; ImGui::GetStyle().FontScaleMain = keepFont; settings.uiScale = keepUi; bag.startWith(items);
            }
            const std::vector<EnemyDef> keepFoes = enemyBook.list; if (!DifficultyFoe()) {   // (no enemy here: a stand-in for the difficulty screen)
                MeshModel mm = meshModels["@chest"]; for (const char* c : { "s_idle", "s_guard" }) { AnimClip a; a.name = c; a.length = 1; mm.clips.push_back(a); } mm.name = "Stand-in"; meshModels["Stand-in"] = mm; EnemyDef d; d.id = "standin"; d.name = "Stand-in"; d.model = "Stand-in"; d.prefix = "s_"; enemyBook.list = { d };
            }
            OpenTitle(true);
            if (!titleOn) titleProblem = "the title screen didn't open";
            else {
                {   // the notes before the title: a picture of each
                    for (int k = 0; k < 3; k++) { openStep = k; openT = 3; openOut = -1; openSeen = false; uiFrame(0); swap->Present(0, 0); retired.clear(); openStep = k; openT = 3; uiFrame(0);
                        char pth[256]; snprintf(pth, sizeof pth, "%s/%02d_opening_%d.png", shotDir.c_str(), ++n, k + 1); Pic p; p.name = "opening_" + std::to_string(k + 1); p.night = true; p.loose = true; SaveShot(pth, &p.px); swap->Present(0, 0); retired.clear(); pics.push_back(std::move(p)); Log(pth); }
                    openStep = -1;
                }
                TitleMusicStop(); titleS.t = titleS.times.done + 2; titleS.skippable = true;   // (the finished title, whatever the music's timing)
                uiFrame(0); swap->Present(0, 0); retired.clear(); uiFrame(1 / 60.f);
                if (!psTitleFog) titleProblem = "the title's fog shader didn't build";
                char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, "title_screen");
                Pic p; p.name = "title_screen"; p.night = true; p.loose = true; SaveShot(path, &p.px); swap->Present(0, 0); retired.clear(); pics.push_back(std::move(p)); Log(path);
                for (TitleStep q : { TitleStep::Files, TitleStep::Naming }) { FlowOpen(q); flowT = 1; flowName = "Aren"; if (q == TitleStep::Files) { flowSaves[0].used = true; flowSaves[0].hero = "Aren"; flowSaves[0].talent = "Swordsman"; flowSaves[0].region = "The Lowlands"; flowSaves[0].level = 41; flowSaves[0].played = 34860; } uiBig(q == TitleStep::Files ? "files" : "naming"); }
                FlowReadSlots(); flowName.clear(); flow = TitleStep::None; uiBig("loading", [&](ImDrawList* dl) { DrawLoadingLook(dl, 0, 0, 1920, 1080); });
                OpenOptions(); optFade = 1; uiBig("title_options", [&](ImDrawList*) { OptionsFrame(1 / 60.f); }); CloseOptions();
                for (size_t i = 0; i < titleButtons.size(); i++) if (titleButtons[i] == TitleBtn::NewGame) TitleChoose((int)i);
                {   // New Game's screens: brightness, then the character creator (a stand-in where the project has no hero); each drawn a few frames, then Enter
                    const std::string bodyWas = game.player.bodyModel; if (!meshModels.count(bodyWas)) game.player.bodyModel = "@enemy-walker";
                    std::string steps; padLast = false;
                    for (int st = 0; st < 3 && flow != TitleStep::None; st++) {
                        steps += st == 0 ? "brightness" : st == 1 ? ", character creator" : ", difficulty"; if (st == 1) { CreatorPick(1, 2); CreatorPick(3, 5); CreatorPick(4, 6); CreatorPick(1, 0); }
                        for (int f = 0; f < 4; f++) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); }
                        flowT = 1; uiBig(st == 0 ? "brightness" : st == 1 ? "creator" : "difficulty");
                        if (st == 1) { for (int f = 0; f < 40; f++) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); } char shot[256]; snprintf(shot, sizeof shot, "%s/%02d_%s.png", shotDir.c_str(), ++n, "new_game_creator"); Pic p2; p2.name = "new_game_creator"; p2.night = true; p2.loose = true; SaveShot(shot, &p2.px); pics.push_back(std::move(p2)); Log(shot); }
                        if (st == 2) {   // the last level asks twice; no, and back to Normal
                            for (int q = 0; q < 6; q++) OnKey(VK_DOWN, false); OnKey(VK_RETURN, false); for (int f = 0; f < 90; f++) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); }
                            char shot[256]; snprintf(shot, sizeof shot, "%s/%02d_%s.png", shotDir.c_str(), ++n, "new_game_one_life"); SaveShot(std::string(shot)); swap->Present(0, 0); retired.clear();
                            const bool asked = flowAsk == 1 && flowHard == kOneLife; OnKey(VK_RETURN, false); const bool no = flowAsk == 0 && flow == TitleStep::Difficulty && !flowLeaving; for (int q = 0; q < 2; q++) OnKey(VK_UP, false); for (int f = 0; f < 60; f++) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); }
                            snprintf(shot, sizeof shot, "%s/%02d_%s.png", shotDir.c_str(), ++n, "new_game_difficulty"); SaveShot(std::string(shot)); swap->Present(0, 0); retired.clear(); steps += asked && no && flowHard == 3 ? " (asked, no, Hard)" : " (FAILED)"; if (!(asked && no && flowHard == 3)) titleProblem = "the difficulty screen didn't work";
                        }
                        OnKey(VK_RETURN, false);
                    }
                    enemyBook.list = keepFoes; steps += foeFor >= 0 ? ", an enemy stood there" : ", NO enemy";
                    Log("title flow: " + steps + (flowLeaving ? " - burning into the game as " + flowName + ", look " + flowLook.text() + (menuHeroSRV ? ", drawn live" : ", NOT drawn") : " - DIDN'T reach the burn"));
                    if (!flowLeaving) titleProblem = "New Game's screens didn't lead into the game"; if (flowLook.hair != 5 || flowLook.eyes != 6 || !menuHeroSRV) titleProblem = "the character creator didn't work"; game.player.bodyModel = bodyWas;
                }
                for (int f = 0; f < 40 && titleOn; f++) { uiFrame(0.1f); swap->Present(0, 0); retired.clear(); }
                bool played = playMode;
                if (played && journeySlot >= 0) {   // one life: dying ends the journey in its save, and nothing writes over it
                    const int slot = journeySlot; const bool hard = journeyHard == 3 && std::fabs(playRules.damageTaken / std::max(1e-3f, difficulty(3).damage)) < 5; journeyHard = kOneLife; SaveJourney(nullptr); play.cause = "tested it"; JourneyFell(); SaveGame g; const bool read = readSave(saveSlotPath(SavesHome(), slot), g);
                    const bool good = hard && read && g.fallen && g.fell == "tested it" && g.difficulty == kOneLife && journeySlot < 0 && journeyFell; Log(std::string("one life: ") + (good ? "the journey is over in its save, nothing writes to it any more" : "FAILED")); if (!good) titleProblem = "one life didn't end the journey"; journeyFell = false; journeyHard = kNormal; journeySlot = slot; SaveJourney(nullptr);   // (the journey back, for what is tested next)
                }
                if (playMode) { loadingOn = false; questLog.set(questBook, "Quick look", "Draw the HUD"); QuestSync(); }   // (past the loading screen: the HUD itself)
                for (int f = 0; f < 12; f++) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); }   // (the frames after it closed: where the freed textures crashed; then the HUD, its minimap built)
                if (playMode) Log(std::string("HUD: drawn, the minimap ") + (hudMapSRV ? "built" : "not built"));
                if (playMode && journeySlot >= 0) {   // a built game saves beside the player's own things, not into its pack
                    const std::string keepS = savedDir, dir = shotDir + "/built game \xC3\xBC"; std::error_code ec; fs::remove_all(fs::u8path(dir), ec); savedDir = dir; gameOnly = true; SaveJourney(nullptr); SaveGame g; const bool there = readSave(saveSlotPath(SavesHome(), journeySlot), g) && g.hero == heroName && TitleHasSave(); gameOnly = false; savedDir = keepS; fs::remove_all(fs::u8path(dir), ec);
                    Log(std::string("a built game's save: ") + (there ? "written and read" : "FAILED")); if (!there) titleProblem = "a built game couldn't save";
                }
                if (playMode) { bool saved = journeySlot >= 0 && std::filesystem::exists(saveSlotPath(SavesHome(), journeySlot)); Log(std::string("journey: ") + heroName + " the " + heroTalentName + (saved ? ", saved in slot " + std::to_string(journeySlot + 1) : ", NOT saved")); if (!saved) titleProblem = "the new journey wasn't saved"; }
                if (playMode) {   // the game menu: open, every tab drawn, an item picked up and put back, closed
                    {   // stand-ins for the game's own pictures (flat colours, their real sizes): the pack's icons, the codex
                        std::error_code ec; const std::string it = projectDir + "/ui/iron/items", cx = projectDir + "/ui/codex"; std::filesystem::create_directories(std::filesystem::u8path(it), ec); std::filesystem::create_directories(std::filesystem::u8path(cx), ec);
                        auto flatPic = [&](const std::string& p, int w, int h, uint32_t rgb) { std::vector<uint8_t> px((size_t)w * h * 4, 255); for (size_t i = 0; i < px.size(); i += 4) { px[i] = (uint8_t)(rgb >> 16); px[i + 1] = (uint8_t)(rgb >> 8); px[i + 2] = (uint8_t)rgb; } writePng(p, w, h, px); };
                        for (int i = 0; i < (int)ItemIcon::Count; i++) { const std::string n = itemIconName((ItemIcon)i); const bool tall = n == "sword" || n == "arrows", pole = n == "bow" || n == "staff", mid = n == "knife" || n == "torch" || n == "focus" || n == "wand", wide = n == "shield" || n == "helmet" || n == "coat" || n == "trousers" || n == "gloves" || n == "boots"; flatPic(it + "/" + n + "_tint.png", wide ? 44 : 20, tall ? 68 : pole ? 92 : mid || wide ? 44 : 20, 0xD0D0D0); }
                        for (const char* n : { "p_bones", "p_rattlers", "p_king", "p_nobody", "d_left", "r_1", "r_2", "r_3", "r_4", "d_right" }) flatPic(cx + "/" + n + ".png", 1125, 1200, n[0] == 'd' ? 0x1A1420 : n[0] == 'r' ? 0xCDBB96 : 0xC4AE84);
                        std::ofstream(std::filesystem::u8path(projectDir + "/codex_pages_test.json")) << "{\"categories\":[\"Bones\",\"Beasts\",\"Forest\",\"Shadow Things\",\"Special\"],\"pages\":["
                            "{\"c\":0,\"pic\":\"p_bones\",\"pap\":\"r_1\",\"n\":\"Bone Men\",\"s\":\"Bones\",\"t\":[\"They lie in every old cellar of the test land, and nobody ever swept them up. That was a mistake.\",\"Put one back together and it will thank you with a sword. It always finds a sword somewhere.\",\"They are slow to stand up.\"],\"m\":\"Three swings, then a rest. Wait for the rest.\"},"
                            "{\"c\":0,\"pic\":\"p_rattlers\",\"pap\":\"r_2\",\"n\":\"Rattlers\",\"s\":\"Bones\",\"t\":[\"Louder than the others.\"],\"m\":\"\"},{\"c\":3,\"pic\":\"p_nobody\",\"pap\":\"r_3\",\"n\":\"\",\"s\":\"Shadow Things\",\"t\":[\"It stood there and looked at me. When I looked back it had never been there at all.\"],\"m\":\"Do not turn round.\"},"
                            "{\"c\":4,\"pic\":\"p_king\",\"pap\":\"r_4\",\"n\":\"The Red King\",\"s\":\"Special\",\"t\":[\"He sits at the end of the test and waits for it to begin.\"],\"m\":\"He is tall.\"}]}";
                        codexFor = itemPicsFor = "\x01"; codexHas = CodexKnown{}; EnemyDef a, b; a.name = "Bone Man"; b.name = "The Red King"; CodexMeet(a); CodexMeet(b); codexHas.beat(CodexKeyOf(a)); codexHas.beat(CodexKeyOf(a)); if (codexNew.size() != 2 || !codexHas.has("p_bones") || !codexHas.has("p_king")) { Log("codex: the pages FAILED"); titleProblem = "the codex didn't get its pages"; } codexNew.clear();
                    }
                    OpenGameMenu(0); int drawn = 0;
                    for (int t = 0; t < 6; t++) { menuTab = t; for (int f = 0; f < 3; f++) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); } drawn += menuOn; static const char* nm[6] = { "inventory", "old_trees", "map", "quests", "codex", "system" }; char shot[256]; snprintf(shot, sizeof shot, "%s/menu_tab_%s.png", shotDir.c_str(), nm[t]); uiFrame(1 / 60.f); SaveShot(std::string(shot)); swap->Present(0, 0); retired.clear();
                        menuFade = 1; menuMouse = false; menuCurX = menuCurY = 0; uiBig(nm[t]);
                        if (t == 4) {   // the codex: a page of ink; a sheet halfway round; many at once
                            codexAt = 1; uiBig("codex_ink"); codexAt = 0; auto turnAt = [&](int to, float at, const char* n) { CodexGo(to); codexTurn.t = at - 3 / 60.f; uiBig(n); for (int f = 0; f < 200 && codexTurn.on; f++) { uiFrame(1 / 30.f); swap->Present(0, 0); retired.clear(); } };
                            turnAt(1, 0.42f, "codex_turn"); turnAt(0, 0.42f, "codex_back"); turnAt(5, 0.6f, "codex_many"); const bool turned = !codexTurn.on && codexAt == 5; Log(std::string("codex: ") + (turned ? "turned through" : "turning FAILED")); if (!turned) titleProblem = "the codex didn't turn";
                        } }
                    menuTab = 0; menuMouse = false; menuCurX = menuCurY = 0; size_t before = bag.pack.items.size(); MenuGridClick(0, 0); bool held = menuHeld.on; MenuGridClick(0, 0); bool back = !menuHeld.on && bag.pack.items.size() == before;
                    uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); CloseGameMenu();
                    Log("game menu: " + std::to_string(drawn) + " of 6 tabs drawn, " + std::to_string(items.defs.size()) + " items, " + std::to_string(before) + " in the pack" + (held && back ? ", picked up and put back" : ", picking up FAILED"));
                    if (drawn < 6 || !(held && back) || menuOn) titleProblem = "the game menu didn't work";
                }
                if (playMode) {   // the HUD and the dialogue, full size
                    const float h0 = play.health; play.health *= 0.6f; hudHealthLag = playRules.maxHealth * 0.75f; stam.value *= 0.5f; hudFinisherNow = true; uiBig("hud", [&](ImDrawList* dl) { hudFinisherNow = true; DrawHud(dl); HudLockOn(dl, 1140, 300, 1320, 520); HudTargetBar(dl, ImVec2(1230, 260), 0.4f, 0.7f, true); });
                    const auto keepN = npcs.npcs; const TalkState keepT = talk; NpcDef d; d.id = "quicklook"; d.name = "Old Teacher"; NpcLine l; l.text = "One more thing. The smith swears he heard the *horns* last night, far off past the hills. Did you hear anything?"; for (const char* t : { "I heard them too.", "I slept like a stone.", "He hears a lot of things." }) { NpcAnswer a; a.text = t; l.answers.push_back(a); } d.lines.push_back(l); npcs.npcs.push_back(d);
                    talk = TalkState{}; talk.on = true; talk.npc = (int)npcs.npcs.size() - 1; talk.line = 0; TalkSay(l.text); talk.typed = 999; talk.fade = 1; uiBig("talk", [&](ImDrawList* dl) { TalkDraw(dl); }); talk.choosing = true; talk.answers = { 0, 1, 2 }; uiBig("talk_answers", [&](ImDrawList* dl) { TalkDraw(dl); });
                    signText = "TO THE HARBOUR\nThe ferry goes at dawn and at dusk. Ring the bell twice, and do not feed the ferryman's goat."; signT = 1; uiBig("sign", [&](ImDrawList* dl) { SignDraw(dl); }); signT = 0;
                    talk = keepT; npcs.npcs = keepN; play.health = h0; hudFinisherNow = false;
                }
                if (playMode) {   // Esc: the menu on its System tab; Options inside it, the wheel past the picked row; Esc back to the tab, Esc back into the game
                    auto step = [&](int k) { for (int f = 0; f < k; f++) { uiFrame(1 / 30.f); swap->Present(0, 0); retired.clear(); } };
                    paused = false; OnKey(VK_ESCAPE, false); step(8); const bool sys = menuOn && menuTab == kSystemTab && paused; uiFrame(1 / 30.f); SaveShot(shotDir + "/menu_system.png"); swap->Present(0, 0); retired.clear();
                    menuSys = 2; OnKey(VK_RETURN, false); optMenu.setTab(TabGraphics); step(8); const bool in = optOn && menuOn; const int row = optMenu.row; optMenu.scrollStep(-4, 12); step(3); const bool wheel = (int)optMenu.scroll >= 12 && (optMenu.row == row || optMenu.row >= (int)optMenu.scroll);
                    uiFrame(1 / 30.f); SaveShot(shotDir + "/menu_options.png"); swap->Present(0, 0); retired.clear(); optFade = 1; uiBig("options"); { const int t0 = optMenu.tab; optMenu.setTab(TabControls); uiBig("options_keys"); optMenu.setTab(t0); }
                    OnKey(VK_ESCAPE, false); const bool out = !optOn && menuOn; OnKey(VK_ESCAPE, false); const bool shut = !menuOn && !paused; const bool ok = sys && in && wheel && out && shut;
                    Log(std::string("Esc opens the System tab, Options in it, the wheel, Esc back out: ") + (ok ? "yes" : "FAILED " + std::to_string(sys) + std::to_string(in) + std::to_string(wheel) + std::to_string(out) + std::to_string(shut))); if (!ok) titleProblem = "the System tab's options didn't work";
                }
                if (playMode) {   // a chest in front of him: found, opened, what was in it shown; a lever works a door
                    const size_t n0 = objects.size(); const V3 fw{ std::sin(heroYaw), 0, std::cos(heroYaw) };
                    auto add = [&](const char* model, const char* name, V3 at, double yaw) { WorldObject o; o.id = nextObjId++; o.model = model; ApplyPreset(o); o.name = name; o.pos = at; o.yaw = yaw; objects.push_back(o); return o.id; };
                    const double back = heroYaw * 180 / 3.14159265358979 + 180; const uint32_t chest = add("@chest", "Test chest", player.feet + fw * 1.2, back); objects.back().use.items = { { 0, items.defs.empty() ? "" : items.defs[0].id, 2 }, { 1, "Tower key", 1 }, { 2, "", 35 } };
                    player.onGround = true; const int gold = bag.gold, reach = UseInReach(); const bool gone = reach == (int)chest && UseGo(reach); const bool got = gone && inv.keys.count("Tower key") && bag.gold == gold + 35 && inv.has(chest) && UseInReach() != (int)chest;
                    for (int f = 0; f < 6; f++) { UpdateUsables(1 / 60.0); uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); } uiFrame(0);
                    char shot[256]; snprintf(shot, sizeof shot, "%s/%02d_%s.png", shotDir.c_str(), ++n, "found_plate"); Pic p2; p2.name = "found_plate"; p2.night = true; p2.loose = true; SaveShot(shot, &p2.px); swap->Present(0, 0); retired.clear(); pics.push_back(std::move(p2)); Log(shot);
                    const uint32_t door = add("@lever", "Test door", player.feet + fw * 9, back); objects.back().kind = ObjKind::Door; objects.back().door.hand = 3; const uint32_t lever = add("@lever", "Test lever", player.feet + fw * 1.0, back); objects.back().use.opens = "Test door"; objects.erase(objects.begin() + n0);
                    const int r2 = UseInReach(); const bool pulled = r2 == (int)lever && UseGo(r2) && inv.has(lever) && evHeld.count(door); const bool again = pulled && UseGo(r2) && !inv.has(lever) && !evHeld.count(door) && !HeroOpenDoor((int)door);
                    Log(std::string("using things: ") + (got ? "a chest opened, its key, gold and items his" : "the chest FAILED") + (again ? "; a lever opened a door and shut it again, by hand it stays shut" : "; the lever FAILED"));
                    if (!got || !again) titleProblem = "using things (a chest, a lever) didn't work";
                    objects.resize(n0); found.clear(); foundT = 0; useAnim.clear(); doorGpu.clear(); doorRt.clear(); evHeld.clear();
                }
                if (playMode) {   // a drawn dark zone around him and its beacon: dark, lit, the dark goes from the beacon outward and stays gone
                    const size_t n0 = objects.size(); const std::vector<EnvZone> keepZones = info.zones; const V3 c = player.feet, fw{ std::sin(heroYaw), 0, std::cos(heroYaw) }; const float in0 = heroDarkIn;
                    WorldObject o; o.id = nextObjId++; o.model = "@beacon"; ApplyPreset(o); o.name = "Test beacon"; o.pos = c + fw * 1.9; objects.push_back(o); EnvZone z; z.name = "Test dark"; z.env = "dark"; z.dark = true; z.deep = 6; z.pts = { { c.x - 20, c.z - 20 }, { c.x + 20, c.z - 14 }, { c.x + 24, c.z + 20 }, { c.x, c.z + 9 }, { c.x - 20, c.z + 20 } }; z.lo.y = ifloor(c.y) - 20; z.hi.y = ifloor(c.y) + 20; z.fit(); z.beacon = o.id; info.zones = { z };
                    auto run = [&](double secs) { for (double t = 0; t < secs; t += 0.05) { BeaconsStep(0.05); DarkZoneStep(0.05); } }; const V3 far1{ c.x - 17, c.y + 1, c.z - 17 };
                    run(1); const bool dark = heroDarkIn > 0.9f && info.zones[0].front < 0 && SwitchedOff(objects.back()); player.onGround = true; const char* say = ""; const int r = UseInReach(&say); const bool lit = r == (int)o.id && UseGo(r) && inv.has(o.id) && !SwitchedOff(objects.back()) && UseInReach() != r;
                    run(1.6); const bool half = info.zones[0].front > 0 && !info.zones[0].contains(c) && info.zones[0].contains(far1); run(16); const bool over = info.zones[0].gone() && DarkZonesNow().empty() && heroDarkIn < 0.02f; beaconLit.clear(); run(0.1); const bool stays = info.zones[0].gone();
                    Log(std::string("beacon: ") + (dark ? "dark around him" : "NOT dark") + (lit ? ", lit (" + std::string(say) + ")" : ", lighting it FAILED") + (half ? ", near it free first" : ", the dark didn't go from it outward") + (over && stays ? ", then all of it, and it stays gone" : ", it did NOT go")); if (!(dark && lit && half && over && stays)) titleProblem = "the beacon didn't lift its dark zone";
                    inv.taken.erase(o.id); objects.resize(n0); info.zones = keepZones; beaconLit.clear(); heroDarkIn = in0; heroDarkDeep = 0; useAnim.clear(); doorGpu.clear(); emitters.clear();
                }
                if (playMode) {   // the magic wheel: held open a moment (drawn, the world slowed), then a spell cast for its mana
                    spellsKnown.learn("flame_bolt"); wheelForce = true; float slowest = 1;
                    for (int f = 0; f < 10; f++) { UpdateWheel(1 / 60.0); uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); slowest = std::min(slowest, WheelTimeScale()); }
                    bool open = wheelOn && wheelAmt > 0.5f; wheelAmt = 1; wheelSel = 1; uiBig("wheel"); wheelForce = false; for (int f = 0; f < 3; f++) { UpdateWheel(1 / 60.0); uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); }
                    spellsKnown.readied = "flame_bolt"; mana = playRules.maxMana; float before = mana; spellCool = 0; CastReadied(); float spent = before - mana;
                    const SpellDef* fb = spellBook.find("flame_bolt");
                    Log(std::string("magic wheel: ") + (open ? "opened" : "DIDN'T open") + ", time at " + std::to_string((int)std::lround(slowest * 100)) + "%, " + (fb ? fb->name + " cast for " + std::to_string((int)std::lround(spent)) + " mana" : "no Flame Bolt in spells.txt"));
                    if (!open || wheelOn || (fb && std::lround(spent) != fb->cost)) titleProblem = "the magic wheel didn't work";
                }
                if (playMode) {   // the Skills tab: a point added, taken back, added again and confirmed (5 to try)
                    skillProg.points = std::max(skillProg.points, 1); int before = skillProg.points; OpenGameMenu(1); for (int f = 0; f < 3; f++) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); }
                    std::string first = menuSkill; MenuSkillsKey('F', false); bool added = skillProg.pendingTotal() == 1; MenuSkillsKey('X', false); bool back = skillProg.pendingTotal() == 0;
                    MenuSkillsKey('F', false); MenuSkillsKey(VK_RETURN, false); bool conf = skillProg.rank(first) == 1 && skillProg.points == before - (skillTrees.find(first) ? skillTrees.find(first)->cost : 1);
                    uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); CloseGameMenu();
                    Log("skills: " + std::to_string(skillTrees.skills.size()) + " skills in skills.txt, " + (first.empty() ? std::string("none to pick") : first) + (added && back && conf ? ": a point added, taken back, added and confirmed" : ": buying FAILED"));
                    if (!first.empty() && !(added && back && conf)) titleProblem = "the Skills tab didn't work";
                }
                if (playMode) {   // the one skill tree: a made-up one of three roads; one lit, another taken back, confirmed; its picture
                    std::ostringstream j; j << "{\"skill\":{\"base\":60,\"step\":12,\"times\":{\"small\":1,\"big\":2,\"vow\":4,\"start\":2},\"nodes\":[{\"id\":\"S\",\"x\":0,\"y\":150,\"kind\":\"start\",\"branch\":\"swordsman\",\"name\":\"Start\",\"effect\":\"The beginning.\",\"layer\":1,\"attributes\":{\"strength\":2}}"; std::string links;
                    for (int road = 0; road < 3; road++) for (int k = 0; k < 7; k++) { const double a = 0.55 + road * 1.0 + (k % 2) * 0.12, r = 240 + k * 95; const char* kind = k == 6 ? "vow" : k % 3 == 2 ? "big" : "small"; j << ",{\"id\":\"n" << road << k << "\",\"x\":" << std::cos(a) * r * 1.2 << ",\"y\":" << std::sin(a) * r << ",\"kind\":\"" << kind << "\",\"branch\":\"swordsman\",\"name\":\"Skill " << road + 1 << "-" << k + 1 << "\",\"effect\":\"One-handed swords hit 3% harder.\"" << (road == 2 && k > 3 ? "" : ",\"layer\":1") << (k == 2 ? ",\"mark\":\"attack\"" : "") << (k == 6 ? ",\"price\":\"No shield.\"" : "") << ",\"engine\":\"damage_one_handed 3; max_health 5\",\"attributes\":{\"strength\":1}}"; links += std::string(links.empty() ? "" : ",") + "[\"" + (k ? "n" + std::to_string(road) + std::to_string(k - 1) : std::string("S")) + "\",\"n" + std::to_string(road) + std::to_string(k) + "\"]"; }
                    j << "],\"links\":[" << links << "]}}"; const SkillWeb keepW = skillWeb; const WebProgress keepP = webProg; const auto keepA = bag.attrs; const int keepG = bag.gold, keepS = journeySlot; skillWeb.load(j.str()); const bool shut = keepS < 0 || !WebMayLight(); journeySlot = -1; WebBegin("swordsman"); bag.gold = 3000; webSel = -1; UpdatePlayRules(); const float hp = playRules.maxHealth; OpenGameMenu(1); for (int f = 0; f < 20; f++) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); }
                    for (const char* id : { "n00", "n01", "n02", "n10" }) { webSel = skillWeb.find(id); MenuSkillsKey('F', false); } MenuSkillsKey('X', false); MenuSkillsKey(VK_RETURN, false); const bool good = shut && webProg.count() == 4 && bag.gold == 3000 - 72 - 84 - 192 && bag.attrs[STR] == keepA[STR] + 3 && playRules.maxHealth == hp + 15 && SkillFx("damage_one_handed") == 9; webSel = skillWeb.find("n10"); MenuSkillsKey('F', false); webSel = skillWeb.find("n03"); WebView(true); webZoom = 0.62f; webMid = { 0, 330 };
                    for (int f = 0; f < 3; f++) { uiFrame(1 / 60.f); if (f == 2) { char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, "skill_tree"); SaveShot(std::string(path)); Log(path); } swap->Present(0, 0); retired.clear(); }
                    menuFade = 1; uiBig("skill_tree"); webSel = skillWeb.find("n06"); WebView(false); uiBig("skill_tree_near");
                    CloseGameMenu(); journeySlot = keepS; const bool out = webProg.pending.empty(); skillWeb = keepW; webProg = keepP; WebChanged(); bag.attrs = keepA; bag.gold = keepG; webSel = -1; UpdatePlayRules(); play.health = std::min(play.health, playRules.maxHealth); Log(std::string("the skill tree: ") + (good && out ? "lit, taken back, confirmed" : "FAILED")); if (!good || !out) titleProblem = "the skill tree didn't work";
                }
                if (playMode) {   // a fight: a made-up enemy comes at him, cuts him, is beaten, leaves its Lumen, is back once he has rested
                    MeshModel mm; mm.name = "Test enemy"; mm.unitScale = 1 / 16.0; auto part = [&](const char* nm, V3 j, V3 lo, V3 hi) { MeshPart p{}; for (int k = 0; k < 16; k++) p.parent[k] = k % 5 == 0; p.s[0] = p.s[1] = p.s[2] = 1; p.parentPart = -1; p.name = nm; p.pivot[0] = (float)j.x; p.pivot[1] = (float)j.y; p.pivot[2] = (float)j.z; const int pi = (int)mm.parts.size(); mm.parts.push_back(p);
                        for (int f = 0; f < 6; f++) { const int a = f / 2, b = (a + 1) % 3, c = (a + 2) % 3; const uint32_t at = (uint32_t)mm.raw.size(); for (int k = 0; k < 4; k++) { double q[3]; const double L[3] = { lo.x, lo.y, lo.z }, H[3] = { hi.x, hi.y, hi.z }; q[a] = f % 2 ? L[a] : H[a]; const bool u = k == 1 || k == 2, v = k >= 2; q[b] = u ? H[b] : L[b]; q[c] = v ? H[c] : L[c]; MeshVert mv{}; mv.uv[0] = u ? 0.98f : 0.02f; mv.uv[1] = v ? 0.98f : 0.02f; for (int z = 0; z < 3; z++) mv.p[z] = (float)q[z]; mm.raw.push_back(mv); mm.vpart.push_back((uint16_t)pi); }
                            for (int k = 0; k < 6; k++) { static const uint32_t A[6] = { 0, 1, 2, 0, 2, 3 }, B[6] = { 0, 2, 1, 0, 3, 2 }; mm.idx.push_back(at + (f % 2 ? B[k] : A[k])); } } };
                    part("torso", { 0, 16, 0 }, { -4, 0, -2 }, { 4, 30, 2 }); part("head", { 0, 30, 0 }, { -4, 30, -4 }, { 4, 38, 4 }); part("l_grip", { -5, 20, -3 }, { -6, 19, -4 }, { -4, 21, -2 });
                    for (auto& c : std::vector<std::pair<const char*, float>>{ { "idle", 48 }, { "guard", 48 }, { "run", 17 }, { "walk", 36 }, { "notice", 30 }, { "collapse", 52 }, { "pile", 72 }, { "rise", 84 }, { "stagger", 60 }, { "hit_front", 12 }, { "hit_back", 12 }, { "hit_left", 12 }, { "hit_right", 12 }, { "slash_windup", 15 }, { "slash_strike", 6 }, { "slash_recover", 25 } }) { AnimClip a; a.name = std::string("t_") + c.first; a.length = c.second / 24; mm.clips.push_back(a); }
                    mm.tw = mm.th = 32; mm.tex.clear(); for (int k = 0; k < 32 * 32; k++) for (int c : { 176, 168, 150, 255 }) mm.tex.push_back((uint8_t)(c == 255 ? 255 : c - (k * 7919 % 13) * 5));   // (a picture: he dissolves pixel by pixel of it)
                    mm.update(); meshModels[mm.name] = mm; const EnemyBook keepBook = enemyBook; const size_t n0 = objects.size(); const V3 home = player.feet; const float hp0 = play.health; const int gold0 = bag.gold;
                    EnemyDef d = enemyFromModel(mm, "Tester"); d.id = "tester"; for (EnemyAttack& q : d.attacks) { q.nearPx = 8; q.farPx = 22; }   /* (its arm never moves: that far its blade reaches) */ enemyBook.list.push_back(d); player.flying = false;
                    WorldObject o; o.id = nextObjId++; o.kind = ObjKind::Enemy; o.enemy.type = d.id; o.model = mm.name; o.name = "Tester 1"; o.scale = HeroBodyScale(); o.collide = Collide::Exact; V3 fw{ std::sin(heroYaw), 0, std::cos(heroYaw) }; const I3 fl{ ifloor(home.x), ifloor(home.y) + 24, ifloor(home.z) }; for (int x = -8; x <= 8; x++) for (int z = -8; z <= 8; z++) world->set(fl.x + x, fl.y - 1, fl.z + z, reg.find("stone")); const V3 stand{ fl.x + 0.5, (double)fl.y, fl.z + 0.5 }; player.feet = stand; player.vel = { 0, 0, 0 };   // (a floor of its own, up in the air)
                    o.pos = stand + fw * 5.0; o.yaw = std::atan2(-fw.x, -fw.z) * 180 / 3.14159265358979 + 180; objects.push_back(o); enemyRt.erase(o.id); playerInvuln = 0; RebuildSolids();   // (saved as solid: he still walks)
                    for (int x = -8; x <= 8; x++) for (int z = -8; z <= 8; z++) { const double q = x * fw.x + z * fw.z; if (q > 2.4 && q < 3.6) world->set(fl.x + x, fl.y, fl.z + z, reg.find("stone")); }   // (a row of blocks in his way: over it)
                    int f = 0, cuts = 0; std::string thought; int st0 = -1; float last = play.health; const bool drive = demoDrive; demoDrive = true; demoCtl = Controls{};   // (the game's own frames: whatever it forgets, this shows)
                    for (; f < 2400 && cuts < 3; f++) { UpdateGame(1 / 60.0); player.feet = stand; player.vel = { 0, 0, 0 }; if (play.health < last - 0.5f) cuts++; play.health = std::max(play.health, 60.f); last = play.health; const EnemyRt& q = enemyRt[o.id]; if ((int)q.run.st != st0) { st0 = (int)q.run.st; thought += " " + std::to_string(st0) + "@" + std::to_string(f); } if (f % 20 == 0) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); } }
                    demoDrive = drive; { const EnemyRt& q = enemyRt[o.id]; thought += ", " + std::to_string(cuts) + " cuts, sees " + std::to_string(q.sees) + " straight " + std::to_string(q.straight) + " ground " + std::to_string(q.ground); }
                    const bool cut = cuts >= 3; const double dist = length(enemyRt[o.id].pos - player.feet); uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear();
                    for (int k = 0; k < 40 && !evSlain.count(o.id); k++) EnemyHurt(objects.back(), 9, 5, enemyRt[o.id].pos + V3{ 0, 1, 0 }, player.feet); const bool beaten = evSlain.count(o.id) > 0 && bag.gold == gold0 && LumenOwed() == d.lumen && !IsFoe(objects.back());
                    bool light = beaten; int lk = 0; for (const float at : { 0.9f, 1.4f, 1.9f }) {   // he turns into light: white, coming apart, on its way to the hero
                        for (; lk < 900 && lumenLights.count(o.id) && lumenLights[o.id].body() < at; lk++) EnemiesStep(1 / 60.0); light = light && lumenLights.count(o.id) && (at < 1 || !lumenFx.ps.empty()) && lumenLights[o.id].bright() > 0.2f;
                        const V3 to = normalize(enemyRt[o.id].pos - player.feet); const float yaw0 = (float)player.yaw, pitch0 = (float)player.pitch; player.yaw = std::atan2(to.x, to.z) + 0.45; player.pitch = -0.1; for (int k = 0; k < 4; k++) { RenderWorld(backRTV.Get()); if (k < 3) { swap->Present(0, 0); retired.clear(); } }
                        char shot[256]; snprintf(shot, sizeof shot, "%s/%02d_%s_%d.png", shotDir.c_str(), ++n, "enemy_light", (int)(at * 10)); player.yaw = yaw0; player.pitch = pitch0; SaveShot(std::string(shot)); swap->Present(0, 0); retired.clear();
                    }
                    for (int k = 0; k < 400; k++) EnemiesStep(1 / 60.0); light = light && bag.gold == gold0 + d.lumen && lumenLights.empty() && enemyRt[o.id].gone && lumenFx.ps.empty(); Log(std::string("lumen light: he dissolves and his Lumen reach the hero: ") + (light ? "yes" : "FAILED") + ", " + std::to_string(lk) + " steps"); if (!light) titleProblem = "the fallen didn't turn into light";
                    const bool heap = enemyRt[o.id].run.st == EnemyState::Pile; EnemiesReturn(); EnemiesStep(1 / 60.0); const bool back = IsFoe(objects.back());
                    Log(std::string("enemy: ") + (cut ? "he came and cut the hero" : "he never reached the hero - FAILED") + " after " + std::to_string(f / 60.0) + " s from " + std::to_string(dist) + " blocks away" + (beaten ? ", beaten, 10 Lumen" : ", beating him FAILED") + (heap ? ", a heap" : ", no heap FAILED") + (back ? ", back after a rest" : ", not back FAILED") + "; thoughts" + thought);
                    if (!cut || !beaten || !heap || !back) titleProblem = "the enemy fight didn't work";
                    const std::string bodyWas = game.player.bodyModel; if (!meshModels.count(bodyWas)) { MeshModel hm = mm; hm.name = "Test hero"; meshModels[hm.name] = hm; game.player.bodyModel = hm.name; }   // (no hero in this project: a stand-in)
                    if (auto hero = meshModels.find(game.player.bodyModel); hero != meshModels.end()) {   // a shrine: touching it does nothing, a rest there heals, brings all back but the bosses; and the lantern at his hip
                        objects.resize(n0); enemyRt.clear(); evSlain.clear(); const std::vector<AnimClip> keepH = hero->second.clips; for (auto& c : std::vector<std::pair<std::string, float>>{ { heroClips.restEnter, 14 }, { heroClips.restLoop, 48 }, { heroClips.restExit, 14 } }) if (hero->second.findClip(c.first) < 0) { AnimClip a; a.name = c.first; a.length = c.second / 24; hero->second.clips.push_back(a); }
                        MeshModel lamp; builtinShape("@beacon", lamp); lamp.name = "Test lamp"; lamp.clips.clear(); meshModels[lamp.name] = lamp; const HipLantern keepL = game.lantern; game.lantern = HipLantern{}; game.lantern.model = lamp.name; game.lantern.size = 0.35f; heroSwing.hung = false; const V3 spawn0 = playSpawn; const double yaw0 = playYaw;
                        WorldObject sh; sh.id = nextObjId++; sh.model = lamp.name; sh.name = "Test shrine"; MakeShrine(sh); sh.pos = stand + fw * 1.3; objects.push_back(sh); WorldObject foe = o; foe.id = nextObjId++; foe.pos = stand + fw * 7.0; objects.push_back(foe); WorldObject boss = foe; boss.id = nextObjId++; { EnemyDef bd = d; bd.id = "tester-boss"; bd.boss = true; enemyBook.list.push_back(bd); boss.enemy.type = bd.id; } objects.push_back(boss);
                        evSlain = { foe.id, boss.id }; evHeld.insert(boss.id); playSpawn = V3{ 1, 2, 3 }; player.feet = stand; player.vel = { 0, 0, 0 }; player.onGround = true; heroResting = false; heroSt = HeroState{}; heroCombat = CombatState{}; heroUse = HeroUseRun{}; play.health = 20; const bool drv = demoDrive; demoDrive = true; demoCtl = Controls{}; std::string bad;
                        auto go = [&](int k) { for (int q = 0; q < k; q++) { UpdateGame(1 / 60.0); play.health = heroRestHealed ? play.health : 20.f; if (q % 15 == 0) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); } } }; heroRestHealed = false; go(30);
                        if (sh.kind != ObjKind::Checkpoint || !sh.lit) bad += " no light in it"; if (length(playSpawn - V3{ 1, 2, 3 }) > 1e-9) bad += " touching it counted"; if (!HeroNearCheckpoint()) bad += " not near";
                        shrines.clear(); HeroStartRest(); const bool kneels = heroResting; go(75); if (shrines.size() != 1 || shrineSay != "SHRINE DISCOVERED" || shrineSayT <= 0 || ShrineLight() <= 0 || fx.empty()) bad += " no light or not discovered"; if (!kneels || !heroRestHealed || play.health < playRules.maxHealth) bad += " no rest(" + std::to_string(kneels) + std::to_string(heroRestHealed) + ")"; if (length(playSpawn - player.feet) > 0.5) bad += " he doesn't come back here"; if (evSlain.count(foe.id) || !IsFoe(objects[n0 + 1])) bad += " the enemy isn't back"; if (IsFoe(objects[n0 + 2])) bad += " the beaten boss is back";
                        const float cd0 = heroCamDist, pt0 = (float)player.pitch, yw0 = (float)player.yaw; const bool fly = player.flying; player.flying = false; player.yaw = heroYaw + 0.9; player.pitch = -0.3; heroCamDist = 3.f; heroCamSet = false; for (int k = 0; k < 4; k++) { RenderWorld(backRTV.Get()); if (k < 3) { swap->Present(0, 0); retired.clear(); } } if (fly) bad += " he was flying"; if (!heroLanternOn || !(length(heroLanternMid - player.feet) < 3)) bad += " no lantern at his hip";
                        char shot[256]; snprintf(shot, sizeof shot, "%s/%02d_%s.png", shotDir.c_str(), ++n, "shrine_and_lantern"); SaveShot(std::string(shot)); swap->Present(0, 0); retired.clear();
                        ShrineBurst(sh.pos + V3{ 0, 0.7, 0 }, 0xFFDFA0); shrineSayT = shrineSayAll - 1; for (int k = 0; k < 9; k++) { ShrineStep(1 / 60.0); UpdateParticles(1 / 60.0); } for (int k = 0; k < 3; k++) { RenderWorld(backRTV.Get()); if (k < 2) { swap->Present(0, 0); retired.clear(); } } SaveShot(shotDir + "/shrine_light.png"); swap->Present(0, 0); retired.clear(); for (int k = 0; k < 24; k++) { ShrineStep(1 / 60.0); UpdateParticles(1 / 60.0); } for (int k = 0; k < 2; k++) { RenderWorld(backRTV.Get()); if (k < 1) { swap->Present(0, 0); retired.clear(); } } SaveShot(shotDir + "/shrine_light_later.png"); swap->Present(0, 0); retired.clear(); shrineSayT = shrineSayAll - 1; for (int k = 0; k < 3; k++) { uiFrame(1 / 60.f); if (k < 2) { swap->Present(0, 0); retired.clear(); } } SaveShot(shotDir + "/shrine_burst.png"); swap->Present(0, 0); retired.clear();
                        heroCamDist = cd0; player.pitch = pt0; player.yaw = yw0; heroCamSet = false; Log("shrine at " + std::to_string(sh.pos.x - player.feet.x) + " " + std::to_string(sh.pos.z - player.feet.z) + ", lantern " + std::to_string(heroLanternMid.x - player.feet.x) + " " + std::to_string(heroLanternMid.y - player.feet.y) + " " + std::to_string(heroLanternMid.z - player.feet.z) + ", body " + std::to_string(bodyReady));
                        Log("shrine: " + (bad.empty() ? std::string("touching it does nothing, a rest heals, he comes back here, the enemy stands again, the boss doesn't; the lantern hangs at his hip") : "FAILED:" + bad)); if (!bad.empty()) titleProblem = "the shrine or the lantern didn't work:" + bad;
                        demoDrive = drv; heroResting = false; heroSt = HeroState{}; game.lantern = keepL; heroLanternOn = false; heroSwing.hung = false; hero->second.clips = keepH; meshModels.erase(lamp.name); modelGpu.erase(lamp.name); evHeld.erase(boss.id); evSlain.clear(); enemyRt.clear(); objects.resize(n0); playSpawn = spawn0; playYaw = yaw0; play.health = hp0; player.feet = stand; player.vel = { 0, 0, 0 };
                    }
                    if (auto hero = meshModels.find(game.player.bodyModel); hero != meshModels.end()) {   // a finisher on one who kneels: (made-up clips in both) he is put in place, dies for good, pays, the hero goes where the clip leaves him
                        objects.resize(n0); enemyRt.clear(); evSlain.clear(); MeshModel& em = meshModels[mm.name]; const std::vector<AnimClip> keepH = hero->second.clips; auto add = [](MeshModel& x, const char* nm, float fr) { AnimClip a; a.name = nm; a.length = fr / 24; x.clips.push_back(a); };
                        hero->second.clips.erase(std::remove_if(hero->second.clips.begin(), hero->second.clips.end(), [](const AnimClip& c) { return c.name.rfind("fin_", 0) == 0; }), hero->second.clips.end());
                        add(hero->second, "fin_skel_kick_hero", 80); add(em, "fin_skel_kick_victim", 80); for (const char* c : { "split", "ride" }) { add(hero->second, (std::string("fin_skel_") + c + "_hero").c_str(), 84); add(em, (std::string("fin_skel_") + c + "_victim").c_str(), 84); } const std::string pre = enemyBook.list.back().prefix; add(em, (pre + "stunned").c_str(), 48); enemyBook.list.back().rises = 2;
                        WorldObject q = o; q.id = nextObjId++; q.name = "Tester F"; q.collide = Collide::OneBox; q.pos = stand + fw * 1.6; objects.push_back(q); player.feet = stand; for (int k = 0; k < 5; k++) EnemiesStep(1 / 60.0);
                        const int g0 = bag.gold; EnemyHurt(objects.back(), 1, 500, stand, stand); for (int k = 0; k < 60; k++) EnemiesStep(1 / 60.0); const bool open = FoeFinishable(objects.back()); std::map<int, int> plays; { const std::vector<int> usedWas = finisherUsed, ff = FinishersFor(mm.name); const V3 v = FoePos(objects.back()); const std::vector<Box3> sw = world->objectSolids; world->objectSolids.push_back({ v - V3{ 0.4, 0, 0.4 }, v + V3{ 0.4, 1.8, 0.4 } }); for (int j = 0; j < 9; j++) { const int w = ChooseFinisher(v, ff); if (w < 0) break; if ((int)finisherUsed.size() <= w) finisherUsed.resize(w + 1, 0); finisherUsed[w]++; plays[w]++; } world->objectSolids = sw; finisherUsed = usedWas; } bool fair = plays.size() == 3; for (auto& p : plays) fair = fair && p.second == 3; const std::vector<FinisherDef> finWas = finishers; const std::string fileWas = finishersFile; finishersFile = "test"; enemyBook.list.back().blood = true; blood.clear();
                        for (FinisherDef& x : finishers) if (x.hero.rfind("fin_skel", 0) == 0) { x.blood.clear(); x.marks = { { 10, "stab" } }; x.camera = { { 0, { 40, 20, 0 }, { 0, 20, 0 }, 40 }, { 80, { 40, 20, 0 }, { 0, 20, 0 }, 40 } }; }
                        size_t drops = 0; double camMiss = 99; const bool began = open && BeginFinisher(objects.back()); const double yaw0 = heroFin.yaw; const bool drive3 = demoDrive; demoDrive = true; demoCtl = Controls{}; int k = 0;
                        const FinisherDef fd = began ? finishers[heroFin.which] : FinisherDef{}; for (; k < 900 && heroFin.which >= 0; k++) { UpdateGame(1 / 60.0); drops = std::max(drops, blood.size()); if (heroFin.which >= 0) { ImGui::GetIO().DeltaTime = 1 / 60.f; V3 e = player.eye(), g = player.forward(); float v = 70; FinisherCamera(e, g, v); if (heroFin.t > 0.8f && heroFin.t < 1.2f) { const V3 f4{ std::sin(heroFin.yaw), 0, std::cos(heroFin.yaw) }, r4{ f4.z, 0, -f4.x }; const double u4 = HeroBodyScale() / 16; camMiss = length(e - (stand + (r4 * 40 + V3{ 0, 20, 0 }) * u4)) + std::fabs(v - 40) * 0.1; } } if (k % 20 == 0) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); } } const V3 end = player.feet;
                        for (int j = 0; j < 60; j++) EnemiesStep(1 / 60.0); demoDrive = drive3; const double u = HeroBodyScale() / 16; const V3 f3{ std::sin(yaw0), 0, std::cos(yaw0) }, r3{ f3.z, 0, -f3.x }, wantEnd = stand + f3 * (-fd.endPx.z * u) + r3 * (fd.endPx.x * u), wantHim = stand + f3 * (fd.offPx * u); const EnemyRt& er = enemyRt[q.id];
                        RebuildSolids(); const bool gone = !IsFoe(objects.back()) && world->boxFree(wantHim + V3{ 0, 0.05, 0 }, 0.3, 1.5) && world->boxFree(q.pos + V3{ 0, 0.05, 0 }, 0.3, 1.5); const double miss = std::hypot(end.x - wantEnd.x, end.z - wantEnd.z), missHim = std::hypot(er.pos.x - wantHim.x, er.pos.z - wantHim.z); finishers = finWas; finishersFile = fileWas; blood.clear(); finCamW = 0; const bool good = began && fair && gone && drops >= 40 && camMiss < 0.05 && k < 900 && evSlain.count(q.id) && bag.gold + LumenOwed() == g0 + d.lumen && er.run.st == EnemyState::Finished && miss < 0.15 && missHim < 0.05;
                        Log("finisher on an enemy: of 9 each " + std::string(fair ? "three times, " : "NOT its turn, ") + std::string(open ? "kneels, " : "NOT open, ") + (began ? fd.name : std::string("did NOT begin")) + ", over after " + std::to_string(k / 60.0) + " s, he lies " + std::to_string(missHim) + " blocks off his place, the hero ends " + std::to_string(miss) + " off" + (gone ? ", nothing left to bump into or hit, camera " + std::to_string(camMiss) + " off, " + std::to_string(drops) + " drops of blood" : ", his body is STILL THERE") + ", gold +" + std::to_string(bag.gold + LumenOwed() - g0) + (good ? "" : " - FAILED")); if (!good) titleProblem = "the finisher on an enemy didn't work";
                        {   // and the other way round: a blow that is sure to kill becomes the enemy's finisher - to his mark, black, the death screen, back; no room or a blow he survives: none
                            heroFin = FinisherRun{}; finFlash = 0; finCamW = 0; add(hero->second, "die_test", 72); add(meshModels[mm.name], "t_fin_test", 72); const std::vector<DeathFinisher> deathWas = deathFins; const V3 spawnWas = playSpawn; std::string bad; const float full = playRules.maxHealth;
                            DeathFinisher df; df.name = "test"; df.enemy = "tester"; df.hero = "t_fin_test"; df.victim = "die_test"; df.size = enemyBook.list.back().size; df.offPx = 30; df.drop = 8; df.lightOut = 40; df.glows = 44; df.blackFrom = 54; df.blackTo = 66; df.room = { 3, 0.6, 2 }; df.blood = { FinisherDef::Blood{} }; df.blood[0].frame = 9; df.blood[0].bone = hero->second.parts.empty() ? "" : hero->second.parts[0].name;
                            df.camera = { { 0, { -70, 30, -2 }, { 0, 22, -14 }, 46 }, { 72, { -50, 26, -10 }, { 0, 16, -16 }, 44 } };
                            auto place = [&]() -> uint32_t { objects.resize(n0); enemyRt.clear(); evSlain.clear(); WorldObject x = o; x.id = nextObjId++; x.name = "Tester D"; x.pos = stand + fw * 1.4; objects.push_back(x); RebuildSolids(); player.feet = stand; player.vel = { 0, 0, 0 }; player.onGround = true; play.health = full; playerInvuln = 0; heroSt = HeroState{}; heroCombat = CombatState{}; for (int j = 0; j < 4; j++) EnemiesStep(1 / 60.0); player.feet = stand; player.onGround = true; deathFins = { df }; deathLoaded = true; return x.id; };
                            const bool drive4 = demoDrive; demoDrive = true; demoCtl = Controls{};
                            uint32_t id = place(); HurtPlayer(full * 0.2f, enemyRt[id].pos, "Tester", id); if (deathFin.which >= 0 || play.health >= full) bad += " a small hit started it;";
                            id = place(); HurtPlayer(full * 50, enemyRt[id].pos, "Tester", id); if (deathFin.which != 0 || play.dead()) bad += " it did not begin;"; const FinisherRun f0 = deathFin; int j = 0; float darkest = 0; bool lit = false, stays = true;
                            for (; j < 600 && !play.dead(); j++) { UpdateGame(1 / 60.0); if (deathFin.which >= 0) { darkest = std::max(darkest, deathBlack); lit |= deathGlow > 0; stays = stays && length(player.feet - f0.vPos) < 0.01; if (deathFin.t > 0.5f && deathFin.t < 1) stays = stays && length(enemyRt[id].pos - f0.feet) < 0.05; }
                                if (j == 45) { ImGui::GetIO().DeltaTime = 0.1f; for (int q2 = 0; q2 < 5; q2++) { RenderWorld(backRTV.Get()); if (q2 < 4) { swap->Present(0, 0); retired.clear(); } } char sh2[256]; snprintf(sh2, sizeof sh2, "%s/%02d_%s.png", shotDir.c_str(), ++n, "enemy_finisher"); SaveShot(std::string(sh2)); swap->Present(0, 0); retired.clear(); } }
                            if (!play.dead() || darkest < 0.95f || !stays || !lit) bad += " it didn't end in his death (dead " + std::to_string(play.dead()) + ", black " + std::to_string(darkest) + ", in place " + std::to_string(stays) + ", light " + std::to_string(lit) + ");"; const int took = j;
                            for (j = 0; j < 200; j++) UpdateGame(1 / 60.0); uiBig("death"); for (j = 0; j < 400 && play.dead(); j++) UpdateGame(1 / 60.0); if (play.dead() || play.health <= 0 || deathFin.which >= 0 || deathDark) bad += " he didn't come back;";
                            for (j = 0; j < 80; j++) UpdateGame(1 / 60.0); if (deathBlack > 0) bad += " the black stayed;";
                            id = place(); { const std::vector<Box3> keepB = world->objectSolids; const V3 wl = stand - fw * 0.9; world->objectSolids.push_back({ { wl.x - 0.5, wl.y, wl.z - 0.5 }, { wl.x + 0.5, wl.y + 3, wl.z + 0.5 } }); HurtPlayer(full * 50, enemyRt[id].pos, "Tester", id); if (deathFin.which >= 0) bad += " no room, but it began;"; world->objectSolids = keepB; } for (j = 0; j < 500 && (j < 5 || play.dead()); j++) UpdateGame(1 / 60.0);
                            Log("an enemy finishes the hero: " + (bad.empty() ? "on a blow that kills, " + std::to_string(took / 60.0) + " s, black, the death screen, back again; not on a small one, not without room" : "FAILED:" + bad)); if (!bad.empty()) titleProblem = "an enemy's finisher:" + bad;
                            demoDrive = drive4; deathFins = deathWas; deathLoaded = false; DeathReset(); deathBlack = 0; playSpawn = spawnWas; objects.resize(n0); enemyRt.clear(); evSlain.clear(); RebuildSolids(); play.health = full; player.feet = stand; player.vel = { 0, 0, 0 }; player.onGround = true; blood.clear(); finCamW = 0;
                        }
                        hero->second.clips = keepH; if (game.player.bodyModel != bodyWas) { game.player.bodyModel = bodyWas; meshModels.erase("Test hero"); modelGpu.erase("Test hero"); bodyReady = false; } heroFin = FinisherRun{}; heroAnimOn = false; finFlash = 0;
                    }
                    {   // one with a shield: it catches a light blow, a heavy one breaks his guard, from behind it is no help; falling apart he lets go of shield and sword; another picture for him; teeth
                        const MeshModel plain = mm; part("r_lower_arm", { 5, 24, 0 }, { 4, 14, -1 }, { 6, 24, 1 }); for (auto& c : mm.clips) c.name = "skelshield_" + c.name.substr(2); for (auto& c : std::vector<std::pair<const char*, float>>{ { "block", 48 }, { "block_enter", 6 }, { "block_hit", 12 }, { "block_exit", 8 }, { "guard_broken", 42 } }) { AnimClip x; x.name = std::string("skelshield_") + c.first; x.length = c.second / 24; mm.clips.push_back(x); }
                        mm.name = "Test shield bearer"; mm.update(); meshModels[mm.name] = mm; const MeshModel sm = mm; mm = plain; for (const char* q2 : { "Test shield", "Test blade" }) { MeshModel g; builtinShape("@chest", g); g.name = q2; g.clips.clear(); meshModels[g.name] = g; }
                        EnemyDef sd2 = enemyFromModel(sm, "Shield tester"); sd2.id = "tester-shield"; sd2.shield = "Test shield"; sd2.weapon = "model:Test blade"; sd2.furs = { "test fur.png" }; enemyBook.list.push_back(sd2); { std::error_code ec; fs::create_directories(fs::u8path(projectDir + "/enemies"), ec); Rgba im; im.make(8, 8, 0xFF4060C0); savePng(im, projectDir + "/enemies/test fur.png"); }
                        objects.resize(n0); enemyRt.clear(); evSlain.clear(); WorldObject x = o; x.id = nextObjId++; x.name = "Tester S"; x.enemy.type = sd2.id; x.model = sm.name; x.pos = stand + fw * 1.7; objects.push_back(x); player.feet = stand; player.vel = { 0, 0, 0 }; std::string bad; playerInvuln = 99;
                        for (int k = 0; k < 6; k++) EnemiesStep(1 / 60.0); EnemyRt& r = enemyRt[x.id]; const V3 to = player.feet - r.pos; r.heading = std::atan2(to.x, to.z) * 180 / 3.14159265358979; auto raise = [&] { r.run.st = EnemyState::Block; r.run.t = 1; r.run.part = 1; r.run.wait = 9; r.run.clip = "skelshield_block"; r.run.ct = 0; }; const V3 front = stand, back = r.pos + fw * 2.0, mid = r.pos + V3{ 0, 1, 0 };
                        raise(); const float h0 = r.run.hp, c1 = EnemyHurt(objects.back(), 10, 5, mid, front), h1 = r.run.hp; const bool pushed = r.run.part == 2; raise(); const float c2 = EnemyHurt(objects.back(), 10, 5, mid, front, true); const bool broke = r.run.part == 4; raise(); const float c3 = EnemyHurt(objects.back(), 10, 5, mid, back);
                        if (c1 != 0 || h1 != h0 || !pushed) bad += " a light blow went through;"; if (c2 != 0 || !broke) bad += " a heavy one didn't break his guard;"; if (c3 <= 0) bad += " it helped him from behind;"; if (!r.shield || !r.sword) bad += " shield or sword not on him;"; if (!EnemyFur(sd2, x.id)) bad += " his other picture wasn't read;";
                        r.body = bodyBoxes(sm, r.lastPose, nullptr, nullptr, r.at); const V3 keepF = player.feet; player.feet = r.pos + fw * 0.3; const bool bites = BodyHitsHero(r, sm, "nothing+torso"); player.feet = r.pos + fw * 4.0; if (!bites || BodyHitsHero(r, sm, "nothing+torso")) bad += " teeth;"; player.feet = keepF;
                        raise(); EnemiesStep(1 / 60.0); auto look = [&](const char* name) { ImGui::GetIO().DeltaTime = 1 / 60.f; const float yw = (float)player.yaw, pt = (float)player.pitch; const V3 d3 = r.pos - player.feet; player.yaw = std::atan2(d3.x, d3.z) + 0.35; player.pitch = -0.35; heroCamSet = false; for (int q2 = 0; q2 < 4; q2++) { RenderWorld(backRTV.Get()); if (q2 < 3) { swap->Present(0, 0); retired.clear(); } } char sh2[256]; snprintf(sh2, sizeof sh2, "%s/%02d_%s.png", shotDir.c_str(), ++n, name); SaveShot(std::string(sh2)); swap->Present(0, 0); retired.clear(); player.yaw = yw; player.pitch = pt; };
                        look("shield_enemy"); EnemyHurt(objects.back(), 99999, 0, mid, back); int k = 0; for (; k < 150; k++) EnemiesStep(1 / 60.0); double high = -9; for (const DeathArm& a2 : r.loose) high = std::max(high, a2.b.pos.y - r.pos.y); if (r.loose.size() != 2 || high > 0.8 || high < -0.2) bad += " he didn't let go of them (" + std::to_string(r.loose.size()) + ", " + std::to_string(high) + " up);"; look("shield_enemy_fallen");
                        Log("an enemy with a shield: " + (bad.empty() ? std::string("light blows caught, a heavy one breaks his guard, open from behind; sword and shield fall; his other picture; teeth") : "FAILED:" + bad)); if (!bad.empty()) titleProblem = "the enemy with a shield:" + bad;
                        enemyBook.list.pop_back(); playerInvuln = 0; objects.resize(n0); enemyRt.clear(); evSlain.clear(); LumenSettle(true);
                    }
                    {   // a light without a shadow map over a flight of stairs at night: its shadows follow the steps, no dark patches the size of a block
                        const float tod = settings.timeOfDay; const V3 keepF = player.feet; const double yw = player.yaw, pt = player.pitch; const auto keepL = flashes; const uint32_t stone = reg.find("stone"); const int shp = Shapes::get().find("stairs");
                        auto flight = [&](bool on) { for (int x = -2; x <= 2; x++) for (int q = 0; q < 5; q++) for (int y = 0; y <= q; y++) world->set(fl.x + x, fl.y + y, fl.z + q, !on ? AIR : y == q ? makeBlock(stone, shp, 0) : stone); };
                        flight(true); settings.timeOfDay = 1; envState.update(0, player.eye(), info.environment, info.zones, true); player.feet = V3{ fl.x + 0.5, (double)fl.y, fl.z - 1.6 }; player.vel = { 0, 0, 0 }; player.yaw = 0.25; player.pitch = -0.25; heroCamSet = false; flashes = { { V3{ fl.x + 1.2, fl.y + 3.3, fl.z + 2.3 }, 0, V3{ 1.0, 0.72, 0.36 } * 4.0, 7 } };
                        for (int q = 0; q < 200; q++) { ScheduleMeshing(chunkOf(ifloor(player.feet.x), ifloor(player.feet.y), ifloor(player.feet.z))); std::this_thread::sleep_for(std::chrono::milliseconds(5)); CollectMeshes(); }   // (the blocks' meshes: made beside the pictures)
                        for (int q = 0; q < 6; q++) { RenderWorld(backRTV.Get()); if (q < 5) { swap->Present(0, 0); retired.clear(); } } char sh2[256]; snprintf(sh2, sizeof sh2, "%s/%02d_%s.png", shotDir.c_str(), ++n, "stairs_light"); SaveShot(std::string(sh2)); swap->Present(0, 0); retired.clear();
                        flight(false); flashes = keepL; settings.timeOfDay = tod; envState.update(0, player.eye(), info.environment, info.zones, true); player.feet = keepF; player.yaw = yw; player.pitch = pt; heroCamSet = false;
                    }
                    {   // a pack that turns up by itself: heard, then there, out of his sight; it finds him; beaten it is gone, and the pause runs; never saved with the map
                        objects.resize(n0); enemyRt.clear(); evSlain.clear(); LumenSettle(true); const int R = 44; std::vector<std::pair<I3, BlockId>> was; for (int x = -R; x <= R; x++) for (int z = -R; z <= R; z++) { const I3 q{ fl.x + x, fl.y - 1, fl.z + z }; if (!world->loaded(q.x, q.y, q.z)) continue; was.push_back({ q, world->get(q.x, q.y, q.z) }); world->set(q.x, q.y, q.z, reg.find("stone")); }
                        const std::vector<PackRule> keepP = info.packs; const std::vector<EnvZone> zs = info.zones; info.zones.clear(); const auto keepN = npcRt.size(); PackRule pr; pr.kinds = { o.enemy.type }; pr.from = pr.to = 3; pr.minutes = 0.2f; info.packs = { pr }; PacksClear(); packRun = PackRun{}; packRun.rng = 4321; packWorld = CurrentWorld(); const V3 keepF = player.feet; player.feet = stand; player.vel = { 0, 0, 0 }; player.flying = false; playerInvuln = 99;
                        int f = 0, heard = -1, came = -1; double off = 0, near2 = 99; bool seenThen = false; const size_t before = objects.size();
                        for (; f < 60 * 45 && near2 > 4; f++) { PacksStep(1 / 60.0); if (heard < 0 && packRun.st == PackRun::Called) heard = f; if (came < 0 && !packHunt.empty()) { came = f; off = length(packRun.at - player.feet); for (const WorldObject& q : objects) if (isPackFoe(q.id)) seenThen |= PackSees(q.pos); } EnemiesStep(1 / 60.0); for (const auto& kv : packHunt) if (auto e = enemyRt.find(kv.first); e != enemyRt.end()) near2 = std::min(near2, length(e->second.pos - player.feet)); }
                        const size_t out = packHunt.size(), more = objects.size() - before; size_t kept = 0; for (const WorldObject& q : SavedObjects()) kept += isPackFoe(q.id); std::vector<uint32_t> ids; for (const auto& kv : packHunt) ids.push_back(kv.first);
                        for (uint32_t id : ids) { std::vector<WorldObject> all = objects; for (const WorldObject& q : all) if (q.id == id) for (int k = 0; k < 4; k++) EnemyHurt(q, 99999, 0, player.feet, player.feet); }
                        int g = 0; for (; g < 60 * 60 && !packHunt.empty(); g++) { PacksStep(1 / 60.0); EnemiesStep(1 / 60.0); } PacksStep(1 / 60.0);
                        const bool good = heard >= 0 && came - heard > 250 && came - heard < 300 && out == 3 && more == 3 && kept == 0 && off > 24 && off < 46 && !seenThen && near2 <= 4 && packHunt.empty() && objects.size() == before && packRun.rest > 5;
                        char q2[320]; snprintf(q2, sizeof q2, "a pack: %s, heard after %.1f s, there %.1f s later, %d of them, %.0f blocks away%s, %.1f blocks from him after %.0f s; beaten, gone after %.1f s, pause %.0f s, %d saved, %d places of ground, %d people", good ? "turns up, hunts, is gone" : "FAILED", heard / 60.0, (came - heard) / 60.0, (int)out, off, seenThen ? " IN HIS SIGHT" : "", near2, f / 60.0, g / 60.0, packRun.rest, (int)kept, (int)was.size(), (int)keepN); Log(q2); if (!good) titleProblem = std::string(q2);
                        PacksClear(); packRun = PackRun{}; info.packs = keepP; info.zones = zs; for (const auto& q : was) world->set(q.first.x, q.first.y, q.first.z, q.second); player.feet = keepF; playerInvuln = 0; objects.resize(n0); enemyRt.clear(); evSlain.clear(); LumenSettle(true);
                    }
                    {   // three of them together: they spread out round him and strike in waves, more than one at once
                        objects.resize(n0); enemyRt.clear(); enemyEyesFx.clear(); evSlain.clear(); for (int x = -8; x <= 8; x++) for (int z = -8; z <= 8; z++) world->set(fl.x + x, fl.y, fl.z + z, AIR);
                        const V3 sd{ fw.z, 0, -fw.x }; std::vector<uint32_t> ids; for (int i = 0; i < 3; i++) { WorldObject q = o; q.id = nextObjId++; q.name = "Tester " + std::to_string(i + 2); q.pos = stand + fw * (4.5 + (i > 0)) + sd * (i == 1 ? 1.8 : i == 2 ? -1.8 : 0.0); objects.push_back(q); ids.push_back(q.id); }
                        int most = 0, starts = 0, cutsG = 0, round = 0, k = 0; std::map<uint32_t, bool> was; bool pic = false; float lastH = play.health; const bool drive2 = demoDrive; demoDrive = true; demoCtl = Controls{}; playerInvuln = 0;
                        for (; k < 1500; k++) {
                            UpdateGame(1 / 60.0); player.feet = stand; player.vel = { 0, 0, 0 }; if (play.health < lastH - 0.5f) cutsG++; play.health = std::max(play.health, 60.f); lastH = play.health;
                            int at = 0; std::vector<double> an; for (uint32_t id : ids) { const EnemyRt& q = enemyRt[id]; const bool now = q.run.st == EnemyState::Attack; at += now; starts += now && !was[id]; was[id] = now; an.push_back(std::atan2(q.pos.x - stand.x, q.pos.z - stand.z)); }
                            std::sort(an.begin(), an.end()); double wide = an[0] + 2 * 3.14159265 - an[2]; for (size_t i = 1; i < an.size(); i++) wide = std::max(wide, an[i] - an[i - 1]); const bool ring = wide < 3.5; round += ring; most = std::max(most, at);
                            if (k % 20 == 0) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); }
                            if (!pic && ring && at >= 2 && k > 300) { pic = true; uiFrame(1 / 60.f); char shot[256]; snprintf(shot, sizeof shot, "%s/%02d_%s.png", shotDir.c_str(), ++n, "enemy_group"); SaveShot(std::string(shot)); swap->Present(0, 0); retired.clear(); }
                        }
                        demoDrive = drive2; const bool good = most >= 2 && round > 500 && cutsG >= 5;
                        Log("enemy group: three of them, " + std::to_string(starts) + " attacks in " + std::to_string(k / 60) + " s, " + std::to_string(most) + " at once, round him " + std::to_string(round * 100 / k) + "% of the time, " + std::to_string(cutsG) + " cuts" + (good ? "" : " - FAILED")); if (!good) titleProblem = "the enemies didn't fight together";
                    }
                    {   // a boss: he comes, cuts, steps through the shadows, can't be finished; his health is changed in the fight; he burns up and leaves his sword
                        objects.resize(n0); enemyRt.clear(); evSlain.clear(); lumenLights.clear(); MeshModel lord = mm; lord.name = "Test lord"; lord.clips.clear();
                        for (auto& c : std::vector<std::pair<const char*, float>>{ { "idle", 144 }, { "guard", 64 }, { "run", 24 }, { "walk", 36 }, { "notice", 20 }, { "collapse", 150 }, { "pile", 24 }, { "stagger", 70 }, { "stunned", 44 }, { "hit_front", 14 }, { "blink_out", 30 }, { "blink_in", 36 }, { "crush_1_windup", 22 }, { "crush_1_strike", 6 }, { "crush_2_windup", 34 }, { "crush_2_strike", 5 }, { "crush_2_recover", 53 }, { "intro_idle", 96 }, { "intro_look", 40 }, { "intro_look_loop", 96 }, { "intro_reveal", 240 } }) { AnimClip a; a.name = std::string("lord_") + c.first; a.length = c.second / 24; lord.clips.push_back(a); }
                        meshModels[lord.name] = lord; MeshModel stick = mm; stick.name = "Test stick"; stick.clips.clear(); meshModels[stick.name] = stick; const auto keepMoves = enemyMoves; EnemyMoves mv; mv.load("{\"forward_px\":{\"lord_crush_1_strike\":[0,9],\"lord_crush_2_strike\":[0,10],\"lord_collapse\":[0,-25]},\"defeat\":{\"glow\":[[0,0],[4,0.1],[36,0.12],[60,0.38],[80,0.62],[88,1]],\"burnt_away\":[[0,0],[94,0],[140,1]]},\"sword\":{\"grip_point\":[0,5,0]}}"); enemyMoves["lord_"] = mv;
                        EnemyDef L = enemyFromModel(lord, "Test Lord"); L.id = "testlord"; L.size = 1; L.weapon = "model:Test stick";   // (the stiff stand-in holds its stick too high for a bigger one; the scene below has him bigger)
                        { MeshModel cp; cp.name = "Test cape"; cp.unitScale = 1 / 16.0; auto point = [&](int c, int r, bool in) { MeshVert v{}; v.p[0] = (c - 3) * (1.9f + r * 0.12f); v.p[1] = 30.f - r * 2.9f; v.p[2] = 3.6f + (in ? 0.f : 0.5f); v.n[2] = in ? -1.f : 1.f; v.uv[0] = (in ? 0.5f : 0) + c * 0.07f; v.uv[1] = r / 8.f; return v; };
                            for (int in = 0; in < 2; in++) for (int r = 0; r < 8; r++) for (int c = 0; c < 6; c++) for (int k : { 0, 1, 2, 1, 3, 2 }) { cp.idx.push_back((uint32_t)cp.raw.size()); cp.raw.push_back(point(c + (k & 1), r + (k >> 1), in != 0)); }
                            cp.tw = 64; cp.th = 64; cp.tex.clear(); for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { const bool hem = y > 57 || x < 3 || (x > 24 && x < 28); const int R = x >= 32 ? 150 : hem ? 190 : 34, G = x >= 32 ? 22 : hem ? 146 : 26, B = x >= 32 ? 24 : hem ? 62 : 34; for (int q : { R, G, B, 255 }) cp.tex.push_back((uint8_t)q); } cp.update(); meshModels[cp.name] = cp; L.cape = cp.name; } std::string blade; for (const ItemDef& q : items.defs) if (q.kind == ItemKind::Weapon && blade.empty()) blade = q.id; L.leaves = blade; for (EnemyAttack& q : L.attacks) { q.nearPx = 8; q.farPx = 30; } enemyBook.list.push_back(L); WorldObject b = o; b.id = nextObjId++; b.enemy.type = L.id; b.model = lord.name; b.name = "Lord 1"; b.pos = stand + fw * 5.0; objects.push_back(b); RebuildSolids(); player.feet = stand;
                        const bool drive4 = demoDrive; demoDrive = true; demoCtl = Controls{}; int cutsB = 0, away = 0, k = 0; bool bar = false; float lastB = play.health = 100; std::string saw; auto shotB = [&](const char* what, bool world3d) { if (world3d) { for (int q = 0; q < 5; q++) { ImGui::GetIO().DeltaTime = 0.1f; RenderWorld(backRTV.Get()); if (q < 4) { swap->Present(0, 0); retired.clear(); } } } else uiFrame(1 / 60.f); char shot[256]; snprintf(shot, sizeof shot, "%s/%02d_%s.png", shotDir.c_str(), ++n, what); SaveShot(std::string(shot)); swap->Present(0, 0); retired.clear(); };
                        for (; k < 60 * 45 && (cutsB < 2 || !away); k++) { UpdateGame(1 / 60.0); player.feet = stand; player.vel = { 0, 0, 0 }; if (play.health < lastB - 0.5f) cutsB++; play.health = 100; lastB = 100; EnemyRt& q = enemyRt[b.id]; if (q.run.hidden && !away++) { saw += IsFoe(objects.back()) ? " hit in the shadows FAILED" : ""; } if (k % 20 == 0) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); } }
                        bool cape = false; {   // from behind him, walking: his cape
                            EnemyRt& q = enemyRt[b.id]; for (int j = 0; j < 300 && (q.run.hidden || !q.capeOn); j++) UpdateGame(1 / 60.0); q.run.blinkWait = 99; q.pos = stand + fw * 6.0; for (int j = 0; j < 50; j++) { player.feet = stand; play.health = 100; UpdateGame(1 / 60.0); } cape = q.capeOn && q.cape.hung && q.cape.stretch(HeroBodyScale() / 16.0) < 1.4;
                            const V3 wasF = player.feet; const double yawW = player.yaw, pitchW = player.pitch; const double hh = q.heading * 3.14159265358979 / 180; player.feet = q.pos - V3{ std::sin(hh + 0.5), 0, std::cos(hh + 0.5) } * 1.2; player.yaw = hh + 0.5; player.pitch = -0.12; shotB("boss_cape", true); player.feet = wasF; player.yaw = yawW; player.pitch = pitchW; }
                        const float had = enemyBook.list.back().health, hpB = enemyRt[b.id].run.hp; const bool pg = BossHealthKey(VK_PRIOR) && enemyBook.list.back().health == had + 50 && std::fabs(enemyRt[b.id].run.hp - hpB * (had + 50) / had) < 0.5f; bar = bossId == b.id && bossIn > 0.5f; shotB("boss_bar", false);
                        for (int q = 0; q < 200 && enemyRt[b.id].run.hidden; q++) UpdateGame(1 / 60.0); enemyParried(enemyRt[b.id].run); bool finish = false, knee = enemyRt[b.id].run.st == EnemyState::Stagger; for (int q = 0; q < 60; q++) { EnemiesStep(1 / 60.0); finish |= FoeFinishable(objects.back()); }
                        const int goldB = bag.gold; enemyRt[b.id].pos = stand + fw * 2.0; EnemyHurt(objects.back(), 99999, 0, stand + fw * 2.0, stand); const bool falls = bossEnd.on && bag.gold == goldB && !IsFoe(objects.back()); HurtPlayer(50, stand, "nobody"); const bool safe = play.health == 100; int f2 = 0; int shots = 0;
                        for (; f2 < 60 * 12 && bossEnd.on; f2++) { UpdateGame(1 / 60.0); const double fr = bossEnd.t * 24; if ((shots == 0 && fr >= 84) || (shots == 1 && fr >= 118) || (shots == 2 && fr >= 158)) { shotB(shots == 0 ? "boss_glows" : shots == 1 ? "boss_burns" : "boss_sword_stays", true); shots++; } }
                        const bool ended = !bossEnd.on && bag.gold == goldB + L.lumen && evSlain.count(b.id) && enemyRt[b.id].run.st == EnemyState::Pile && !enemyRt[b.id].gone && enemyRt[b.id].sword && BossFire(enemyRt[b.id], L) == -2;
                        bool pulled = blade.empty(); if (!blade.empty()) { EnemiesReturn(); for (int q = 0; q < 3; q++) EnemiesStep(1 / 60.0); const EnemyRt& e = enemyRt[b.id]; const bool still = e.run.dead && !IsFoe(objects.back()) && e.sword; V3 at = (e.blade1[0] + e.blade1[1]) * 0.5; at.y = stand.y; player.feet = at - V3{ std::sin(heroYaw), 0, std::cos(heroYaw) } * 0.8; auto have = [&] { const std::string t = bag.text(); int c = 0; for (size_t p = t.find(blade); p != std::string::npos; p = t.find(blade, p + 1)) c++; return c; }; const int had2 = have(), in = BossSwordInReach(); if (in >= 0) BossSwordTake((uint32_t)in); pulled = still && in == (int)b.id && have() == had2 + 1 && BossSwordInReach() < 0; player.feet = stand; saw += " pulled " + std::to_string(still) + std::to_string(in == (int)b.id) + std::to_string(have() - had2) + (pulled ? "" : " FAILED"); }
                        inv.taken.erase(b.id); evHeld.erase(b.id); const bool ok = cape && pulled && cutsB >= 2 && away > 0 && saw.find("FAILED") == std::string::npos && bar && pg && knee && !finish && falls && safe && ended && shots == 3;
                        Log(std::string("boss: ") + (ok ? "he fights, steps through the shadows, can't be finished and burns up: yes" : "FAILED") + ", cuts " + std::to_string(cutsB) + ", away " + std::to_string(away) + saw + ", cape " + std::to_string(cape) + ", bar " + std::to_string(bar) + ", health keys " + std::to_string(pg) + ", kneels " + std::to_string(knee) + ", finishable " + std::to_string(finish) + ", falls " + std::to_string(falls) + ", safe " + std::to_string(safe) + ", ended " + std::to_string(ended) + " after " + std::to_string(f2 / 60.0) + " s, state " + std::to_string((int)enemyRt[b.id].run.st) + ", " + std::to_string(k / 60) + " s of fighting"); if (!ok) titleProblem = "the boss fight didn't work";
                        {   // the scene before his fight: the hero walks in by himself, two lines, the lights out and back red, his name; then they fight. The second time it can be skipped
                            const auto keepScenes = cutscenes; const auto keepMet = npcMet; const float tod = settings.timeOfDay; settings.timeOfDay = 1; Cutscene cs; cs.load("{\"hero\":{\"walks_from_z\":205,\"stops_at_z\":112,\"frames\":93},\"other\":{\"z\":-88,\"turn_him_after\":\"lord_intro_reveal\",\"clips\":[{\"frame\":0,\"clip\":\"lord_intro_idle\"},{\"frame\":200,\"clip\":\"lord_intro_look\"},{\"frame\":240,\"clip\":\"lord_intro_look_loop\"},{\"frame\":320,\"clip\":\"lord_intro_reveal\"},{\"frame\":560,\"clip\":\"lord_guard\"}]},\"text\":[{\"opens\":110,\"text\":\"A light... once more, hm?\",\"key_words\":[\"light\"]},{\"opens\":236,\"text\":\"Then stay in the dark.\",\"key_words\":[]}],\"name_tag\":\"???\",\"title\":{\"frame\":542,\"small\":\"- The First -\",\"big\":\"Test Lord\"},\"end\":640,\"reveal\":{\"starts\":320,\"slam\":201,\"torches_go_out\":{\"a\":8,\"b\":44},\"fire_along_the_blade_px\":{\"frames\":[77,126],\"reached\":[0,28],\"starts_at\":6},\"torches_come_back_red\":203},"
                                "\"camera\":[{\"cut_at\":0,\"keys\":[{\"frame\":0,\"eye\":[60,20,196],\"looks_at\":[0,17,190],\"fov\":46},{\"frame\":90,\"eye\":[50,16,122],\"looks_at\":[0,14,112],\"fov\":46},{\"frame\":190,\"eye\":[14,22,-34],\"looks_at\":[0,20,-88],\"fov\":46}]},{\"cut_at\":320,\"keys\":[{\"frame\":320,\"eye\":[30,26,-10],\"looks_at\":[0,20,-88],\"fov\":46},{\"frame\":640,\"eye\":[24,28,10],\"looks_at\":[0,18,-80],\"fov\":46}]}]}");
                            enemyRt.clear(); evSlain.clear(); lumenLights.clear(); cutscenes.clear(); cutscenes["lord_"] = cs; enemyBook.list.back().size = 1.3f; scenesSeen.clear(); npcMet.clear(); scene = Scene{}; sceneLit = SceneLit{}; objects.back().pos = stand + fw * 6.0; const V3 lordAt = objects.back().pos; objects.back().yaw = std::atan2(-fw.x, -fw.z) * 180 / 3.14159265358979 + 180; player.feet = stand; player.vel = { 0, 0, 0 };
                            WorldObject lamp; lamp.id = nextObjId++; lamp.kind = ObjKind::Light; lamp.name = "Test torch"; lamp.pos = lordAt + V3{ fw.z, 0, -fw.x } * 2.5 + V3{ 0, 2, 0 }; lamp.light.color = 0xFFB060; lamp.light.intensity = 4; lamp.light.range = 9; lamp.light.anim = {}; objects.insert(objects.end() - 1, lamp);
                            const uint32_t id = b.id; auto him = [&]() -> const WorldObject& { return objects.back(); }; int f = 0, lines = 0, wait = 0, pics = 0; for (; f < 60 && !scene.on; f++) UpdateGame(1 / 60.0); const bool begins = scene.on && !IsFoe(him()) && !scene.maySkip; double x0 = -1, walked = 0, dark = 9, redOut = 0, burnt = 0; bool ownWay = true, tag = false; double span = 0;
                            for (f = 0; f < 60 * 60 && scene.on; f++) {
                                const V3 was = player.feet; UpdateGame(1 / 60.0); const double t = scene.run.t; if (!scene.on) break; if (scene.pre <= 0 && x0 < 0) { x0 = length(player.feet - lordAt); span = scene.st.k; } else if (x0 >= 0) { const double st = length(player.feet - was); walked += st; ownWay = ownWay && st < 0.12; }
                                if (talk.on && ++wait > 80) { tag |= talk.scene && talk.who == "???"; wait = 0; lines += talk.typed >= talkLetters(talk.pages[talk.page]); TalkUse(); }
                                float rd = 0; const float lit = SceneTorch(lamp.pos, &rd); if (t > 370 && t < 500) dark = std::min(dark, (double)lit); if (t > 545) redOut = lit * rd; burnt = std::max(burnt, (double)bladeFire.ps.size());
                                if ((pics == 0 && t > 60) || (pics == 1 && t > 225) || (pics == 2 && t > 480) || (pics == 3 && t > 575)) { shotB(pics == 0 ? "scene_walks_in" : pics == 1 ? "scene_his_back" : pics == 2 ? "scene_dark_fire" : "scene_red", true); if (pics == 3) shotB("scene_name", false); pics++; } else if (f % 20 == 0) { uiFrame(1 / 60.f); if (pics == 1 && talk.on && talk.fade > 0.95f && wait > 40 && lines == 0) { char shot[256]; snprintf(shot, sizeof shot, "%s/%02d_%s.png", shotDir.c_str(), ++n, "scene_line"); static bool one = false; if (!one) SaveShot(std::string(shot)); one = true; } swap->Present(0, 0); retired.clear(); }
                            }
                            const EnemyRt& e1 = enemyRt[id]; const double faces = std::cos(e1.heading * 3.14159265358979 / 180) * -fw.z + std::sin(e1.heading * 3.14159265358979 / 180) * -fw.x; const bool fights = !scene.on && e1.introduced && e1.run.awake() && IsFoe(him()) && faces > 0.9 && npcMet.count("scene:lord_"); const double apart = length(player.feet - e1.pos);
                            EnemiesReturn(); for (int q = 0; q < 120 && !(scene.on && scene.run.on); q++) UpdateGame(1 / 60.0); const bool again = scene.on && scene.maySkip; if (scene.on && scene.c) { const EnemyDef dd = enemyBook.list.back(); for (int q = 0; q < 10; q++) UpdateGame(1 / 60.0); SceneEnd(dd, enemyRt[id], true); } float rd = 0; const float lit2 = SceneTorch(lamp.pos, &rd); const bool skipped = !scene.on && IsFoe(him()) && lit2 > 0.95f && rd > 0.95f && std::fabs(length(player.feet - enemyRt[id].pos) - apart) < 0.6;
                            const bool good = begins && lines == 2 && tag && walked > 1 && ownWay && dark < 0.05 && redOut > 0.9 && burnt > 20 && fights && again && skipped && pics == 4; char s2[320]; snprintf(s2, sizeof s2, "boss scene: %s, begins %d, %d lines, walked %.1f blocks (room %.0f%%), one way %d, darkest %.2f, red %.2f, flames %.0f, then he fights %d %.1f blocks away, again %d skipped %d, %.0f s, pictures %d", good ? "yes" : "FAILED", begins, lines, walked, span * 100, ownWay, dark, redOut, burnt, fights, apart, again, skipped, f / 60.0, pics); Log(s2); if (!good) titleProblem = "the scene before the boss's fight didn't work";
                            EnemiesReturn(); cutscenes = keepScenes; npcMet = keepMet; settings.timeOfDay = tod; scene = Scene{}; sceneLit = SceneLit{}; bladeFire.ps.clear(); talk = TalkState{}; sceneBlack = 0; scenesSeen.clear(); objects.erase(objects.end() - 2);
                        }
                        demoDrive = drive4; enemyMoves = keepMoves; meshModels.erase(lord.name); meshModels.erase(stick.name); meshModels.erase("Test cape"); capeShapes.clear(); bossEnd = BossEnd{}; bossId = 0; bossIn = 0; finCamW = 0; bag.gold = goldB;
                    }
                    objects.resize(n0); enemyBook = keepBook; enemyRt.clear(); enemyEyesFx.clear(); evSlain.clear(); lumenLights.clear(); lumenFx.ps.clear(); for (int x = -8; x <= 8; x++) for (int z = -8; z <= 8; z++) for (int y = -1; y <= 0; y++) world->set(fl.x + x, fl.y + y, fl.z + z, AIR); meshModels.erase(mm.name); modelGpu.erase(mm.name); play.health = hp0; bag.gold = gold0; player.feet = home; player.vel = { 0, 0, 0 }; playerInvuln = 0;
                }
                if (playMode) {   // the Shifter: he keeps looking at it and away; it is never seen moving, comes nearer, changes, is gone when run at, fights when hit, and by itself once finished
                    const V3 home = player.feet; const size_t n0 = objects.size(); const std::vector<EnvZone> keepZones = info.zones; const std::string bodyWas = game.player.bodyModel; const ShifterSettings keepSet = shiftSet; const int gold0 = bag.gold; const float hp0 = play.health; const double yaw0 = player.yaw, pitch0 = player.pitch;
                    MeshModel mm; mm.name = "Test hero"; mm.unitScale = 1 / 16.0; auto part = [&](const char* nm, int parent, V3 pv, V3 lo, V3 hi) { MeshPart p{}; p.name = nm; for (int k = 0; k < 4; k++) p.parent[k * 5] = 1; for (int k = 0; k < 3; k++) p.s[k] = 1; p.pivot[0] = pv.x; p.pivot[1] = pv.y; p.pivot[2] = pv.z; p.parentPart = parent; mm.parts.push_back(p);
                        MeshModel box; if (!builtinShape("@zone", box)) return; for (const MeshVert& q : box.raw) { MeshVert v = q; v.p[0] = (float)(lo.x + (q.p[0] - box.lo.x) / (box.hi.x - box.lo.x) * (hi.x - lo.x)); v.p[1] = (float)(lo.y + (q.p[1] - box.lo.y) / (box.hi.y - box.lo.y) * (hi.y - lo.y)); v.p[2] = (float)(lo.z + (q.p[2] - box.lo.z) / (box.hi.z - box.lo.z) * (hi.z - lo.z)); mm.raw.push_back(v); mm.vpart.push_back((uint16_t)(mm.parts.size() - 1)); }
                        const uint32_t at = (uint32_t)(mm.raw.size() - box.raw.size()); for (uint32_t k : box.idx) mm.idx.push_back(at + k); };
                    part("torso", -1, { 0, 16, 0 }, { -4, 12, -2 }, { 4, 28, 2 }); part("r_thigh", 0, { -2, 12, 0 }, { -3.6, 0, -1.6 }, { -0.4, 12, 1.6 }); part("l_thigh", 0, { 2, 12, 0 }, { 0.4, 0, -1.6 }, { 3.6, 12, 1.6 }); part("r_upper_arm", 0, { -5, 27, 0 }, { -6.8, 13, -1.5 }, { -4.1, 28, 1.5 }); part("l_upper_arm", 0, { 5, 27, 0 }, { 4.1, 13, -1.5 }, { 6.8, 28, 1.5 }); part("l_grip", 4, { 5.5, 14, -1 }, { 5, 13, -2 }, { 6, 14, -1 }); part("head", 0, { 0, 29, 0 }, { -3, 29, -3 }, { 3, 36, 3 });
                    mm.tw = mm.th = 16; mm.tex.clear(); for (int k = 0; k < 256; k++) for (int c : { 190, 150, 120, 255 }) mm.tex.push_back((uint8_t)c);
                    std::vector<std::pair<std::string, float>> cl{ { "idle", 48 }, { "sw_guard", 48 }, { "sw_run", 18 }, { "sw_walk", 24 }, { "stagger", 21 }, { "knockdown", 24 }, { "enemy_stunned", 36 } }; for (const char* c : { "light_1", "light_2", "light_3", "light_4", "light_5", "heavy" }) { cl.push_back({ std::string("ss_") + c + "_windup", 5.f }); cl.push_back({ std::string("ss_") + c + "_strike", 4.f }); cl.push_back({ std::string("ss_") + c + "_recover", 14.f }); }
                    for (auto& c : cl) { AnimClip a; a.name = c.first; a.length = c.second / 24; mm.clips.push_back(a); } mm.update(); meshModels[mm.name] = mm; game.player.bodyModel = mm.name; shiftBodyKey.clear();
                    const I3 fl{ ifloor(home.x), ifloor(home.y) + 26, ifloor(home.z) }; const int R = 26; auto ground = [&](bool on) { for (int x = -R; x <= R; x++) for (int z = -R; z <= R; z++) { world->set(fl.x + x, fl.y - 1, fl.z + z, on ? reg.find("stone") : AIR); if (std::abs(x) + std::abs(z) > 5 && x % 6 == 0 && z % 6 == 0) for (int y = 0; y < 4; y++) world->set(fl.x + x, fl.y + y, fl.z + z, on ? reg.find("stone") : AIR); } }; ground(true);
                    const V3 stand{ fl.x + 0.5, (double)fl.y, fl.z + 0.5 }; EnvZone z; z.name = "Shifter test"; z.env = "dark"; z.look = "Dark zone"; z.dark = z.shifter = true; z.deep = 60; z.lo = { fl.x - R, fl.y - 4, fl.z - R }; z.hi = { fl.x + R, fl.y + 12, fl.z + R }; info.zones = { z };
                    shifterMem.clear(); shiftRun = ShifterRun{}; shiftRun.rng = 77; shiftZone.clear(); shiftSet = ShifterSettings{}; shiftSet.looksFrom = shiftSet.looksTo = 2; player.flying = false; evSlain.clear(); RebuildSolids();
                    {   // up a flight of stairs: he glides along the line through the treads, the stair clip on him, a little slower; his head goes after the camera
                        const MeshModel keepM = meshModels[mm.name]; MeshModel& hm = meshModels[mm.name]; for (const char* c : { "walk", "run", "stairs_up_2", "stairs_up_run_2" }) { AnimClip a; a.name = c; a.length = 1; hm.clips.push_back(a); } const StairClips keepC = stairClips; stairClips = StairClips{};
                        stairClips.read("{\"clips\":{\"stairs_up_2\":{\"stride_blocks\":1,\"start_blocks\":0.3,\"blocks_per_s\":1},\"stairs_up_run_2\":{\"stride_blocks\":1,\"start_blocks\":0.2,\"blocks_per_s\":1.7}}}"); const int shp = Shapes::get().find("stairs"); const uint32_t stone = reg.find("stone"); const std::vector<EnvZone> zs = info.zones; info.zones.clear();
                        auto flight = [&](bool on) { for (int x = -1; x <= 1; x++) for (int q = 0; q < 4; q++) for (int y = 0; y <= q; y++) world->set(fl.x + x, fl.y + y, fl.z + 2 + q, !on ? AIR : y == q ? makeBlock(stone, shp, 0) : stone); }; flight(true);
                        const bool drv = demoDrive; demoDrive = true; demoCtl = Controls{}; demoCtl.forward = true; player.feet = stand; player.vel = { 0, 0, 0 }; player.yaw = 0; player.pitch = -0.2; heroYawSet = false; heroSt = HeroState{}; heroTargetOn = false; heroCombat = CombatState{}; const float fol = game.player.headFollow; game.player.headFollow = 0.5f;
                        int on = 0, off = 0; double jump = 0, was = 1e9, slow = 9, look = 0; std::string jogs; for (int f = 0; f < 60 * 8 && player.feet.y < fl.y + 3.9; f++) {
                            player.yaw = 0; UpdateGame(1 / 60.0); if (!bodyReady) continue; if (heroSt.wStair > 0.99f && heroStair.kind == 2) { on++; off += std::fabs(bodyAt.pos.y - heroLift - heroStair.line) > 0.2; if (was < 1e8) jump = std::max(jump, std::fabs(bodyAt.pos.y - was)); was = bodyAt.pos.y; slow = std::min(slow, std::hypot(player.vel.x, player.vel.z)); } else was = 1e9; }
                        demoCtl = Controls{}; player.yaw = 0.8; for (int f = 0; f < 40; f++) UpdateGame(1 / 60.0); look = heroHead.camYaw * heroHead.on; const double want = std::remainder(player.yaw - heroYaw, 2 * 3.14159265358979) * 180 / 3.14159265358979 * 0.5;
                        const bool good = on > 20 && off == 0 && jump < 0.13 && slow < playRules.walkSpeed * 0.86 && std::fabs(look - want) < 6 && std::fabs(want) > 10; char q2[256]; snprintf(q2, sizeof q2, "stairs: %s, %d frames on them, %d off the line, at most %.3f up a frame, %.2f of %.2f blocks a second; his head turned %.1f of %.1f degrees", good ? "climbed" : "FAILED", on, off, jump, slow, playRules.walkSpeed, look, want); Log(q2); if (!good) titleProblem = std::string("the stairs: ") + q2;
                        game.player.headFollow = fol; demoDrive = drv; flight(false); info.zones = zs; stairClips = keepC; meshModels[mm.name] = keepM; heroSt = HeroState{}; heroHead = HeadLook{}; heroLift = 0; player.feet = stand; player.vel = { 0, 0, 0 }; player.yaw = yaw0; player.pitch = pitch0; heroYawSet = false;
                    }
                    auto lookAt = [&](V3 p) { V3 d = normalize(p - (stand + V3{ 0, 1.6, 0 })); player.yaw = std::atan2(d.x, d.z); camPos = stand + V3{ 0, 1.6, 0 }; camFwdNow = d; view = XMMatrixLookToLH(XMVectorZero(), XMVectorSet((float)d.x, (float)d.y, (float)d.z, 0), XMVectorSet(0, 1, 0, 0)); proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(70), (float)rw / rh, 0.05f, 1000.f); };
                    const bool drive = demoDrive; demoDrive = true; demoCtl = Controls{}; int f = 0, looks = 0, jumps = 0, pic = 0, hid = 0; shiftSlowest = 0; bool leant = false; double by[5] = { 0, 0, 0, 0, 0 }; int nBy[5] = { 0, 0, 0, 0, 0 }; bool was = false, moved = false; V3 at0{ 0, 0, 0 }, away{ 1, 0, 0 }; float tall1 = 0, tall3 = 0; std::string mapKey = CurrentWorld() + "|Shifter test";
                    auto snap = [&](const char* nm) {   // (a little to the side, or he stands in front of it)
                        const V3 to = normalize(enemyRt[kShifterId].pos - stand); player.yaw = std::atan2(to.x, to.z) + 0.22; player.pitch = 0; bool peek = false; for (int k = 0; k < 4; k++) { RenderWorld(backRTV.Get()); if (k < 3) { swap->Present(0, 0); retired.clear(); }
                            if (k == 1 && shiftSpot.cover) { shiftOut = 0; shiftEye = camPos + V3{ 9, 0, 0 }; for (int j = 0; j < 40 && !ShifterShows(shiftSpot, 0) && length(shiftEye - camPos) > 1; j++) ShifterPeeks(0.1); shiftOut = 1; bool face = false; peek = length(shiftEye - camPos) < 1 && ShifterShows(shiftSpot, 1, &face); EnemiesStep(0.001); } }   // (from the camera behind him, not from his eyes: hidden from there, then leaning out)
                        Log(std::string("shifter picture: ") + (!shiftSpot.cover ? "in the open" : peek ? "leaning out from its cover" : "no peek from here") + ", " + std::to_string(length(enemyRt[kShifterId].pos - camPos)) + " blocks from the camera"); char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, nm); SaveShot(std::string(path)); swap->Present(0, 0); retired.clear(); Log(path); };
                    auto frame = [&]() { UpdateGame(1 / 60.0); player.feet = stand; player.vel = { 0, 0, 0 }; play.health = std::max(play.health, 60.f); };
                    for (; f < 60 * 240 && shiftRun.st != ShifterRun::Fighting && shifterMem[mapKey].phase < 3; f++) {   // look at it when it is there, until that look counts; then away from it
                        const bool there = enemyRt.count(kShifterId) > 0 && shiftRun.st == ShifterRun::Watch; const V3 p = there ? enemyRt[kShifterId].pos : at0; if (there && !shiftRun.looked && (shiftOut >= 1 || !shiftSpot.cover)) lookAt(shifterPoint(shiftSpot, shiftOut, HeroBodyScale() * meshModels[kShifter].sy * 0.8, 0)); else { const V3 d = at0 - stand; lookAt(stand + V3{ -d.x, 1.6, -d.z }); }
                        const bool shown = there && ShifterShows(shiftSpot, shiftOut); const double out0 = shiftOut; const V3 pos0 = there ? enemyRt[kShifterId].pos : at0;
                        frame(); const bool now = enemyRt.count(kShifterId) > 0 && shiftRun.st == ShifterRun::Watch; if (now && was && shown && (length(enemyRt[kShifterId].pos - pos0) > 1e-6 || shiftOut != out0)) moved = true; if (now && shiftOut >= 1 && std::fabs(enemyRt[kShifterId].at.roll) > 10) leant = true;
                        if (now && !was) { jumps++; hid += shiftSpot.cover; const int ph = std::clamp(shifterMem[mapKey].phase, 1, 4); at0 = enemyRt[kShifterId].pos; by[ph] += length(at0 - stand); nBy[ph]++; if (ph == 1 && !tall1) tall1 = (float)meshModels[kShifter].sy; } looks += shiftRun.firstLook; was = now;
                        if (now && !pic && shiftRun.looked) { pic = 1; snap("shifter_watching"); }
                    }
                    const bool grew = shifterMem[mapKey].phase == 3 && looks >= 4; const double d1 = by[1] / std::max(1, nBy[1]), d2 = by[2] / std::max(1, nBy[2]);
                    for (int k = 0; k < 60 * 40 && !(enemyRt.count(kShifterId) && shiftRun.st == ShifterRun::Watch); k++) { lookAt(stand + away); frame(); } const bool close = enemyRt.count(kShifterId) > 0; const double d3 = close ? length(enemyRt[kShifterId].pos - stand) : 0; tall3 = (float)meshModels[kShifter].sy;
                    if (close) snap("shifter_close");
                    if (close) EnemyHurt(*ShifterObject(), 5, 5, enemyRt[kShifterId].pos + V3{ 0, 1, 0 }, stand); const bool wild = close && shiftRun.st == ShifterRun::Fighting && enemyRt[kShifterId].run.hp < shiftSet.wildHealth; float last = play.health; int cuts = 0, k1 = 0; for (; k1 < 60 * 25 && cuts < 3; k1++) { frame(); if (play.health < last - 0.5f) cuts++; play.health = std::max(play.health, 60.f); last = play.health; } const int wildCuts = cuts;
                    {   // it learns from his other fights as well: he begins a cut while something fights him, then the same with only it standing by, then all alone
                        const Habits keepH = habits; const CombatState keepC = heroCombat; auto cut = [&] { heroCombat = CombatState{}; heroWatch = ActWatch{}; TwinsWatch(0.02); const float was = habits.seen; heroCombat.move = Move::Light1; heroCombat.swing++; TwinsWatch(0.02); heroCombat = CombatState{}; return habits.seen - was; };
                        const float inFight = cut(); const auto st0 = shiftRun.st; shiftRun.st = ShifterRun::Watch; const float watched = cut(); shiftRun.st = st0; std::map<uint32_t, EnemyRt> rest; rest.swap(enemyRt); const float alone = cut(); rest.swap(enemyRt);
                        const bool ok = inFight == 1 && std::fabs(watched - kSeenWatching) < 1e-4f && alone == 0; Log("shifter, learning: " + std::to_string(inFight) + " in its fight, " + std::to_string(watched) + " standing by, " + std::to_string(alone) + " with nobody there" + (ok ? "" : " - FAILED")); if (!ok) titleProblem = "the Shifter doesn't learn"; habits = keepH; heroCombat = keepC; heroWatch = ActWatch{};
                    }
                    shifterFightOver(shiftRun); ShifterTake(true); shifterMem[mapKey] = { 4, 0, 0, false }; shiftRun.wait = 0.1; for (int k = 0; k < 60 * 30 && shiftRun.st != ShifterRun::Fighting; k++) { lookAt(stand + away); frame(); } const bool itself = shiftRun.st == ShifterRun::Fighting && enemyRt.count(kShifterId) && enemyRt[kShifterId].run.hp == shiftSet.trueHealth;
                    bool harder = false; if (itself) { journeyHard = kOneLife; frame(); harder = std::fabs(enemyRt[kShifterId].run.hp - shiftSet.trueHealth * difficulty(kOneLife).health) < 1; journeyHard = kNormal; frame(); harder = harder && std::fabs(enemyRt[kShifterId].run.hp - shiftSet.trueHealth) < 1; Log(std::string("difficulty: an enemy's health follows the level: ") + (harder ? "yes" : "FAILED")); }
                    cuts = 0; last = play.health; for (int k = 0; k < 60 * 25 && cuts < 2; k++) { frame(); if (play.health < last - 0.5f) cuts++; play.health = std::max(play.health, 60.f); last = play.health; }
                    const bool notSaved = SavedObjects().size() == n0; for (int k = 0; k < 60 && enemyRt.count(kShifterId) && !enemyRt[kShifterId].run.dead; k++) EnemyHurt(*ShifterObject(), 40, 1, stand, stand); for (int k = 0; k < 200; k++) frame();
                    const SaveGame::Shifted fell = shifterMem[mapKey]; const bool notYet = !fell.beaten && fell.wave == 2 && fell.phase == 2 && fell.looks * 2 >= fell.need - 1 && fell.rest > 170 && fell.rest <= 180 && !ShifterObject();   // (the pause; then the middle phase)
                    auto count = [&] { int c = 0; for (const auto& e : enemyRt) c += isShifter(e.first) && !e.second.run.dead; return c; }; int early = 0; for (int k = 0; k < 60 * 12; k++) { lookAt(stand + away); frame(); early = std::max(early, count()); }
                    shifterMem[mapKey].rest = 0.5; int watch2 = 0, still = 0, shifted = 0; V3 p0{ 0, 0, 0 }, p1{ 0, 0, 0 }; bool had = false; for (int k = 0; k < 60 * 60 && still < 90; k++) { lookAt(stand + away); frame(); const bool both2 = shiftRun.st == ShifterRun::Watch && count() == 2; if (both2) { watch2 = 1; const V3 a = enemyRt[kShifterId].pos, b = enemyRt[kShifterId + 1].pos; if (had) { still++; shifted += length(a - p0) > 1e-6 || length(b - p1) > 1e-6; } p0 = a; p1 = b; } had = both2; }
                    const double apart = watch2 ? length(p0 - p1) : 0; if (watch2) { lookAt((p0 + p1) * 0.5 + V3{ 0, 1.6, 0 }); snap("shifter_pair"); }
                    shifterFightOver(shiftRun); ShifterTake(false); shifterMem[mapKey].phase = 4; shifterMem[mapKey].looks = shifterMem[mapKey].need = 0; shiftRun.wait = 0.1; int two = 0; for (int k = 0; k < 60 * 40 && !(shiftRun.st == ShifterRun::Fighting && count() == 2); k++) { lookAt(stand + away); frame(); play.health = 100; } two = shiftRun.st == ShifterRun::Fighting ? count() : 0;
                    int hand = 0, both = 0; for (int k = 0; k < 60 * 12; k++) { frame(); if (play.health < 99.5f) both++; play.health = 100; for (const auto& e : enemyRt) hand += isShifter(e.first) && !e.second.own.empty(); } snap("shifter_two");
                    for (int j = 0; j < 200 && count(); j++) { for (size_t i = 0; i < objects.size(); i++) if (isShifter(objects[i].id) && enemyRt.count(objects[i].id) && !enemyRt[objects[i].id].run.dead) { const WorldObject w = objects[i]; EnemyHurt(w, 40, 1, stand, stand); } frame(); play.health = 100; } for (int k = 0; k < 200; k++) { frame(); play.health = 100; }
                    const SaveGame::Shifted& af = shifterMem[mapKey]; const bool wave = notYet && !early && watch2 && !shifted && apart > 3 && two == 2 && hand > 600 && both > 0 && !af.beaten && af.wave == 2 && af.phase == 2 && af.rest > 160;
                    Log("shifter, beaten: quiet for three minutes" + std::string(notYet && !early ? "" : " FAILED (phase " + std::to_string(fell.phase) + ", " + std::to_string(fell.rest) + " s, " + std::to_string(early) + " early)") + "; then " + (watch2 ? "two watch him, " + std::to_string(apart) + " blocks apart" : std::string("NO two watch him")) + (shifted ? ", MOVED" : "") + "; " + std::to_string(two) + " fight, by their own hand for " + std::to_string(hand) + " frames, " + std::to_string(both) + " hits in 12 s; and again after that" + (wave ? "" : " - FAILED"));
                    const bool over = wave && !ShifterObject() && bag.gold == gold0 + shiftSet.trueLumen * 3; for (int k = 0; k < 60 * 20; k++) frame(); const bool stays = !ShifterObject();
                    demoDrive = drive; const bool good = grew && hid * 2 >= jumps && leant && shiftSlowest < 12 && !moved && d2 < d1 && d3 < d2 && d3 > 2 && tall3 < tall1 * 0.95f && wild && wildCuts >= 3 && itself && harder && cuts >= 2 && notSaved && over && stays;
                    Log("shifter: " + std::to_string(looks) + " looks, stood at " + std::to_string(jumps) + " places (" + std::to_string(hid) + " behind something" + (leant ? ", leaning out" : ", NOT leaning out") + "), its slowest frame " + std::to_string(shiftSlowest) + " ms, " + std::to_string(d1) + " then " + std::to_string(d2) + " then " + std::to_string(d3) + " blocks away" + (moved ? ", MOVED while there" : "") + (grew ? "" : ", did NOT change") + ", tall " + std::to_string(tall1) + " to " + std::to_string(tall3) + (wild ? ", struck: fights" : ", struck: does NOT fight") + " (" + std::to_string(wildCuts) + " cuts in " + std::to_string(k1 / 60) + " s)" + (itself ? ", finished: attacks by itself" : ", finished: does NOT attack") + " (" + std::to_string(cuts) + " cuts)" + (over && stays ? ", beaten for good" : ", beating it FAILED") + (notSaved ? "" : ", it would be SAVED") + (good ? "" : " - FAILED")); if (!good) titleProblem = "the Shifter didn't work";
                    {   // echo and the animations' sounds (this machine has no sound card: the effect by hand, the sounds counted)
                        const bool fx = RoomSelfTest(); MeshModel& hm = meshModels[mm.name]; for (auto& c : std::vector<std::pair<const char*, float>>{ { "walk", 24 }, { "run", 18 }, { "jump_land", 8 } }) if (hm.findClip(c.first) < 0) { AnimClip a; a.name = c.first; a.length = c.second / 24; hm.clips.push_back(a); }
                        const ClipSounds keepCS = clipSounds; const Bag keepBag2 = bag; clipSounds = ClipSounds{}; std::string cerr2; clipSounds.read("{\"fps\":24,\"sets\":{\"step_rock\":{\"files\":[\"none.wav\"]},\"land\":{\"files\":[\"none.wav\"]}},\"ground_if_none\":\"rock\",\"clips\":{\"walk\":[{\"frame\":0,\"set\":\"step\",\"ground\":true},{\"frame\":12,\"set\":\"step\",\"ground\":true}],\"run\":[{\"frame\":0,\"set\":\"step\",\"ground\":true},{\"frame\":9,\"set\":\"step\",\"ground\":true}],\"jump_land\":[{\"frame\":0,\"set\":\"land\"}]}}", &cerr2);
                        bag.eq[EquipSlot::Weapon].clear(); heroDraw = WeaponDraw{}; clipListen.clear(); clipPlayed.clear(); const bool drive5 = demoDrive; demoDrive = true; demoCtl = Controls{}; for (int k = 0; k < 40; k++) { UpdateGame(1 / 60.0); player.feet = stand; } clipPlayed.clear(); demoCtl.forward = true; for (int k = 0; k < 300; k++) { UpdateGame(1 / 60.0); player.feet = stand; } int stepsN = 0; for (auto& kv : clipPlayed) if (kv.first.rfind("step", 0) == 0) stepsN += kv.second;
                        demoCtl.forward = false; for (int k = 0; k < 40; k++) { UpdateGame(1 / 60.0); player.feet = stand; } clipPlayed.clear(); player.feet = stand + V3{ 0, 2, 0 }; player.vel = { 0, 0, 0 }; for (int k = 0; k < 90; k++) UpdateGame(1 / 60.0); const int lands = clipPlayed["land"]; demoDrive = drive5; demoCtl = Controls{};
                        const bool roomsWas = playerSounds.rooms; playerSounds.rooms = true; roomProbe.clear(); info.zones.clear(); heroDarkIn = 0; UpdateRoom(1 / 60.0); const RoomSound outN = roomNow; const std::string outW = roomWords(roomNow, roomProbe.view());
                        for (int x = -7; x <= 7; x++) for (int y = 0; y <= 7; y++) for (int z2 = -7; z2 <= 7; z2++) if (std::abs(x) == 7 || std::abs(z2) == 7 || y == 7) world->set(fl.x + x, fl.y + y, fl.z + z2, reg.find("stone")); player.feet = stand; roomProbe.clear(); UpdateRoom(1 / 60.0); const RoomSound inN = roomNow; const std::string inW = roomWords(roomNow, roomProbe.view());
                        {   // a swing in that dark room: lit like the room, not painted over it
                            for (int i = 0; i < 6; i++) { const double g = -1.5 + i * 0.6, y0 = player.yaw + g; const V3 d{ std::sin(y0), -0.12, std::cos(y0) }; swingTrail.push_back({ stand + V3{ 0, 1.1, 0 } + d * 0.5, stand + V3{ 0, 1.1, 0 } + d * 1.7, 0.1f - i * 0.02f, 1 }); }
                            const bool pm = playMode; char path[256]; for (int k = 0; k < 4; k++) { RenderWorld(backRTV.Get()); if (k < 3) { swap->Present(0, 0); retired.clear(); } } playMode = pm;
                            snprintf(path, sizeof path, "%s/%02d_swing_trail.png", shotDir.c_str(), ++n); SaveShot(std::string(path)); swap->Present(0, 0); retired.clear(); Log(path); swingTrail.clear();
                        }
                        for (int x = -7; x <= 7; x++) for (int y = 0; y <= 7; y++) for (int z2 = -7; z2 <= 7; z2++) if (std::abs(x) == 7 || std::abs(z2) == 7 || y == 7) world->set(fl.x + x, fl.y + y, fl.z + z2, AIR); playerSounds.rooms = roomsWas; roomProbe.clear();
                        clipSounds = keepCS; bag = keepBag2; clipListen.clear(); const bool fine = fx && stepsN >= 5 && stepsN <= 25 && lands == 1 && inN.wet > outN.wet * 2 && inN.t60 > outN.t60;
                        Log(std::string("echo: the effect ") + (fx ? "works" : "FAILED") + ", in the open: " + outW + "; in a stone room: " + inW + "; five seconds of walking: " + std::to_string(stepsN) + " steps heard, a landing: " + std::to_string(lands) + (fine ? "" : " - FAILED")); if (!fine) titleProblem = "echo or the animations' sounds didn't work";
                    }
                    ShifterTake(false); shifterMem.clear(); shiftRun = ShifterRun{}; shiftZone.clear(); shiftSet = keepSet; info.zones = keepZones; ground(false); game.player.bodyModel = bodyWas; meshModels.erase(mm.name); modelGpu.erase(mm.name); meshModels.erase(kShifter); shiftBodyKey.clear(); enemyBook.extra.clear(); objects.resize(n0); enemyRt.clear(); evSlain.clear(); bag.gold = gold0; play.health = hp0; player.feet = home; player.vel = { 0, 0, 0 }; player.yaw = yaw0; player.pitch = pitch0; playerInvuln = 0; heroDarkIn = heroDarkDeep = 0; bodyReady = false; heroAnimOn = false; fx.clear(); RebuildSolids();
                }
                if (playMode) {   // a drawbridge with him on it: a lever's flip, it turns, he rides along; a turntable takes him round
                    const size_t n0 = objects.size(); const V3 home = player.feet; BlockModel bm; bm.name = "Test turntable"; bm.resize(5, 1, 5); for (BlockId& v : bm.cells) v = reg.find("planks"); models.store(bm); ModelChanged(bm.name);
                    WorldObject o; o.id = nextObjId++; o.kind = ObjKind::Contraption; o.model = bm.name; o.name = "Turntable"; o.pos = home + V3{ 0, 30, 0 }; o.turn.how = 1; o.turn.axis = 1; o.turn.pivot = { 2.5, 0.5, 2.5 }; o.turn.angle = 90; o.turn.speed = 60; o.turn.on = false; objects.push_back(o);
                    player.flying = false; player.feet = o.pos + V3{ 1.5, 1.001, 0 }; player.vel = { 0, 0, 0 }; UpdateContraptions(0.016); evHeld.insert(o.id); int f = 0; for (; f < 400; f++) { UpdateContraptions(1 / 60.0); if (!turnRun[o.id].moving) break; }
                    const V3 rel = player.feet - o.pos; const bool rode = std::fabs(turnRun[o.id].a - 90) < 1e-6 && std::fabs(rel.x) < 0.1 && std::fabs(rel.z + 1.5) < 0.1 && std::fabs(rel.y - 1) < 0.05;
                    objects.back().turn.axis = 2; objects.back().turn.pivot = { 0.5, 0.5, 2.5 }; objects.back().turn.angle = 40; evHeld.erase(o.id); turnRun.clear(); player.feet = o.pos + V3{ 1.0, 1.001, 0 }; UpdateContraptions(0.016); evHeld.insert(o.id); for (f = 0; f < 400; f++) { UpdateContraptions(1 / 60.0); if (!turnRun[o.id].moving) break; }
                    const V3 r2 = player.feet - o.pos; const bool lifted = turnRun[o.id].a == 40 && r2.y > 2.4 && r2.y < 4.2 && world->boxFree(player.feet, player.halfW, player.height);
                    Log("contraption: " + std::string(rode ? "he rode it round" : "riding round FAILED") + (lifted ? ", lifted with it" : ", lifting FAILED") + " (" + std::to_string(rel.x) + " " + std::to_string(rel.y) + " " + std::to_string(rel.z) + "; " + std::to_string(r2.x) + " " + std::to_string(r2.y) + ")");
                    if (!rode || !lifted) titleProblem = "riding a contraption didn't work";
                    evHeld.erase(o.id); objects.resize(n0); ContraptionsStop(); RebuildSolids(); player.feet = home; player.vel = { 0, 0, 0 };
                    // stairs with a button for each way, he rides; two plates for one gate; a lift that comes back by itself; a puzzle's card
                    auto keepEv = events; const auto keepTaken = inv.taken; std::string bad; auto put = [&](const char* m, const char* nm, V3 at) { WorldObject q; q.id = nextObjId++; q.model = m; ApplyPreset(q); q.name = nm; q.pos = at; objects.push_back(q); return q.id; };
                    WorldObject st = o; st.id = nextObjId++; st.name = "T stairs"; st.turn = TurnSettings{}; st.turn.how = 3; st.turn.axis = 1; st.turn.pivot = { 2.5, 0.5, 2.5 }; st.turn.speed = 90; objects.push_back(st);
                    WorldObject gt = o; gt.id = nextObjId++; gt.name = "T gate"; gt.pos = o.pos + V3{ 20, 0, 0 }; gt.turn = TurnSettings{}; gt.turn.how = 4; gt.turn.on = false; gt.turn.slide = { 0, 3, 0 }; gt.turn.back = 1; objects.push_back(gt);
                    const uint32_t b1 = put("@button", "T one", home), b2 = put("@button", "T two", home), p1 = put("@plate", "T plate", home + V3{ 40, 30, 0 }), p2 = put("@plate", "T plate 2", home + V3{ 44, 30, 0 });
                    for (WorldObject& q : objects) { if (q.id == b1) { q.use.opens = "T stairs"; q.use.opensPlace = 3; } if (q.id == b2) q.use.opens = "T stairs"; if (q.id == p1 || q.id == p2) q.use.opens = "T gate"; }
                    events.clear(); { EventCard c; c.when = { When::GetsTo, "T stairs", 4 }; c.ifs = { { If::IsAt, "T plate", 1 } }; c.dos = { { Do::FlagOn, "", "t-solved" } }; events.push_back(c); } evRun.flags.erase("t-solved"); platesFresh = false;
                    auto steps = [&](double sec) { for (int k = 0; k < (int)(sec * 60); k++) { UpdateContraptions(1 / 60.0); UpdateUsables(1 / 60.0); } }; auto at = [&](uint32_t id) { return turnRun[id].a; };
                    player.feet = st.pos + V3{ 1.5, 1.001, 0 }; steps(0.1); UseGo((int)b1); const bool in = pressT.count(b1) > 0; steps(0.6); const bool halfway = turnRun[st.id].moving; steps(4); V3 rr = player.feet - st.pos; if (!in || !halfway || at(st.id) != 180 || std::fabs(rr.x + 1.5) > 0.12 || std::fabs(rr.z) > 0.12 || std::fabs(rr.y - 1) > 0.05) bad += " stairs(" + std::to_string(at(st.id)) + " " + std::to_string(rr.x) + " " + std::to_string(rr.z) + ")";
                    UseGo((int)b2); steps(3); if (at(st.id) != 270 || !evRun.flags.count("t-solved")) bad += " next place or its card"; const WorldMemory mem = CaptureMemory(); if (!mem.places.count(st.id) || mem.places.at(st.id) != 3) bad += " remembered";
                    player.feet = home + V3{ 40, 30.09, 0 }; steps(3); const bool up = at(gt.id) == 3 && ThingPlace(objects[n0 + 4]) == 2; plateDown[p2] = 1e6f; player.feet = home + V3{ 0, 30, 60 }; steps(2); const bool both = at(gt.id) == 3; plateDown[p2] = 0.1f; steps(3); if (!up || !both || at(gt.id) != 0) bad += " plates(" + std::to_string(up) + std::to_string(both) + " " + std::to_string(at(gt.id)) + ")";
                    for (WorldObject& q : objects) if (q.id == b2) q.use.opens = "T gate"; player.feet = gt.pos + V3{ 0, 1.001, 0 }; UseGo((int)b2); steps(2.4); const double hi = player.feet.y - gt.pos.y; steps(4); const double lo = player.feet.y - gt.pos.y; if (std::fabs(hi - 4) > 0.05 || std::fabs(lo - 1) > 0.05 || at(gt.id) != 0) bad += " lift(" + std::to_string(hi) + " " + std::to_string(lo) + ")";
                    {   // how its settings look
                        ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame(); const int ids[] = { (int)n0, (int)n0 + 1, (int)n0 + 4 }; for (int w = 0; w < 3; w++) { ImGui::SetNextWindowPos(ImVec2(2 + w * cw / 3.f, 2)); ImGui::SetNextWindowSize(ImVec2(cw / 3.f - 4, ch - 4.f)); ImGui::Begin(("t-insp" + std::to_string(w)).c_str(), nullptr, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar); if (w < 2) ContraptionInspector(objects[ids[w]]); else { objects[ids[w]].use.also = { { "T stairs", 2 } }; UseInspector(objects[ids[w]]); } ImGui::End(); }
                        ImGui::Render(); const float black[4] = { 0, 0, 0, 1 }; ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(backRTV.Get(), black); D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
                        char shot[256]; snprintf(shot, sizeof shot, "%s/%02d_%s.png", shotDir.c_str(), ++n, "contraption_settings"); Pic p3; p3.name = "contraption_settings"; p3.night = true; p3.loose = true; SaveShot(shot, &p3.px); swap->Present(0, 0); retired.clear(); pics.push_back(std::move(p3)); Log(shot);
                    }
                    Log("machines: " + (bad.empty() ? std::string("stairs go where each button says, plates hold the gate, the lift comes back by itself, the card sees it: yes") : "FAILED:" + bad)); if (!bad.empty()) titleProblem = "buttons and machines didn't work:" + bad;
                    events = keepEv; inv.taken = keepTaken; turnPlace.clear(); turnWait.clear(); pressT.clear(); plateDown.clear(); useAnim.clear(); doorGpu.clear(); evHeld.erase(gt.id); evRun.flags.erase("t-solved"); objects.resize(n0); ContraptionsStop(); RebuildSolids(); player.feet = home; player.vel = { 0, 0, 0 };
                }
                if (playMode) { const std::string bad = MechSelfTest(n); if (!bad.empty()) titleProblem = "the mech:" + bad; }
                { const std::string bad = HgSelfTest(n); if (!bad.empty()) titleProblem = "the hangar:" + bad; }
                if (playMode) {   // through a loading zone into another map: in, black, loaded, out of the zone that leads back
                    const std::string from = CurrentWorld(), other = "Zone test"; { WorldInfo wi; wi.name = other; wi.layers = { { "grass", 1 }, { "stone", 3 } }; std::string dir = WorldsDir() + "/" + other; wi.save(dir);
                        WorldObject z; z.id = 1; z.model = "@loadzone"; ApplyPreset(z); z.name = "Way back"; z.pos = { 8.5, 0, 8.5 }; z.yaw = 90; z.teleport.world = from; saveObjects(dir + "/objects.txt", { z }); }
                    RefreshWorlds(); const V3 fw{ std::sin(heroYaw), 0, std::cos(heroYaw) };
                    WorldObject o; o.id = nextObjId++; o.model = "@loadzone"; ApplyPreset(o); o.name = "Way in"; o.pos = player.feet - fw * 1.0; o.yaw = heroYaw * 180 / 3.14159265358979; o.teleport.world = other; objects.push_back(o); const uint32_t lz = o.id; player.flying = false;
                    WorldObject sf; sf.id = nextObjId++; sf.model = "@checkpoint"; ApplyPreset(sf); sf.name = "Old shrine"; sf.pos = player.feet - V3{ 1.2, 0, 0 }; objects.push_back(sf); shrines.clear(); ShrineRested(sf); { double y; Log(std::string("shrines: the first one ") + (enemyFloor(*world, player.feet, 0.5, 1, y) ? "has ground under it" : "hangs IN THE AIR (he will fall)")); }
                    std::string seen; int was = -1, f = 0; float most = 0; const bool drive = demoDrive; demoDrive = true; demoCtl = Controls{};
                    for (; f < 4000; f++) {
                        const double step = loadingOn ? 0.1 : 1 / 60.0; UpdateGame(step); if (pending) { auto p = pending; pending = nullptr; p(); }
                        if (zoneRun.stage != was) { was = zoneRun.stage; seen += std::to_string(was); } most = std::max(most, zoneRun.black);
                        if (f % 10 == 0) { uiFrame((float)step); swap->Present(0, 0); retired.clear(); } if (loadingOn) Sleep(2);
                        if (!zoneRun.stage && f > 5) break;
                    }
                    demoDrive = drive; V3 want{ 0, 0, 0 }; for (const WorldObject& q : objects) if (q.name == "Way back") want = zoneOut(q);
                    SaveGame sg; const bool saved = journeySlot >= 0 && readSave(saveSlotPath(SavesHome(), journeySlot), sg) && sg.world == other; const double off = length(player.feet - want);
                    const bool ok = seen == "1230" && CurrentWorld() == other && most == 1 && off < 1.5 && saved;
                    Log("loading zone: stages " + seen + " in " + std::to_string(f) + " frames, now in " + CurrentWorld() + ", " + std::to_string(off) + " blocks from where he should come out" + (saved ? ", saved there" : ", NOT saved") + (ok ? "" : " - FAILED"));
                    if (!ok) titleProblem = "the loading zone didn't work"; (void)lz;
                    if (ok) {   // from shrine to shrine: on this map, then back to the first one
                        for (int k = 0; k < 240 && zoneRun.stage; k++) UpdateGame(1 / 60.0); const V3 h = player.feet; WorldObject a = sf, b = sf; a.id = nextObjId++; a.name = "Shrine by the gate"; a.pos = h - V3{ 1.2, 0, 0 }; b.id = nextObjId++; b.name = "Shrine in the field"; b.pos = h + V3{ 14, 0, 0 }; objects.push_back(a); objects.push_back(b); std::string bad;
                        player.feet = b.pos + V3{ 0, 0, 1.3 }; ShrineRested(b); player.feet = h; ShrineRested(a); if (shrines.size() != 3 || shrineTo.size() != 2 || shrineTo[0].s.id != b.id || shrineTo[1].s.id != sf.id) bad += " list(" + std::to_string(shrines.size()) + " " + std::to_string(shrineTo.size()) + ")";
                        auto go = [&](int row, uint32_t id, const std::string& w, V3 at) {
                            ShrineOpen(); if (!shrineOpen || !paused) { bad += " not open"; return; } for (int k = 0; k < 12; k++) { uiFrame(1 / 30.f); if (k == 11 && !row) SaveShot(shotDir + "/shrine_travel.png"); swap->Present(0, 0); retired.clear(); }
                            if (row) OnKey(VK_DOWN, false); OnKey(VK_RETURN, false); demoDrive = true; demoCtl = Controls{}; float dark = 0; int q = 0;
                            for (; q < 4000 && (zoneRun.stage || q < 5); q++) { const double step = loadingOn ? 0.1 : 1 / 60.0; UpdateGame(step); if (pending) { auto p = pending; pending = nullptr; p(); } dark = std::max(dark, zoneRun.black); if (q % 10 == 0) { uiFrame((float)step); swap->Present(0, 0); retired.clear(); } if (loadingOn) Sleep(2); }
                            demoDrive = drive; const double off2 = std::hypot(player.feet.x - at.x, player.feet.z - at.z); if (zoneRun.stage || shrineOpen || paused || dark < 1 || CurrentWorld() != w || off2 > 0.6 || std::fabs(player.feet.y - at.y) > 1.5) bad += " to " + std::to_string(id) + "(" + CurrentWorld() + " " + std::to_string(off2) + " " + std::to_string(player.feet.y - at.y) + " dark " + std::to_string(dark) + ")";
                        };
                        go(0, b.id, other, b.pos + V3{ 0, 0, 1.3 });
                        {   // a door in front of him: Use, and he runs through by himself and stands clear of it on the other side; the same door with that switched off: he stays
                            WorldObject dr; dr.id = nextObjId++; dr.model = "@lever"; ApplyPreset(dr); dr.name = "Way through"; dr.kind = ObjKind::Door; dr.door.w = 2; dr.door.h = 3; dr.door.field = false; dr.yaw = 0; const V3 dn = doorNormal(dr); dr.pos = player.feet - dn * 1.3; const size_t nd = objects.size(); objects.push_back(dr); std::string wrong;
                            const V3 from2 = player.feet; const bool drv = demoDrive; demoDrive = true;
                            const auto keepStill = GpuModel(dr.model).boxesStill; GpuModel(dr.model).boxesStill.clear();   // (the lever stands in for a door: open, nothing of it is in the way, as with a real one's halves)
                            for (int k = 0; k < 2; k++) {
                                objects[nd].door.walk = k == 0; doorRt.clear(); doorOpenerSide.clear(); player.feet = from2; player.vel = { 0, 0, 0 }; player.onGround = true; heroSt = HeroState{}; heroYaw = std::atan2(-dn.x, -dn.z); heroYawSet = true; demoCtl = Controls{}; for (int q = 0; q < 5; q++) UpdateGame(1 / 60.0);
                                const int seen = HeroDoorInReach(); const bool opened = seen == (int)dr.id && HeroOpenDoor(seen); bool ran = false; int q = 0; for (; q < 300; q++) { UpdateGame(1 / 60.0); ran |= doorWalk.on; if (q % 20 == 0) { uiFrame(1 / 60.f); swap->Present(0, 0); retired.clear(); } if (q > 20 && !doorWalk.on) break; }
                                const double p = -dot(player.feet - objects[nd].pos, dn); if (!opened || doorWalk.on || ran != (k == 0) || (k == 0 ? p < 1.8 : p > 0)) wrong += " " + std::to_string(k) + "(" + std::to_string(opened) + std::to_string(ran) + std::to_string(doorWalk.on) + " at " + std::to_string(p) + ", zone " + std::to_string(zoneRun.stage) + " flying " + std::to_string(player.flying) + " locked " + std::to_string(heroSt.locked) + " frozen " + std::to_string(Frozen()) + ")";
                            }
                            demoDrive = drv; GpuModel(dr.model).boxesStill = keepStill; objects.resize(nd); doorRt.clear(); doorGpu.clear(); doorOpenerSide.clear(); RebuildSolids(); Log("doors: " + (wrong.empty() ? std::string("opened by hand, he runs through by himself; switched off, he stays: yes") : "FAILED:" + wrong)); if (!wrong.empty()) titleProblem = "running through a door didn't work:" + wrong;
                        }
                        shrineHere = b.id; ShrineList(); int back = -1; for (int k = 0; k < (int)shrineTo.size(); k++) if (shrineTo[k].s.id == sf.id && shrineTo[k].s.world == from) back = k; if (back != 1) bad += " way back"; else go(1, sf.id, from, sf.pos + V3{ 1.2, 0, 0 });
                        SaveGame s2; if (!readSave(saveSlotPath(SavesHome(), journeySlot), s2) || s2.shrines.size() != 3 || s2.world != from) bad += " not saved";
                        Log("shrines: " + (bad.empty() ? std::string("from one to another on this map, and back to the first map; all kept in the save: yes") : "FAILED:" + bad)); if (!bad.empty()) titleProblem = "going from shrine to shrine didn't work:" + bad;
                    }
                }
                Log(std::string("title screen: New Game ") + (titleOn ? "never finished" : played ? "burned away and started the game" : "closed without starting the game"));
                if (titleOn) { titleProblem = "New Game never finished"; CloseTitle(); } else if (!played) titleProblem = "New Game didn't start the game";
                if (playMode) StopPlay();
                {   // the driver test, in fast motion: every step measured, the settings back as they were
                    const Settings was = settings; if (world && !titleOn) { DriverTestStart(0, true); int f = 0; const auto t0 = std::chrono::steady_clock::now(); for (; f < 4000 && bench.driver && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 260; f++) { FrameBody(1 / 30.0); swap->Present(0, 0); retired.clear(); }
                        std::ifstream in(ExeDir() + "logs/driver_test.txt"); std::string l; int lines = 0; while (std::getline(in, l)) { lines += l.find("of a core") != std::string::npos; Log("  " + l); }
                        const bool ok = lines == 3 && !bench.on && settings.bounce == was.bounce && settings.rayTracing == was.rayTracing && settings.timeOfDay == was.timeOfDay; Log("driver test: " + std::to_string(lines) + " of 3 steps in " + std::to_string(f) + " frames" + (ok ? "" : " FAILED")); if (!ok) titleProblem = "the driver test didn't go through"; bench = Bench{}; settings = was; }
                    else Log("driver test: no world open, skipped");
                }
                titleBlackIn = 0;
            }
        }
        if (titleProblem.empty()) {   // the title over a living world: another map of the project opens behind it, seen from its spawn point, the keeper in his stand-in's place; the times, the menu, the eyes; then the map that was open comes back
            const std::string home = CurrentWorld(), bodyWas = game.player.bodyModel, wantWas = game.titleWorld; const Settings was = settings; const bool keepPlain = plainView;
            for (const char* v : { "keeper_M_v1", "keeper_F_v2" }) { MeshModel m = meshModels["@enemy-walker"]; m.name = v; if (v[7] == 'F') { AnimClip c; c.name = "title_sit"; c.length = 10; m.clips.push_back(c); } meshModels[v] = m; } game.player.bodyModel = "keeper_F_v2";
            CreateWorld("Menu test", 0); Capture(false); const std::string made = CurrentWorld(); waitLoaded(); const BlockId lg = reg.find("log"), lf = reg.find("leaves"), st = reg.find("stone");
            for (int k = 0; k < 9; k++) { const int x = -14 + (k * 7) % 27, z = -9 - (k * 5) % 17; for (int y = 0; y < 5; y++) world->set(x, y, z, lg ? lg : st); for (int i = -2; i <= 2; i++) for (int j = -2; j <= 2; j++) for (int y = 4; y < 7; y++) if (std::abs(i) + std::abs(j) + (y - 4) < 4) world->set(x + i, y, z + j, lf ? lf : st); }
            WorldObject o; o.id = nextObjId++; o.kind = ObjKind::Prop; o.model = "keeper_M_v1"; o.pos = { 1.8, 0, -3.2 }; o.yaw = 160; objects.push_back(o); o = WorldObject{}; o.id = nextObjId++; o.kind = ObjKind::Prop; o.model = "@chest"; o.pos = { 2.6, 0, -4.4 }; o.scale = 0.6; o.lit = true; o.light.range = 14; o.light.intensity = 2; o.light.color = 0xFFB050; objects.push_back(o);
            info.hasSpawn = true; info.spawn = { 0, 0, 0 }; info.spawnYaw = 3.14159265358979; info.startHour = 19.3f; EnvZone z; z.name = "Menu dark"; z.env = "dark"; z.look = "Dark zone"; z.dark = true; z.deep = 40; z.lo = { -200, -20, -160 }; z.hi = { 200, 50, -46 }; info.zones = { z };
            RebuildSolids(); SaveWorld(); OpenWorld(home); Capture(false); player.feet = { 3.5, 9, 4.5 }; const V3 stood = player.feet; game.titleWorld.clear();
            OpenTitle(true); openStep = -1; titleS.skippable = false; std::string bad; int f = 0; const auto t0 = std::chrono::steady_clock::now();
            FrameBody(1 / 60.0); swap->Present(0, 0); retired.clear(); if (!titleWorldOn || CurrentWorld() != made) bad += " its world didn't open;"; titleS.t = 0.1f;
            for (; f < 3000 && loadingOn && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 120; f++) { titleS.t = 0.1f; FrameBody(1 / 30.0); swap->Present(0, 0); retired.clear(); }
            if (loadingOn) bad += " it never finished loading;"; if (!titleKeeperOk || !titleLampId) bad += " no keeper or no light;";
            auto at = [&](float sec, const char* name) {
                titleS.t = sec - 0.6f; titleReady = 5; for (int q = 0; q < 6; q++) { FrameBody(0.1); if (q < 5) { swap->Present(0, 0); retired.clear(); } }
                char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.png", shotDir.c_str(), ++n, name); Pic p; p.name = name; p.night = true; p.loose = true; SaveShot(path, &p.px); swap->Present(0, 0); retired.clear(); double l = 0; for (size_t q = 0; q < p.px.size(); q += 4) l += p.px[q] + p.px[q + 1] + p.px[q + 2]; l /= std::max<size_t>(1, p.px.size() / 4 * 3); pics.push_back(std::move(p)); Log(path); return l;
            };
            const double dark = at(10.2f, "title_world_before"), lit = at(12.4f, "title_world_lantern"); at(18.6f, "title_world_burning"); at(24.f, "title_world_menu"); const double eyes = titleEyes(28.9f, game.titleNight); at(28.9f, "title_world_eyes");
            OpenOptions(); at(33.f, "title_world_options"); CloseOptions();
            if (lit < dark + 1) bad += " the lantern didn't light it;"; if (eyes < 0.9) bad += " no eyes;";
            CloseTitle(); if (CurrentWorld() != home || length(player.feet - stood) > 0.01 || titleWorldOn || plainView != keepPlain || game.lastWorld != home) bad += " the map that was open didn't come back;";
            { WorldInfo wi; wi.load(WorldsDir() + "/" + made); std::vector<WorldObject> ob; loadObjects(WorldsDir() + "/" + made + "/objects.txt", ob); if (ob.size() != 2 || wi.zones.size() != 1) bad += " its own map was changed;"; }
            char b[200]; snprintf(b, sizeof b, "title over a world: %.1f before the lantern, %.1f lit, loaded in %d frames", dark, lit, f); Log(b + (bad.empty() ? std::string(" - all right") : " - FAILED:" + bad)); if (!bad.empty()) titleProblem = "over a world:" + bad;
            settings = was; game.player.bodyModel = bodyWas; game.titleWorld = wantWas;
        }
        if (titleProblem.empty() && world && !playMode && !titleOn) { const std::string bad = HgDeployTest(n); if (!bad.empty()) titleProblem = "deploying from the hangar:" + bad; }
        // ---- the checks
        std::vector<std::string> fails; std::ofstream rep(shotDir + "/report.txt");
        if (fogMissing) fails.push_back("the hill fog near the camera is missing");
        if (!titleProblem.empty()) fails.push_back("title screen: " + titleProblem);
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
            else if (p.loose) {
                if (lum > 235) fails.push_back(p.name + ": blown out (" + std::to_string((int)lum) + ")");
                if (p.name == "title_screen" && lum < 18) fails.push_back(p.name + ": too dark (" + std::to_string((int)lum) + ") - the fog and its light didn't draw (about 30 expected)");
            }
            else {
                if (lum < (p.night ? 3 : 25)) fails.push_back(p.name + ": too dark (" + std::to_string((int)lum) + ")");
                if (lum > 235) fails.push_back(p.name + ": blown out (" + std::to_string((int)lum) + ")");
                if (!p.night && p.name != "rain_fog" && sat < 0.06) fails.push_back(p.name + ": no colour - everything grey (" + std::to_string(sat).substr(0, 5) + ")");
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
        settings = Settings{}; settings.reflectWater = false; settings.renderDistance = 7; settings.verticalDistance = 3; settings.blockPreview = false; cloudTime = 37;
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
            {   // fog in the hills: from the valley, without and with it, a wet grey morning (the developer's own photographs from the train), and standing in it
                TerrainSettings t = terrainPreset("Overgrown"); t.seed = 12; t.base = 0; t.hills = 5; t.mountains = 80; t.mountainSize = 190; t.mountainShare = 0.6f; t.caves = 0; t.liquidLevel = -60;
                CreateGeneratedWorld("Gen hills", t); Capture(false); const TerrainGen tg(t, reg); V3 best{ 0.5, 6, 0.5 }; double yawB = 0, most = -1e9;
                for (int gz = -192; gz <= 192; gz += 24) for (int gx = -192; gx <= 192; gx += 24) { const double h0 = tg.groundHeight(gx, gz); if (h0 > 10) continue; for (int k = 0; k < 12; k++) { const double yw = k * 0.5235987755982988; double near_ = -1e9, far_ = -1e9; for (double d = 10; d <= 220; d += 10) { const double h = tg.groundHeight((int)(gx + std::sin(yw) * d), (int)(gz + std::cos(yw) * d)); if (d < 70) near_ = std::max(near_, h); else far_ = std::max(far_, h); } const double sc = std::min(far_, 70.0) - std::max(0.0, near_ - h0 - 3) * 4 - h0; if (sc > most) { most = sc; best = { gx + 0.5, h0 + 5, gz + 0.5 }; yawB = yw; } } }
                yawB = 3.1; best = { 96.5 - std::sin(yawB) * 60, 0, -47.5 - std::cos(yawB) * 60 }; best.y = tg.groundHeight((int)best.x, (int)best.z) + 5;   // (a wide view of the ridge)
                player.flying = true; player.vel = { 0, 0, 0 }; const HillFog keepH = info.hillFog; const float keepT = settings.timeOfDay;
                for (int k = 0; k < 4; k++) {
                    settings.timeOfDay = k == 2 ? 7.6f : 11.f; weather.set(findWeather(k == 2 ? "clear" : "overcast") >= 0 ? findWeather(k == 2 ? "clear" : "overcast") : 1, true); weather.autoChange = false; info.hillFog = HillFog{}; info.hillFog.low = 14; info.hillFog.high = 52; info.hillFog.amount = k ? 0.65f : 0.f;
                    player.feet = best; player.yaw = yawB; player.pitch = 0.12; if (k == 3) { player.yaw = 2.2; info.hillFog.cover = 0.7f; info.hillFog.amount = 0.8f; player.feet = best + V3{ 0, 14, 0 }; }
                    envState.update(0, player.eye(), info.environment, info.zones, true); waitLoaded(); static const char* nm[] = { "hillfog_off", "hillfog_valley", "hillfog_morning", "hillfog_inside" }; shot(80, nm[k]);
                }
                Log("hill fog: seen from " + std::to_string(best.x) + " " + std::to_string(best.y) + " " + std::to_string(best.z) + ", the hills " + std::to_string(most) + " higher"); info.hillFog = keepH; settings.timeOfDay = keepT;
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
                viewerModel = "Lamp post"; viewerLook = -1; viewerSkinModel.clear(); viewerOpen = true; viewerFit = true; viewerClip = -1; viewerYaw = 0.6f; viewerPitch = 0.3f; sel = Sel::Model; selModel = "Lamp post"; assetKind = 3; assetCat.clear(); placing.clear(); toastT = 0;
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
                    play.health = game.player.maxHealth; toastT = 0;
                    frames(3, "doors_play");
                    StopPlay();
                }
                // your second door (parts inside moving parts): in the viewer mid-way, then in the world with the field on its parts and as sheets in front
                if (ImportModelFile(ExeDir() + "assets/examples/DOOR_02.fbx")) {
                    viewerModel = "DOOR_02"; viewerLook = -1; viewerSkinModel.clear(); viewerOpen = true; viewerFit = true; viewerYaw = -0.6f; viewerPitch = 0.25f; viewerClip = meshModels["DOOR_02"].findClip("open"); viewerLoop = false;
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
                    { PlayerRules keep = game.player; game.player.height = 1.2f; game.player.width = 0.5f; game.player.eyeHeight = 1.05f; viewerClip = -1;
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
            {   // a texture's material, next to the texture list
                BlockId mb = reg.find("metal"); matTex = mb ? reg.get(mb).faces[0] : std::string("stone");
                inventory = true; selectTexturesTab = true; frames(2, "textures_material"); selectTexturesTab = false; frames(1, "textures_material_settled");
                Log("material of " + matTex + ": metal " + std::to_string(materials.of(matTex).metal) + ", shiny " + std::to_string(materials.of(matTex).shine));
                inventory = false; matTex.clear();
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
        PadPoll((float)dt);   // (the controller: its buttons and sticks, and the menus moved by it)
        if (audioOk) { UpdateAudio(); UpdateMusic(dt); UpdateRoom(dt); }
        CpuMark("resizing, textures");
        ApplyFullscreen();
        if (resized) OnResize();
        if (pending) { auto f = std::move(pending); pending = nullptr; f(); }
        bool ev = EditorView();
        dsFrame = false;   // (the DS render mode's bottom screen was one of the old screens: it comes back with the new ones)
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
        uiClock += dt;
        fpsAcc += dt; fpsN++; if (fpsAcc > 0.5) { fps = fpsN / fpsAcc; fpsAcc = 0; fpsN = 0; }
        PollTextures(dt);
        if (screen == Screen::Game) {
            CpuMark("game: replay's keys");
            if (bench.replay && bench.on) ReplayStep(dt);   // (a replay: this moment's keys and presses, before the game sees them)
            CpuMark("game: player, objects");
            UpdateGame(dt);
            RecordFrame(dt);   // (recording a replay: this frame)
            if (bench.loading) { if (bench.replay) ReplayPlace(); else BenchPlace();
                if (!loadingOn) { bench.loading = false; bench.on = true; bench.t = 0; playClock = 0;
                    Toast(bench.replay ? "Replay benchmark: " + bench.replayName + " - hands off ..." : bench.cost ? "Cost check: each effect off in turn, hands off ..." : "Benchmark: 30 seconds, hands off ..."); } }   // (loaded: now the flight / the replay)
            else if (bench.on && bench.driver) DriverTestStep(dt);
            else if (bench.on && bench.cost) CostStep();   // (the cost check: standing still, one effect off after the other)
            else if (bench.on && !bench.replay) { bench.t += dt; BenchPlace(); if (bench.t >= BENCH_LEN) FinishBench(); }   // (the benchmark's flight: the camera where it should be now)
            CookBakeStep();
            CpuMark("far copies"); UpdateLod(); }

        CpuMark("building menus, HUD, editor");
        ImGui::GetStyle().FontScaleMain = settings.uiScale;
        titleOld.clear();   // (the last frame has been drawn: the closed title's textures can go)
        HgFontStep(); GameFontStep();   // (the game's font, the first time a game screen shows: ImGui takes fonts between frames)
        ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame();
        if (ImVec2& ds = ImGui::GetIO().DisplaySize; asleep || ds.x < 32 || ds.y < 32) ds = ImVec2((float)cw, (float)ch);   // (minimised: the window has no size - the panels keep theirs instead of being squashed to nothing)
        InputWatch(); ImGui::NewFrame();
        if (emissionDirty && !ImGui::IsAnyItemActive()) { emissionDirty = false; ChangeBlocks([] {}); }   // an emission map or its light changed: textures, block light and models again
        ev = EditorView();
        if (titleOn) TitleFrame((float)dt);   // (the title screen: nothing else - Options can open over it)
        else if (screen == Screen::Title) ProjectManager();
        else if (ev) {
            EditorUI();
            if (showF3) DrawF3();
            if (shapeMenu) ShapeMenu();
            if (brushMenu) BrushMenu();
            ModelViewer();
            PlayerEditor(); ScreensEditor(); ItemsWindow(); QuestsWindow(); SpellsWindow(); SkillTreesWindow(); MapEditorWindow(); NpcsWindow(); EnemiesWindow(); LogWindow(); MechWindow();
            GeneratorWindow(); AudioEditor(); CookWindow(); BuildWindow(); BenchWindow(); DrawVrEyes();
        } else {
            DrawHud(ImGui::GetForegroundDrawList()); ZoneCover(ImGui::GetForegroundDrawList());
            if (showF3) DrawF3();
            PauseMenu();            // (paused another way than by its keys: the game menu opens)
            ShrineFrame(ImGui::GetForegroundDrawList(), (float)dt);   // (kneeling at a shrine: where to go)
            GameMenu((float)dt);    // (Tab or Esc in play: the game menu)
        }
        if (!menuOn) OptionsFrame((float)dt);   // (the game's Options menu over the title screen; in play it is part of the game menu)
        if (showSettings) SettingsWindow();
        Popups(); PopupsWatch();
        ScreenSoundsWatch();
        HgDoorsPlay((float)dt); TitleBlackFade((float)dt); DriverTestDraw(ImGui::GetForegroundDrawList());
        ImGui::Render();
        GpuBegin();   // (each mark: the graphics card's time and the processor's)

        const float bg[4] = { 0.10f, 0.11f, 0.13f, 1 };
        if (screen == Screen::Game && rw > 0 && VrBench() && !bench.loading) {   // the VR benchmark: each eye drawn whole, one after the other (as a simple VR renderer would)
            VrTargets();
            for (int e = 0; e < 2; e++) { vrEye = e; RenderWorld(vrRTV[e].Get()); }
            vrEye = -1;
        }
        else if (screen == Screen::Game && rw > 0 && (!titleOn || titleWorldOn)) RenderWorld(ev || dsFrame ? sceneRTV.Get() : backRTV.Get());   // (the title's fog covers it all: no world behind it, unless the title has one)
        if (ev) { RenderViewer(); RenderMechPicture(); }
        RenderMenuHero((float)dt);   // (the hero in the Inventory tab)
        ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr);
        if (screen != Screen::Game || ev || (titleOn && !titleWorldOn)) ctx->ClearRenderTargetView(backRTV.Get(), bg);
        else if (dsFrame) { const float black[4] = { 0, 0, 0, 1 }; ctx->ClearRenderTargetView(backRTV.Get(), black); }
        if (titleOn && hg.on) HgRender();   // (the hangar behind the mech game's menu)
        D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v);
        GpuMark("editor and interface");
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        GpuEnd();
    }

void App::Frame(double dt) {
        const auto began = std::chrono::steady_clock::now(); frameMarks.clear(); CpuMark("sound and music");
        FrameBody(dt); StateWatch(); if (drv.shot) { drv.shot = false; SaveShot(ExeDir() + "logs/driver_test_" + std::to_string(drv.variant) + ".png"); }
        CpuMark("waiting for the screen (VSync) or the card");
        const HRESULT shown = swap->Present(settings.vsync ? 1 : 0, (!settings.vsync && tearing) ? DXGI_PRESENT_ALLOW_TEARING : 0);
        PresentWatch(shown); CoverWatch(); HearWatch();
        if (FAILED(shown) && !presentBad) { presentBad = true; char t[160]; snprintf(t, sizeof t, "the graphics card stopped answering (0x%08X, reason 0x%08X)", (unsigned)shown, (unsigned)dev->GetDeviceRemovedReason()); HangNote(t); LogE(t); }
        CpuMark("letting go of old pictures"); retired.clear();
        CpuMark("frame cap (waiting on purpose)"); FrameCap(); ShareCard();
        CpuEnd(); NoteFrame(); BenchNote(); frameMarks.push_back({ nullptr, std::chrono::steady_clock::now() }); FrameLog(began); g_where = "window messages";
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
        if (cost && !vr) { bench.start = player.feet; bench.yaw0 = player.yaw; } else {   // (a cost check: where he stands and looks, so by the water it is the water that is measured)
        bench.start = info.hasSpawn ? info.spawn + V3{ 0, 0.5, 0 } : player.feet; bench.yaw0 = info.hasSpawn ? info.spawnYaw : player.yaw;
        }
        Capture(false); BenchPlace();   // (at the start of the flight: everything around it loaded first, the same way every run)
        BeginLoading();
    }

void App::BenchPlace() {   // where the camera is now on the flight
        double t = bench.t, PI = 3.14159265358979; V3 f{ std::sin(bench.yaw0), 0, std::cos(bench.yaw0) };
        V3 pos = bench.start; double yaw = bench.yaw0, pitch = bench.cost && !bench.vr && !bench.driver ? bench.keepPitch : -0.08;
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

void App::ShareCard() {   // other programs first on the graphics card, or everyone alike (a benchmark measures the card, so: alike)
        const int want = settings.shareCard && !bench.on && !bench.loading && !perfCheck; if (want == cardShared || !dev) return; cardShared = want;
        ComPtr<IDXGIDevice> dx; HRESULT a = E_FAIL; if (SUCCEEDED(dev.As(&dx))) a = dx->SetGPUThreadPriority(want ? -5 : 0);
        long b = -1; if (HMODULE g = GetModuleHandleW(L"gdi32.dll")) { using Fn = long(WINAPI*)(HANDLE, int); if (auto f = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(g, "D3DKMTSetProcessSchedulingPriorityClass")))) b = f(GetCurrentProcess(), want ? 1 : 2); }   // (1 below normal, 2 normal)
        LogI(std::string("The graphics card: ") + (want ? "other programs go first" : "shared alike") + (SUCCEEDED(a) ? "" : " (Windows said no to the first way)") + (b == 0 ? "" : " (Windows said no to the second way)"));
    }
bool App::EditorRests() const {   // the editor lies open and nobody touches anything
        if (!settings.shareCard || playMode || screen != Screen::Game || !shotDir.empty() || bench.on || bench.loading || perfCheck || viewerOpen || scene.on || previewPlatforms || uiClock - restAt < 3) return false;
        LASTINPUTINFO li{ sizeof li, 0 }; return GetLastInputInfo(&li) && GetTickCount() - li.dwTime > 3000;
    }
void App::FrameCap() {
        if (length(player.feet - restCam) > 1e-4) { restCam = player.feet; restAt = uiClock; }   // (flying with a controller)
        int cap = settings.maxFps; if (EditorRests()) cap = cap > 0 ? std::min(cap, 30) : 30; auto now = std::chrono::steady_clock::now();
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
            { "Depth of field", [](Settings& s) { if (s.focusBlur <= 0) return false; s.focusBlur = 0; return true; } },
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
        snprintf(b, sizeof b, "Cost check%s: standing at %.0f %.0f %.0f, each effect turned off in turn\neverything on: graphics card %.2f ms, processor %.2f ms a frame (start %.2f, end %.2f: the drift)\n\n",
                 bench.vr ? " (VR)" : "", bench.start.x, bench.start.y, bench.start.z, g0, c0, bench.costRes.front().second.first, bench.costRes.back().second.first); res += b;
        res += "  saves (graphics card)   processor   turned off\n";
        for (auto& e : v) { snprintf(b, sizeof b, "  %6.2f ms  %4.0f%%        %6.2f ms   %s\n", std::get<0>(e), g0 > 0 ? std::get<0>(e) / g0 * 100 : 0.0, std::get<1>(e), std::get<2>(e).c_str()); res += b; }
        snprintf(b, sizeof b, "\n(differences under ~0.05 ms are measuring noise)\ndrawn at %d x %d%s", bench.vr ? VrW() : BENCH_RES[benchRes][0], bench.vr ? VrH() : BENCH_RES[benchRes][1], bench.vr ? " per eye (both eyes)" : ""); res += b;
        bench.result = res; bench.show = true;
        if (!projectDir.empty()) {
            std::time_t now = std::time(nullptr); char tb[64]; std::strftime(tb, sizeof tb, "%Y-%m-%d %H:%M", std::localtime(&now));
            std::ofstream f(fs::u8path(projectDir + "/benchmarks.txt"), std::ios::app); f << "==== " << tb << "  " << CurrentWorld() << "  (cost check)\n" << res << "\n\n";
        }
    }
