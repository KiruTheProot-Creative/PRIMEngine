// app_build.cpp : part of App (app.h)
#include "app.h"

std::string App::U8(const std::wstring& w) {
        if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr); if (n <= 1) return "";
        std::string s((size_t)n - 1, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr); return s;
    }

bool App::DetectBuiltGame() {
        fs::path exe(SelfExeW()); std::error_code ec; std::vector<fs::path> cands{ exe.parent_path() / (exe.stem().wstring() + L".pak") };
        for (auto& e : fs::directory_iterator(exe.parent_path(), ec)) if (Lower(e.path().extension().u8string()) == ".pak" && e.path() != cands[0]) cands.push_back(e.path());
        cands.push_back(exe);
        for (const fs::path& c : cands) {
            if (!fs::is_regular_file(c, ec)) continue;
            auto pr = std::make_shared<PakReader>(); std::string err;
            if (!pr->open(c.u8string(), err) || !pr->find("engine/build.txt")) continue;
            gamePak = pr; gameOnly = true;
            std::string ansiName = c.filename().string();   // (the engine's own paths are built from ExeDir(): the same spelling)
            projectDir = ExeDir() + ansiName;   // (the pak itself stands in for the project's folder: nothing can be written into it by mistake)
            vfsMount(pr, projectDir, "project"); vfsMount(pr, ExeDir() + "shaders", "engine/shaders"); vfsMount(pr, ExeDir() + "assets", "engine/assets");
            vfsMount(pr, ExeDir() + "default_settings.txt", "engine/settings.txt");
            std::string man; pr->read("engine/build.txt", man); std::istringstream ms(man); std::string line;
            while (std::getline(ms, line)) if (line.rfind("name ", 0) == 0) builtName = line.substr(5);
            if (builtName.empty()) builtName = exe.stem().u8string();
            PWSTR sg = nullptr; std::wstring base;
            if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, KF_FLAG_CREATE, nullptr, &sg)) && sg) base = sg; if (sg) CoTaskMemFree(sg);
            if (base.empty()) { wchar_t b[MAX_PATH] = {}; GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH); base = b; }
            savedDir = U8(base) + "\\" + safeFileName(builtName, "Game"); fs::create_directories(fs::u8path(savedDir), ec);
            return true;
        }
        return false;
    }

void App::StartBuiltGame() {   // straight into the game: its splash / main menu (F6 in the editor), the editor locked away
        OpenProject(projectDir);
        SetWindowTextW(hwnd, Wide(builtName).c_str());
        std::string ico; if (gamePak->read("engine/icon.png", ico) && !ico.empty()) {
            for (int sz : { 256, 32, 16 }) if (HICON h = CreateIconFromResourceEx((PBYTE)ico.data(), (DWORD)ico.size(), TRUE, 0x00030000, sz, sz, LR_DEFAULTCOLOR))
                SendMessageW(hwnd, WM_SETICON, sz >= 32 ? ICON_BIG : ICON_SMALL, (LPARAM)h);
        }
        PlayFromMenu();
    }

std::string App::IconPng(const std::string& file) {   // the icon's picture: fitted into 256 x 256 (Windows shows it at any size from that)
        int w = 0, h = 0; std::vector<uint8_t> px; if (file.empty() || !readImage(file, w, h, px) || w <= 0 || h <= 0) return "";
        const int S = 256; std::vector<uint8_t> o((size_t)S * S * 4, 0); double k = std::min((double)S / w, (double)S / h); int ow = std::max(1, (int)(w * k)), oh = std::max(1, (int)(h * k)), x0 = (S - ow) / 2, y0 = (S - oh) / 2;
        for (int y = 0; y < oh; y++) for (int x = 0; x < ow; x++) {   // (a box filter: each new pixel the average of the old ones under it)
            int sx0 = (int)(x / k), sy0 = (int)(y / k), sx1 = std::max(sx0 + 1, std::min(w, (int)((x + 1) / k))), sy1 = std::max(sy0 + 1, std::min(h, (int)((y + 1) / k)));
            double acc[4] = { 0, 0, 0, 0 }; int n = 0;
            for (int sy = sy0; sy < sy1 && sy < h; sy++) for (int sx = sx0; sx < sx1 && sx < w; sx++) { const uint8_t* s = &px[((size_t)sy * w + sx) * 4]; for (int c = 0; c < 4; c++) acc[c] += s[c]; n++; }
            uint8_t* d = &o[((size_t)(y0 + y) * S + x0 + x) * 4]; for (int c = 0; c < 4; c++) d[c] = (uint8_t)(n ? acc[c] / n + 0.5 : 0);
        }
        std::vector<uint8_t> png = pngBytes(S, S, o); return std::string(png.begin(), png.end());
    }

bool App::SetExeIcon(const std::wstring& exe, const std::string& png) {   // the program's icon (what Explorer and the taskbar show): a 256 x 256 PNG icon
#pragma pack(push, 2)
        struct GrpEntry { BYTE w, h, colors, reserved; WORD planes, bits; DWORD bytes; WORD id; };
        struct GrpDir { WORD reserved, type, count; GrpEntry e; };
#pragma pack(pop)
        HANDLE u = BeginUpdateResourceW(exe.c_str(), FALSE); if (!u) return false;
        GrpDir g{ 0, 1, 1, { 0, 0, 0, 0, 1, 32, (DWORD)png.size(), 1 } };
        bool ok = UpdateResourceW(u, MAKEINTRESOURCEW(3), MAKEINTRESOURCEW(1), MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL), (void*)png.data(), (DWORD)png.size())
               && UpdateResourceW(u, MAKEINTRESOURCEW(14), MAKEINTRESOURCEW(1), MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL), &g, sizeof g);
        return EndUpdateResourceW(u, !ok) && ok;
    }

void App::StartBuild() {
        if (buildJob && !buildJob->finished) return;
        SaveWorld(); if (!gamePath.empty()) { game.save(gamePath); SaveHud(); }   // (what you see is what gets built)
        saveBuildConfig(projectDir + "/build.txt", buildCfg);
        auto job = std::make_shared<BuildJob>(); buildJob = job;
        BuildConfig cfg = buildCfg; std::string proj = projectDir, exeDir = ExeDir(), outDir = BuildOutDir(), icon = buildCfg.icon;
        if (!icon.empty() && !fs::u8path(icon).is_absolute()) icon = projectDir + "/" + icon;
        std::string iconPng = IconPng(icon), settingsText;
        if (cfg.mySettings) { std::string tmp = savedDir.empty() ? exeDir + "build_settings.tmp" : savedDir + "\\build_settings.tmp"; Settings s = settings; s.save(tmp); vfsRead(tmp, settingsText); std::error_code ec; fs::remove(fs::u8path(tmp), ec); }
        std::wstring self = SelfExeW();
        job->outDir = outDir;
        std::thread([job, cfg, proj, exeDir, outDir, iconPng, settingsText, self]() {
            auto t0 = std::chrono::steady_clock::now();
            auto fail = [&](const std::string& e) { std::lock_guard<std::mutex> lk(job->mx); job->err = e; job->finished = true; };
            auto say = [&](const std::string& m) { std::lock_guard<std::mutex> lk(job->mx); job->msg = m; };
            std::vector<std::string> files = gameFiles(proj, cfg);
            if (files.empty()) { fail("The project has no files to build"); return; }
            std::vector<std::pair<std::string, std::string>> eng;   // (pak name, file on disk): the engine's shaders and the menus' fonts
            std::error_code ec;
            for (const char* sub : { "shaders", "assets/fonts" }) for (auto& e : fs::directory_iterator(fs::u8path(exeDir + sub), ec)) if (e.is_regular_file(ec)) eng.push_back({ std::string("engine/") + sub + "/" + e.path().filename().u8string(), e.path().u8string() });
            job->total = (int)(files.size() + eng.size() + 2);
            PakWriter w;
            for (const std::string& f : files) {
                say("Packing " + f); std::string d;
                if (!vfsRead(proj + "/" + f, d)) { fail("Could not read " + f); return; }
                w.add("project/" + f, d, compressWorthIt(f)); job->done++;
            }
            for (auto& e : eng) { std::string d; if (vfsRead(e.second, d)) w.add(e.first, d); job->done++; }
            if (!settingsText.empty()) w.add("engine/settings.txt", settingsText);
            if (!iconPng.empty()) w.add("engine/icon.png", iconPng, false);
            { char tb[64]; std::time_t now = std::time(nullptr); std::strftime(tb, sizeof tb, "%Y-%m-%d %H:%M", std::localtime(&now));
              w.add("engine/build.txt", "name " + cfg.name + "\nexe " + cfg.exe + "\nbuilt " + tb + "\n"); }
            say("Writing the game"); fs::create_directories(fs::u8path(outDir), ec);
            std::string exeName = safeFileName(cfg.exe, "Game"), pakName = safeFileName(cfg.pak.empty() ? cfg.exe : cfg.pak, "Game");
            fs::path outExe = fs::u8path(outDir) / fs::u8path(exeName + ".exe"), outPak = fs::u8path(outDir) / fs::u8path(pakName + ".pak");
            if (!CopyFileW(self.c_str(), outExe.wstring().c_str(), FALSE)) { fail("Could not write " + outExe.u8string() + " (is the game still running?)"); return; }
            if (!iconPng.empty()) SetExeIcon(outExe.wstring(), iconPng);
            std::string pak = w.bytes(cfg.scramble); job->done++;
            if (cfg.oneFile) {   // glued onto the program: the tail says where the pak starts
                uint64_t at = (uint64_t)fs::file_size(outExe, ec); for (int i = 0; i < 8; i++) pak[pak.size() - 16 + i] = (char)(at >> (i * 8));
                std::ofstream o(outExe, std::ios::binary | std::ios::app); o.write(pak.data(), (std::streamsize)pak.size()); if (!o) { fail("Could not write all of " + outExe.u8string() + " (is the disk full?)"); return; }
                fs::remove(outPak, ec);   // (an old separate pak would be found first)
            } else {
                std::ofstream o(outPak, std::ios::binary | std::ios::trunc); o.write(pak.data(), (std::streamsize)pak.size()); if (!o) { fail("Could not write " + outPak.u8string() + " (is the disk full?)"); return; }
            }
            for (auto& e : fs::directory_iterator(fs::u8path(outDir), ec)) if (Lower(e.path().extension().u8string()) == ".pak" && e.path() != outPak) fs::remove(e.path(), ec);   // (old paks under other names)
            {   // the menus' fonts come with their licence (SIL Open Font License: it has to go along with them)
                fs::path lic = fs::u8path(outDir) / "licenses"; fs::create_directories(lic, ec);
                for (auto& e : fs::directory_iterator(fs::u8path(exeDir + "assets/fonts"), ec)) if (Lower(e.path().extension().u8string()) == ".txt") fs::copy_file(e.path(), lic / e.path().filename(), fs::copy_options::overwrite_existing, ec);
            }
            job->done = job->total.load();
            std::lock_guard<std::mutex> lk(job->mx);
            job->outExe = outExe.u8string(); job->bytes = (uint64_t)fs::file_size(outExe, ec) + (cfg.oneFile ? 0 : (uint64_t)fs::file_size(outPak, ec));
            job->secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); job->msg = "Built"; job->finished = true;
        }).detach();
    }

void App::BuildWindow() {
        if (!buildOpen) return;
        if (buildCfgFor != projectDir) {   // this project's build settings (first time: named after the game)
            buildCfgFor = projectDir; buildCfg = BuildConfig{};
            if (!loadBuildConfig(projectDir + "/build.txt", buildCfg) || buildCfg.name.empty()) { buildCfg.name = game.name.empty() ? "My Game" : game.name; buildCfg.exe = safeFileName(buildCfg.name, "Game"); buildCfg.pak = buildCfg.exe; }
        }
        float ui = settings.uiScale; ImGui::SetNextWindowSize(ImVec2(560 * ui, 640 * ui), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Build the game", &buildOpen)) { ImGui::End(); return; }
        bool busy = buildJob && !buildJob->finished;
        ImGui::BeginDisabled(busy);
        ImGui::SeparatorText("Names");
        Prop("Game's name"); ImGui::SetNextItemWidth(-1); ImGui::InputText("##bn", &buildCfg.name);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Its window's title, and its folder in Saved Games (where the players' saves and options go).");
        Prop("Program"); ImGui::SetNextItemWidth(-60 * ui); ImGui::InputText("##be", &buildCfg.exe); ImGui::SameLine(); ImGui::TextDisabled(".exe");
        ImGui::BeginDisabled(buildCfg.oneFile); Prop("Data file"); ImGui::SetNextItemWidth(-60 * ui); ImGui::InputText("##bp", &buildCfg.pak); ImGui::SameLine(); ImGui::TextDisabled(".pak"); ImGui::EndDisabled();
        Prop("Icon"); ImGui::SetNextItemWidth(-90 * ui); ImGui::InputTextWithHint("##bi", "(none)", &buildCfg.icon); ImGui::SameLine();
        if (ImGui::Button("Pick...##bi")) {
            std::vector<char> buf(1 << 12, 0); OPENFILENAMEA o{}; o.lStructSize = sizeof o; o.hwndOwner = hwnd; o.lpstrFile = buf.data(); o.nMaxFile = (DWORD)buf.size();
            o.lpstrFilter = "Pictures\0*.png;*.jpg;*.jpeg\0"; o.lpstrTitle = "The game's icon"; o.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameA(&o)) { std::string p = buf.data(); std::string pd = vfsNorm(projectDir) + "/", pn = vfsNorm(p); buildCfg.icon = Lower(pn).rfind(Lower(pd), 0) == 0 ? pn.substr(pd.size()) : p; }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A square picture works best (it is fitted into 256 x 256).");
        ImGui::SeparatorText("Where");
        Prop("Folder"); ImGui::SetNextItemWidth(-90 * ui); ImGui::InputTextWithHint("##bo", BuildOutDir().c_str(), &buildCfg.outDir); ImGui::SameLine();
        if (ImGui::Button("Open##bo")) { std::error_code ec; fs::create_directories(fs::u8path(BuildOutDir()), ec); ShellExecuteW(nullptr, L"open", Wide(BuildOutDir()).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
        ImGui::SeparatorText("How");
        ImGui::Checkbox("One file (the data inside the .exe)", &buildCfg.oneFile);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: the program and a .pak next to it (smaller updates, and virus scanners trust a small program more).\nOn: one .exe to hand out.");
        ImGui::Checkbox("Scramble the data", &buildCfg.scramble);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The .pak can't simply be opened to take your models and sounds out.\n(Not real protection - it keeps casual copying away.)");
        ImGui::Checkbox("Start with my graphics settings", &buildCfg.mySettings);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The game's first start uses your settings (players change them in its options).\nOff: the engine's own defaults.");
        ImGui::SeparatorText("Worlds in it");
        for (const std::string& w : worldList) { bool in = !buildCfg.skipWorlds.count(w); if (ImGui::Checkbox((w + (w == game.startWorld ? "   (the game starts here)" : "") + "##bw").c_str(), &in)) { if (in) buildCfg.skipWorlds.erase(w); else buildCfg.skipWorlds.insert(w); } }
        ImGui::EndDisabled();
        ImGui::Spacing();
        if (busy) {
            int d = buildJob->done, tt = std::max(1, buildJob->total.load()); std::string m; { std::lock_guard<std::mutex> lk(buildJob->mx); m = buildJob->msg; }
            ImGui::ProgressBar((float)d / tt, ImVec2(-1, 0)); ImGui::TextDisabled("%s", m.c_str());
        } else {
            if (ImGui::Button("Build", ImVec2(-1, 36 * ui))) StartBuild();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Saves your world, then packs the game: the worlds, models, sounds, screens, HUD and rules (not your saves, the trash or backups).");
            if (buildJob && buildJob->finished) {
                std::lock_guard<std::mutex> lk(buildJob->mx);
                if (!buildJob->err.empty()) ImGui::TextColored(ImVec4(1, 0.45f, 0.4f, 1), "Not built: %s", buildJob->err.c_str());
                else {
                    ImGui::TextColored(ImVec4(0.5f, 1, 0.6f, 1), "Built in %.1f s: %.1f MB", buildJob->secs, buildJob->bytes / 1048576.0); ImGui::TextWrapped("%s", buildJob->outExe.c_str());
                    if (ImGui::Button("Run it")) { std::wstring e = Wide(buildJob->outExe), d = Wide(buildJob->outDir); ShellExecuteW(nullptr, L"open", e.c_str(), nullptr, d.c_str(), SW_SHOWNORMAL); }
                    ImGui::SameLine(); if (ImGui::Button("Show the folder")) ShellExecuteW(nullptr, L"open", Wide(buildJob->outDir).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                }
            }
        }
        ImGui::End();
    }

void App::CookWindow() {
        if (!cookOpenW || !world) return;
        float ui = settings.uiScale;
        ImGui::SetNextWindowSize(ImVec2(1100 * ui, 760 * ui), ImGuiCond_FirstUseEver);
        if (focusCook) { ImGui::SetNextWindowFocus(); focusCook = false; }
        if (!ImGui::Begin("Cook", &cookOpenW)) { ImGui::End(); return; }
        if (cookMapDirty) BuildCookMap();
        float side = std::min(ImGui::GetContentRegionAvail().y, ImGui::GetContentRegionAvail().x - 330 * ui); side = std::max(side, 200.f);
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##cookmap", ImVec2(side, side));   // (a button, so dragging picks chunks instead of moving the window)
        bool mapHover = ImGui::IsItemHovered(), mapHeld = ImGui::IsItemActive();
        float bpx = side / COOKMAP;   // pixels per block
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (cookSRV) dl->AddImage((ImTextureID)(intptr_t)cookSRV.Get(), p0, ImVec2(p0.x + side, p0.y + side));
        auto toScr = [&](double wx, double wz) { return ImVec2(p0.x + (float)(wx - cookMapX0) * bpx, p0.y + (float)(wz - cookMapZ0) * bpx); };
        {   // chunk grid (faint), the camera, the selection
            for (int k = 0; k <= COOKMAP; k += CS) { float o = k * bpx; dl->AddLine(ImVec2(p0.x + o, p0.y), ImVec2(p0.x + o, p0.y + side), IM_COL32(255, 255, 255, 14)); dl->AddLine(ImVec2(p0.x, p0.y + o), ImVec2(p0.x + side, p0.y + o), IM_COL32(255, 255, 255, 14)); }
            ImVec2 c = toScr(camPos.x, camPos.z); dl->AddCircleFilled(c, 4 * ui, IM_COL32(255, 220, 80, 255));
            if (cookSel[2] >= cookSel[0]) dl->AddRect(toScr(cookSel[0] * CS, cookSel[1] * CS), toScr((cookSel[2] + 1) * CS, (cookSel[3] + 1) * CS), IM_COL32(108, 240, 255, 255), 0, 2 * ui, 0);
            if (cookHave) for (const CookRoom& r : cookRes.rooms) if (!r.outside && !r.pocket()) {   // each room's outline
                uint32_t rc = RoomColor(r.id, false); dl->AddRect(toScr(r.lo.x, r.lo.z), toScr(r.hi.x + 1, r.hi.z + 1), IM_COL32((rc >> 16) & 255, (rc >> 8) & 255, rc & 255, 200), 0, 1.5f * ui, 0);
            }
        }
        if (mapHover || mapHeld) {   // drag: pick chunk columns
            ImVec2 m = ImGui::GetMousePos(); int wx = cookMapX0 + (int)((m.x - p0.x) / bpx), wz = cookMapZ0 + (int)((m.y - p0.y) / bpx);
            int cx = floorDiv(wx, CS), cz = floorDiv(wz, CS);
            if (mapHover && ImGui::IsMouseClicked(0)) { cookDragging = true; cookDrag[0] = cx; cookDrag[1] = cz; }
            cx = std::clamp(cx, floorDiv(cookMapX0, CS), floorDiv(cookMapX0 + COOKMAP - 1, CS)); cz = std::clamp(cz, floorDiv(cookMapZ0, CS), floorDiv(cookMapZ0 + COOKMAP - 1, CS));
            if (cookDragging) { cookSel[0] = std::min(cookDrag[0], cx); cookSel[1] = std::min(cookDrag[1], cz); cookSel[2] = std::max(cookDrag[0], cx); cookSel[3] = std::max(cookDrag[1], cz); }
            int rid = cookHave ? cookRes.roomAt(wx, cookLayer, wz) : 0;
            ImGui::SetTooltip("Block %d, %d  (chunk %d, %d)%s", wx, wz, cx, cz, rid ? (cookRes.rooms[rid - 1].outside ? "\noutside" : ("\nroom " + std::to_string(rid) + (cookRes.rooms[rid - 1].zone.empty() ? "" : " (zone " + cookRes.rooms[rid - 1].zone + ")")).c_str()) : "");
        }
        if (!ImGui::IsMouseDown(0)) cookDragging = false;
        ImGui::SameLine();
        ImGui::BeginChild("##cookside", ImVec2(0, 0));
        ImGui::TextWrapped("Drag on the map to pick the chunks to cook (whole columns: every height in the range below, so rooms underground come along).");
        if (ImGui::Button("Centre on me")) { cookMapX0 = (int)std::floor(camPos.x) - COOKMAP / 2; cookMapZ0 = (int)std::floor(camPos.z) - COOKMAP / 2; cookMapDirty = true; }
        ImGui::SameLine(); if (ImGui::Button("Refresh map")) cookMapDirty = true;
        ImGui::SameLine(); if (ImGui::Button("Clear")) { cookSel[2] = cookSel[0] - 1; }
        if (cookSel[2] >= cookSel[0]) { int w = cookSel[2] - cookSel[0] + 1, h = cookSel[3] - cookSel[1] + 1; ImGui::Text("Picked: %d x %d chunk columns (%d x %d blocks)", w, h, w * CS, h * CS); }
        ImGui::SeparatorText("Heights");
        { int v[2] = { cookY0, cookY1 }; ImGui::SetNextItemWidth(-1); if (ImGui::DragInt2("##cky", v, 1, -256, 512, "%d")) { cookY0 = std::min(v[0], v[1] - 1); cookY1 = std::max(v[1], cookY0 + 1); cookMapDirty = true; } }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("From the lowest to the highest block that gets cooked. The top should be above everything (the sky).");
        if (ImGui::Button("Around me (-64 .. +96)")) { cookY0 = (int)std::floor(camPos.y) - 64; cookY1 = (int)std::floor(camPos.y) + 96; cookMapDirty = true; }
        ImGui::SeparatorText("View");
        if (ImGui::Checkbox("One height (see inside)", &cookLayerView)) cookMapDirty = true;
        if (cookLayerView) { ImGui::SetNextItemWidth(-1); if (ImGui::SliderInt("##ckl", &cookLayer, cookY0, cookY1 - 1, "height %d")) cookMapDirty = true;
            if (ImGui::Button("My height")) { cookLayer = (int)std::floor(camPos.y) + 1; cookMapDirty = true; } }
        ImGui::SeparatorText("Cook");
        ImGui::BeginDisabled(cookBake.on);
        if (ImGui::Button("Test-cook", ImVec2(-1, 34 * ui))) TestCook();
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Cooks the picked chunks the way an export will: finds the outside, the rooms and the doors between them,\nbakes the lamp blocks' light, and takes a reflection picture in every room.");
        if (cookBake.on) {
            float k = cookProbes.empty() ? 1.f : (cookBake.i * 6 + cookBake.face) / (float)(cookProbes.size() * 6);
            char pb[96]; std::snprintf(pb, sizeof pb, "Room pictures: %d / %zu", std::min(cookBake.i + 1, (int)cookProbes.size()), cookProbes.size());
            ImGui::ProgressBar(k, ImVec2(-1, 0), pb);
            if (ImGui::Button("Stop taking pictures", ImVec2(-1, 0))) FinishProbeBake(false);
        }
        if (!cookMsg.empty()) ImGui::TextWrapped("%s", cookMsg.c_str());
        if (cookHave) {
            ImGui::Checkbox("Use the cooked world", &cookUse);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rooms you can't see through a door aren't drawn; far away, reflections come from the rooms' pictures\nand the lamps' light is baked. F3 shows what it skips.");
            ImGui::BeginDisabled(cookBake.on);
            if (ImGui::Button("Play cooked", ImVec2(-1, 30 * ui))) { cookUse = true; StartPlay(); }
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Play with the cooked world on (F3 to compare: turn \"Use the cooked world\" off and on)");
            ImGui::TextDisabled("Changed the blocks since? Test-cook again.");
        }
        if (cookHave) {
            ImGui::TextDisabled("Colours on the map (one height): each room its own, the outside dim blue.");
            if (ImGui::BeginTable("##ckrooms", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg, ImVec2(0, 260 * ui))) {
                ImGui::TableSetupColumn("Room"); ImGui::TableSetupColumn("Size"); ImGui::TableSetupColumn("Blocks of air"); ImGui::TableHeadersRow();
                for (const CookRoom& r : cookRes.rooms) if (!r.pocket()) {
                    ImGui::TableNextRow(); ImGui::TableNextColumn();
                    uint32_t rc = RoomColor(r.id, r.outside); ImGui::ColorButton(("##rc" + std::to_string(r.id)).c_str(), ImVec4(((rc >> 16) & 255) / 255.f, ((rc >> 8) & 255) / 255.f, (rc & 255) / 255.f, 1), ImGuiColorEditFlags_NoTooltip, ImVec2(12 * ui, 12 * ui)); ImGui::SameLine();
                    std::string nm = r.outside ? "Outside" : !r.zone.empty() ? r.zone : "Room " + std::to_string(r.id);
                    if (ImGui::Selectable(nm.c_str(), false, ImGuiSelectableFlags_SpanAllColumns)) { cookLayer = std::clamp((r.lo.y + r.hi.y) / 2, cookY0, cookY1 - 1); cookLayerView = true; cookMapDirty = true; }
                    ImGui::TableNextColumn(); ImGui::Text("%d x %d x %d", r.hi.x - r.lo.x + 1, r.hi.y - r.lo.y + 1, r.hi.z - r.lo.z + 1);
                    ImGui::TableNextColumn(); ImGui::Text("%d", r.cells);
                }
                ImGui::EndTable();
            }
        }
        ImGui::EndChild();
        ImGui::End();
    }

void App::PlanetsEditor() {
        if (!planetsEdOpen) return;
        float ui = settings.uiScale;
        ImGui::SetNextWindowSize(ImVec2(1100 * ui, 760 * ui), ImGuiCond_FirstUseEver);
        if (focusPlanetsEd) { ImGui::SetNextWindowFocus(); focusPlanetsEd = false; }
        if (!ImGui::Begin("Planets", &planetsEdOpen)) { ImGui::End(); return; }
        bool ch = false;
        auto unique = [&](std::string n) { std::string b = n; int k = 2; while (planets.find(n) >= 0) n = b + " " + std::to_string(k++); return n; };
        // the list
        ImGui::BeginChild("##pll", ImVec2(220 * ui, 0), ImGuiChildFlags_Borders);
        if (ImGui::Button("+ New planet")) ImGui::OpenPopup("plnew");
        if (ImGui::BeginPopup("plnew")) { for (const std::string& k : planetPresetNames()) if (ImGui::Selectable(k.c_str())) { Planet p = planetPreset(k); p.name = unique(k); p.seed = (uint32_t)(GetTickCount64() % 100000); planets.planets.push_back(p); planetSel = (int)planets.planets.size() - 1; ch = true; } ImGui::EndPopup(); }
        ImGui::Separator();
        for (int i = 0; i < (int)planets.planets.size(); i++) { ImGui::PushID(i); if (ImGui::Selectable(planets.planets[i].name.c_str(), i == planetSel)) planetSel = i; ImGui::PopID(); }
        if (planets.planets.empty()) ImGui::TextWrapped("No planets yet. A Space background without one shows the ready-made Earth-like planet.");
        ImGui::EndChild();
        ImGui::SameLine();
        if (planets.planets.empty()) { ImGui::End(); return; }
        planetSel = std::clamp(planetSel, 0, (int)planets.planets.size() - 1); Planet& pl = planets.planets[planetSel];
        // the preview
        ImGui::BeginGroup();
        float pw = 420 * ui;
        if (planetPreview.srv) ImGui::Image((ImTextureID)(intptr_t)planetPreview.srv.Get(), ImVec2(pw, pw)); else ImGui::Dummy(ImVec2(pw, pw));
        ImGui::SetNextItemWidth(pw * 0.5f); ImGui::SliderFloat("Spin (preview)", &planetPrevSpin, -60, 60, "%.0f deg/s");
        ImGui::SetNextItemWidth(pw * 0.5f); ImGui::SliderFloat("Sun (preview)", &planetPrevSun, -180, 180, "%.0f deg");
        ImGui::Spacing();
        { char nb[96]; std::snprintf(nb, sizeof nb, "%s", pl.name.c_str()); ImGui::SetNextItemWidth(pw * 0.6f);
          if (ImGui::InputText("Name", nb, sizeof nb, ImGuiInputTextFlags_EnterReturnsTrue) && nb[0] && planets.find(nb) < 0) {
              std::string old = pl.name; pl.name = nb; ch = true;
              for (mc::Screen& sc : screens.screens) if (sc.bg.planet == old) { sc.bg.planet = pl.name; SaveScreens(); }   // (screens follow the new name)
          } }
        if (ImGui::Button("Duplicate")) { Planet c = pl; c.name = unique(pl.name); planets.planets.push_back(c); planetSel = (int)planets.planets.size() - 1; ch = true; }
        ImGui::SameLine(); if (ImGui::Button("Delete")) { planets.planets.erase(planets.planets.begin() + planetSel); planetSel = std::max(0, planetSel - 1); planetsDirty = true; ImGui::EndGroup(); ImGui::End(); return; }
        ImGui::EndGroup();
        ImGui::SameLine();
        // the layers
        ImGui::BeginChild("##plp", ImVec2(0, 0), ImGuiChildFlags_Borders);
        auto onOff = [&](const char* id, bool& v) { ImGui::SameLine(ImGui::GetContentRegionAvail().x - 30 * ui + ImGui::GetCursorPosX()); ch |= ImGui::Checkbox(id, &v); };
        if (ImGui::CollapsingHeader("Ground", ImGuiTreeNodeFlags_DefaultOpen)) {
            int sd = (int)pl.seed; Prop("Seed"); ImGui::SetNextItemWidth(-90 * ui); if (ImGui::DragInt("##pls", &sd, 1, 0, 99999)) { pl.seed = (uint32_t)std::max(0, sd); ch = true; }
            ImGui::SameLine(); if (ImGui::Button("New world")) { pl.seed = (pl.seed * 1103515245u + 12345u) % 99991u; ch = true; }
            Prop("Continent size"); ch |= ImGui::SliderFloat("##plsc", &pl.landScale, 0.3f, 5, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Higher: more, smaller continents.");
            Prop("Roughness"); ch |= ImGui::SliderFloat("##plro", &pl.roughness, 0, 1, "%.2f");
            const char* px[] = { "Smooth", "Pixelated" }; int pm = pl.pixels > 0; Prop("Style"); if (ImGui::Combo("##plst", &pm, px, 2)) { pl.pixels = pm ? 96 : 0; ch = true; }
            if (pl.pixels > 0) { Prop("Pixels across"); ch |= ImGui::SliderInt("##plpx", &pl.pixels, 16, 512); }
        }
        if (ImGui::CollapsingHeader("Ocean", ImGuiTreeNodeFlags_DefaultOpen)) {
            Prop("Ocean"); ch |= ImGui::Checkbox("##ploc", &pl.ocean);
            if (pl.ocean) {
                Prop("Shallow water"); ch |= ColorU32("##plo1", pl.oceanColor); Prop("Deep water"); ch |= ColorU32("##plo2", pl.deepColor);
                Prop("Sea level"); ch |= ImGui::SliderFloat("##plsl", &pl.seaLevel, 0.02f, 0.98f, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("How much of the planet is water.");
                Prop("Shine"); ch |= ImGui::SliderFloat("##plsh", &pl.oceanShine, 0, 1, "%.2f");
            }
        }
        if (ImGui::CollapsingHeader("Terrain layers", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextDisabled("Low to high (above the sea). The last one reaches the peaks.");
            int drop = -1;
            for (int b = 0; b < (int)pl.bands.size(); b++) {
                ImGui::PushID(b); PlanetBand& bd = pl.bands[b];
                ch |= ColorU32("##plbc", bd.color); ImGui::SameLine(); ImGui::SetNextItemWidth(-60 * ui);
                if (ImGui::SliderFloat("##plbf", &bd.from, 0, 1, b == 0 ? "from the shore" : "from %.2f")) { ch = true; }
                ImGui::SameLine(); if (ImGui::SmallButton("x")) drop = b;
                ImGui::PopID();
            }
            if (drop >= 0) { pl.bands.erase(pl.bands.begin() + drop); ch = true; }
            if ((int)pl.bands.size() < PLANET_BANDS && ImGui::Button("+ Layer")) { PlanetBand nb; nb.from = pl.bands.empty() ? 0 : std::min(1.f, pl.bands.back().from + 0.15f); nb.color = pl.bands.empty() ? 0x6A9A4A : pl.bands.back().color; pl.bands.push_back(nb); ch = true; }
            if (ch) std::stable_sort(pl.bands.begin(), pl.bands.end(), [](const PlanetBand& a, const PlanetBand& b) { return a.from < b.from; });
        }
        if (ImGui::CollapsingHeader("Ice caps")) {
            Prop("Ice caps"); ch |= ImGui::Checkbox("##plic", &pl.ice);
            if (pl.ice) { Prop("Colour"); ch |= ColorU32("##plicc", pl.iceColor); Prop("Reach"); ch |= ImGui::SliderFloat("##plir", &pl.iceCaps, 0, 1, "%.2f"); }
        }
        if (ImGui::CollapsingHeader("Clouds", ImGuiTreeNodeFlags_DefaultOpen)) {
            Prop("Clouds"); ch |= ImGui::Checkbox("##plcl", &pl.clouds);
            if (pl.clouds) {
                Prop("Colour"); ch |= ColorU32("##plclc", pl.cloudColor);
                Prop("Cover"); ch |= ImGui::SliderFloat("##plcv", &pl.cloudCover, 0, 1, "%.2f");
                Prop("Puffy / soft"); ch |= ImGui::SliderFloat("##plcp", &pl.cloudPuff, 0, 1, "%.2f");
                Prop("Drift"); ch |= ImGui::SliderFloat("##plcs", &pl.cloudSpeed, -1, 2, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("How much faster (+) or slower (-) than the ground they go round.");
                Prop("Shadows"); ch |= ImGui::SliderFloat("##plcsh", &pl.cloudShadows, 0, 1, "%.2f");
            }
        }
        if (ImGui::CollapsingHeader("Atmosphere")) {
            Prop("Atmosphere"); ch |= ImGui::Checkbox("##plat", &pl.atmo);
            if (pl.atmo) { Prop("Colour"); ch |= ColorU32("##platc", pl.atmoColor); Prop("Thickness"); ch |= ImGui::SliderFloat("##platt", &pl.atmoThick, 0.01f, 0.4f, "%.2f"); Prop("Glow"); ch |= ImGui::SliderFloat("##platg", &pl.atmoGlow, 0, 3, "%.2f"); }
        }
        if (ImGui::CollapsingHeader("Night side")) {
            Prop("Lights on the dark side"); ch |= ImGui::Checkbox("##plni", &pl.night);
            if (pl.night) { Prop("Colour"); ch |= ColorU32("##plnc", pl.nightColor); Prop("Amount"); ch |= ImGui::SliderFloat("##plna", &pl.nightAmount, 0, 1, "%.2f"); Hint("Cities, lava, glowing forests: on land, where the sun doesn't shine."); }
        }
        if (ImGui::CollapsingHeader("Phazon corruption")) {
            Prop("Corrupted"); ch |= ImGui::Checkbox("##plco", &pl.corrupt);
            if (pl.corrupt) {
                Prop("Corruption colour"); ch |= ColorU32("##plcc", pl.corruptColor);
                Prop("How much"); ch |= ImGui::SliderFloat("##plca", &pl.corruptAmount, 0, 1, "%.2f");
                Prop("Vein glow"); ch |= ColorU32("##plvc", pl.veinColor);
                Prop("Veins"); ch |= ImGui::SliderFloat("##plvn", &pl.veins, 0, 1, "%.2f");
                Prop("Pulses a second"); ch |= ImGui::SliderFloat("##plvp", &pl.veinPulse, 0, 3, "%.2f");
                Hint("Dark patches streaked across the land and sea, glowing veins running through them (they pulse, and shine on the dark side too).");
                Prop("Impact point"); ch |= ImGui::SliderFloat("##plim", &pl.impact, 0, 1, pl.impact <= 0.001f ? "none (spread evenly)" : "reaches %.2f round");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("The Phazon came down in one place: a bright core, cracks radiating out and thinning as they spread,\nthe corruption fading away from it, pulses running outward. How far it reaches: part of the way round the globe.\nA title's dive can aim straight at it.");
                if (pl.impact > 0.001f) { Prop("Where (latitude, longitude)"); float ll[2] = { pl.impactLat, pl.impactLon }; if (ImGui::SliderFloat2("##plil", ll, -180, 180, "%.0f deg")) { pl.impactLat = std::clamp(ll[0], -89.f, 89.f); pl.impactLon = ll[1]; ch = true; } }
            }
            Prop("Tendrils"); ch |= ImGui::SliderFloat("##pltb", &pl.tendrils, 0, 1.5f, pl.tendrils <= 0 ? "none" : "%.2f bright");
            if (pl.tendrils > 0) {
                Prop("How many"); ch |= ImGui::SliderInt("##pltn", &pl.tendrilCount, 1, 16);
                Prop("How long"); ch |= ImGui::SliderFloat("##pltl", &pl.tendrilLength, 0.1f, 3, "%.2f radii");
                Prop("Waving"); ch |= ImGui::SliderFloat("##pltw", &pl.tendrilSpeed, 0, 3, "%.2f");
                Hint("Glowing tendrils (the vein colour) reaching out from behind the planet into space, waving slowly.");
            }
        }
        if (ImGui::CollapsingHeader("Rings and tilt")) {
            Prop("Rings"); ch |= ImGui::Checkbox("##plrg", &pl.rings);
            if (pl.rings) {
                Prop("Inner colour"); ch |= ColorU32("##plr1", pl.ringColor); Prop("Outer colour"); ch |= ColorU32("##plr2", pl.ringColor2);
                Prop("From / to"); { float v[2] = { pl.ringInner, pl.ringOuter }; if (ImGui::DragFloat2("##plrr", v, 0.01f, 1.05f, 4, "%.2f")) { pl.ringInner = v[0]; pl.ringOuter = std::max(v[0] + 0.05f, v[1]); ch = true; } }
            }
            Prop("Pole toward you"); ch |= ImGui::SliderFloat("##plrt", &pl.ringTilt, -60, 60, "%.0f deg"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Tips the north pole (and the rings) toward you, so the rings show as an oval.");
        }
        ImGui::EndChild();
        if (ch) planetsDirty = true;
        ImGui::End();
    }

void App::RenderScreenPicture(const mc::Screen& sc, ID3D11RenderTargetView* out, int W, int H, ImDrawList* ui, float fade, bool sceneReady) {
        InitCompositor(); if (!psComp || !cbComp) return;
        MakeCompRT(compBg, W, H); MakeCompRT(compBg2, W, H); MakeCompRT(compUi, W, H); MakeCompRT(compA, W, H); MakeCompRT(compB, W, H); MakeCompRT(compC, W, H);
        CompCB base{}; base.size[0] = (float)W; base.size[1] = (float)H; base.size[2] = 1.f / W; base.size[3] = 1.f / H;
        base.misc[0] = (float)std::fmod(uiClock, 1000.0); base.misc[1] = H / 1080.f;
        base.extra[0] = (float)screenT;   // (the timed nodes: seconds into this screen)
        float shk[2]; shakeOffset(sc, screenT, shk); float shakeUV[2] = { shk[0] * H / (float)W, shk[1] };   // (the shake: parts of the height)
        // the background
        const ScreenBg& bg = sc.bg; CompCB cb = base;
        int iw = 0, ih = 0; ID3D11ShaderResourceView* pic = nullptr;
        if (bg.kind == BgKind::Image) pic = PictureAt(bg.file, screenT * bg.speed, bg.loop, &iw, &ih);
        else if (bg.kind == BgKind::Video) pic = VideoAt(bg.file, screenT * bg.speed, bg.loop, &iw, &ih);
        if (pic) { FitRect(iw, ih, W, H, bg.fit, cb.rect); CompPass(compBg.rtv.Get(), W, H, 2, pic, nullptr, cb); }
        else if ((bg.kind == BgKind::World || bg.kind == BgKind::Game) && sceneReady) { cb.p0[0] = 1; CompPass(compBg.rtv.Get(), W, H, 0, sceneSRV.Get(), nullptr, cb); }
        else if (bg.kind == BgKind::Space) {
            ScreenBg d = bg;   // (its rise and moving light: seconds into this screen)
            d.planetY = bg.planetYAt(screenT); d.riseTime = 0; float sy, sp; bg.sunAt(screenT, sy, sp); d.sunYaw = sy; d.sunPitch = sp; d.sunTime = 0;
            if (diveOn && &sc == CurScreen() && sc.dive > 0) diveBg(sc, (float)(diveT / sc.dive), d, diveAimX, diveAimY);   // (diving into the planet: toward its impact point if it has one)
            DrawPlanet(compBg.rtv.Get(), W, H, PlanetFor(bg.planet), d, screenT);   // (it turns from when the screen came: the impact point where it should be)
        }
        else { CompColor(cb.c0, bg.color); CompColor(cb.c1, bg.kind == BgKind::Color ? bg.color2 : bg.color); CompPass(compBg.rtv.Get(), W, H, 1, nullptr, nullptr, cb); }
        CompRT* bgOut = &compBg;
        if (bg.dim > 0.001f) { cb = base; cb.p0[0] = bg.dim; CompPass(compBg2.rtv.Get(), W, H, 3, compBg.srv.Get(), nullptr, cb); bgOut = &compBg2; }
        // the items (see-through where there are none)
        { const float clear[4] = { 0, 0, 0, 0 }; ctx->ClearRenderTargetView(compUi.rtv.Get(), clear); }
        if (ui && ui->CmdBuffer.Size && ui->VtxBuffer.Size) {
            ctx->OMSetRenderTargets(1, compUi.rtv.GetAddressOf(), nullptr);
            ImDrawData dd; dd.Valid = true; dd.CmdLists.push_back(ui); dd.TotalVtxCount = ui->VtxBuffer.Size; dd.TotalIdxCount = ui->IdxBuffer.Size;
            dd.DisplayPos = ImVec2(0, 0); dd.DisplaySize = ImVec2((float)W, (float)H); dd.FramebufferScale = ImVec2(1, 1); dd.Textures = nullptr;
            ImGui_ImplDX11_RenderDrawData(&dd);
            ctx->OMSetRenderTargets(0, nullptr, nullptr);
        }
        // the node graph
        const Compositor& g = sc.comp; std::vector<int> order = g.order();
        auto srvOf = [&](int id) -> ID3D11ShaderResourceView* {
            const CompNode* n = g.find(id); if (!n) return nullptr;
            if (n->type == NodeType::Background) return bgOut->srv.Get();
            if (n->type == NodeType::UI) return compUi.srv.Get();
            auto it = compRT.find(id); return it == compRT.end() ? nullptr : it->second.srv.Get();
        };
        if (order.empty()) {   // no Output: the background with the items over it
            cb = base; cb.p0[0] = 1; CompPass(compA.rtv.Get(), W, H, 4, bgOut->srv.Get(), compUi.srv.Get(), cb);
            cb = base; cb.p0[0] = fade; CompPass(out, W, H, 0, compA.srv.Get(), nullptr, cb); return;
        }
        auto blur = [&](ID3D11ShaderResourceView* src, ID3D11RenderTargetView* dst, float px) {   // two passes through compB
            CompCB q = base; q.misc[2] = px; q.misc[3] = 0; CompPass(compB.rtv.Get(), W, H, 6, src, nullptr, q);
            q.misc[2] = 0; q.misc[3] = px; CompPass(dst, W, H, 6, compB.srv.Get(), nullptr, q);
        };
        for (int id : order) {
            const CompNode* n = g.find(id); if (!n || n->type == NodeType::Background || n->type == NodeType::UI) continue;
            bool isOut = n->type == NodeType::Output;
            CompRT& rt = compRT[id]; if (!isOut) MakeCompRT(rt, W, H);
            ID3D11RenderTargetView* dst = isOut ? out : rt.rtv.Get();
            ID3D11ShaderResourceView* in0 = n->in[0] ? srvOf(n->in[0]) : nullptr, * in1 = n->in[1] ? srvOf(n->in[1]) : nullptr;
            cb = base; for (int k = 0; k < 4; k++) cb.p0[k] = n->p[k]; cb.p1[0] = n->p[4]; cb.p1[1] = n->p[5]; cb.p1[2] = (float)n->mode;
            CompColor(cb.c0, n->c[0]); CompColor(cb.c1, n->c[1]); CompColor(cb.c2, n->c[2]);
            if (isOut) { cb.p0[0] = fade; cb.extra[1] = shakeUV[0]; cb.extra[2] = shakeUV[1]; CompPass(dst, W, H, 25, in0, nullptr, cb); continue; }
            if (n->mute) { cb.p0[0] = 1; CompPass(dst, W, H, 0, in0, nullptr, cb); continue; }
            switch (n->type) {
            case NodeType::AlphaOver: CompPass(dst, W, H, 4, in0, in1, cb); break;
            case NodeType::Mix: CompPass(dst, W, H, 5, in0, in1, cb); break;
            case NodeType::Blur: { float px = n->p[0] * H / 1080.f; if (px < 0.5f) { cb.p0[0] = 1; CompPass(dst, W, H, 0, in0, nullptr, cb); } else blur(in0, dst, px); break; }
            case NodeType::Glare: {   // the bright parts, blurred twice (narrow and wide), added back
                float px = n->p[2] * H / 1080.f;
                CompPass(compA.rtv.Get(), W, H, 7, in0, nullptr, cb);
                blur(compA.srv.Get(), compC.rtv.Get(), px);          // narrow: C
                blur(compC.srv.Get(), compA.rtv.Get(), px * 2.5f);   // wide: A
                CompCB q = cb; q.p0[1] = n->p[1] * 0.6f; CompPass(compB.rtv.Get(), W, H, 8, in0, compC.srv.Get(), q);
                CompRT tmpB = compB; q.p0[1] = n->p[1] * 0.6f; CompPass(dst, W, H, 8, tmpB.srv.Get(), compA.srv.Get(), q);
                break; }
            default: {
                static const int ops[] = { 0, 0, 0, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24 };   // NodeType -> the shader's operation
                static_assert(sizeof(ops) / sizeof(ops[0]) == (size_t)NodeType::COUNT, "one operation per node type");
                CompPass(dst, W, H, ops[(int)n->type], in0, nullptr, cb); break; }
            }
        }
    }

uint32_t App::CorMix(uint32_t a, uint32_t b, float k) {   // a toward b
        k = std::clamp(k, 0.f, 1.f); auto ch = [&](int s) { int x = (a >> s) & 255, y = (b >> s) & 255; return (uint32_t)std::lround(x + (y - x) * k) << s; };
        return ch(16) | ch(8) | ch(0);
    }

void App::CorHatch(ImDrawList* dl, ImVec2 p0, ImVec2 p1, ImU32 c, float step, float th) {   // diagonal stripes in a box
        dl->PushClipRect(p0, p1, true);
        float w = p1.x - p0.x; for (float y = p0.y - w; y < p1.y + w; y += step) dl->AddLine(ImVec2(p0.x, y + w), ImVec2(p1.x, y), c, th);
        dl->PopClipRect();
    }

void App::DrawFrame(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {
        const ScreenColors& col = it.col; float W = b.x - a.x, H = b.y - a.y; if (W < 16 || H < 16) return;
        auto P = [&](float x, float y) { return ImVec2(a.x + x * W, a.y + y * H); };
        float th = std::max(1.f, it.border * H / 900.f), ts = std::max(6.f, it.textSize * H); ImFont* font = FontOf(it.font);
        std::string title = menuFill(it.text, [&](const std::string& n) { return MenuValue(n); });
        ImU32 black = CorCol(0x000000, al), line = CorCol(col.accent, 0.95f * al);
        auto quad = [&](ImVec2 q0, ImVec2 q1, ImVec2 q2, ImVec2 q3, ImU32 c) { dl->AddQuadFilled(q0, q1, q2, q3, c); };
        if (it.style == 1) {   // ---- a metal plate: a bevelled grey frame with bolts, a grille, a title tab top left
            const float X0 = 0.012f, X1 = 0.988f, Y0 = 0.018f, Y1 = 0.982f, L = 0.03f, R = 0.97f, T = 0.05f, B = 0.945f;
            dl->AddRectFilled(a, P(1, Y0), black); dl->AddRectFilled(P(0, Y1), b, black); dl->AddRectFilled(P(0, Y0), P(X0, Y1), black); dl->AddRectFilled(P(X1, Y0), P(1, Y1), black);
            uint32_t m = col.fill, hi = CorMix(m, 0xFFFFFF, 0.22f), lo = CorMix(m, 0x000000, 0.45f); float fa = col.fillAlpha * al;
            dl->AddRectFilledMultiColor(P(X0, Y0), P(X1, T), CorCol(hi, fa), CorCol(hi, fa), CorCol(m, fa), CorCol(m, fa));
            dl->AddRectFilledMultiColor(P(X0, B), P(X1, Y1), CorCol(m, fa), CorCol(m, fa), CorCol(lo, fa), CorCol(lo, fa));
            dl->AddRectFilledMultiColor(P(X0, T), P(L, B), CorCol(hi, fa), CorCol(lo, fa), CorCol(lo, fa), CorCol(hi, fa));
            dl->AddRectFilledMultiColor(P(R, T), P(X1, B), CorCol(lo, fa), CorCol(hi, fa), CorCol(hi, fa), CorCol(lo, fa));
            dl->AddRect(P(X0, Y0), P(X1, Y1), CorCol(col.accent, 0.45f * al), H * 0.012f, th * 0.8f, ImDrawFlags_None);
            float c = 0.012f, cy = c * W / H;
            ImVec2 in[8] = { P(L, T + cy), P(L + c, T), P(R - c, T), P(R, T + cy), P(R, B - cy), P(R - c, B), P(L + c, B), P(L, B - cy) };
            const ImVec2 corners[4] = { P(L, T), P(R, T), P(R, B), P(L, B) };
            for (int i = 0; i < 4; i++) dl->AddTriangleFilled(corners[i], in[i * 2], in[i * 2 + 1], CorCol(m, fa));   // (the cut corners filled with metal)
            dl->AddPolyline(in, 8, CorCol(0x000000, 0.55f * al), ImDrawFlags_Closed, th * 2.2f);
            dl->AddPolyline(in, 8, line, ImDrawFlags_Closed, th * 1.1f);
            dl->AddLine(P(X0 + 0.004f, Y0 + 0.006f), P(X1 - 0.004f, Y0 + 0.006f), CorCol(0xFFFFFF, 0.18f * al), th);   // (a highlight along the top)
            for (int i = 0; i < 4; i++) {   // bolts in the corners (not under the title tab)
                if (i == 0 && !title.empty()) continue;
                ImVec2 cpt = P(i % 2 ? 0.979f : 0.021f, i < 2 ? 0.034f : 0.966f); float r = H * 0.0085f;
                dl->AddCircleFilled(cpt, r, CorCol(lo, al), 16); dl->AddCircle(cpt, r, CorCol(col.accent, 0.55f * al), 16, th * 0.7f);
                dl->AddCircleFilled(ImVec2(cpt.x - r * 0.3f, cpt.y - r * 0.3f), r * 0.3f, CorCol(0xFFFFFF, 0.35f * al), 8);
                dl->AddLine(ImVec2(cpt.x - r * 0.6f, cpt.y + r * 0.6f), ImVec2(cpt.x + r * 0.6f, cpt.y - r * 0.6f), CorCol(0x000000, 0.6f * al), th * 0.8f);
            }
            { ImVec2 g0 = P(0.9f, Y0 + 0.008f), g1 = P(0.955f, T - 0.008f); dl->AddRectFilled(g0, g1, CorCol(lo, 0.8f * al)); CorHatch(dl, g0, g1, CorCol(col.accent, 0.4f * al), H * 0.008f, th * 0.8f); }   // a grille
            for (int i = -3; i <= 3; i++) { ImVec2 r0 = P(0.5f + i * 0.009f - 0.002f, 0.953f), r1 = P(0.5f + i * 0.009f + 0.002f, 0.974f); dl->AddRectFilled(r0, r1, CorCol(lo, al)); dl->AddLine(r0, ImVec2(r0.x, r1.y), CorCol(0xFFFFFF, 0.25f * al), 1.f); }   // ridges
            if (!title.empty()) {   // the title tab: dark glass, its right side slanted
                float tw = font->CalcTextSizeA(ts, FLT_MAX, 0, title.c_str()).x / W, right = std::max(0.2f, 0.04f + tw + 0.04f), y1 = 0.118f;
                ImVec2 t0 = P(X0 + 0.004f, Y0 + 0.004f), t1 = P(right, Y0 + 0.004f), t2 = P(right + (y1 - Y0) * H / W * 0.5f, y1), t3 = P(X0 + 0.004f, y1);
                quad(t0, t1, t2, t3, CorCol(col.picked, 0.96f * al));
                dl->AddRectFilledMultiColor(t0, ImVec2(t1.x, (t0.y + t3.y) * 0.5f), CorCol(0xFFFFFF, 0.07f * al), CorCol(0xFFFFFF, 0.07f * al), CorCol(0xFFFFFF, 0), CorCol(0xFFFFFF, 0));
                ImVec2 tp[4] = { t0, t1, t2, t3 }; dl->AddPolyline(tp, 4, line, ImDrawFlags_Closed, th * 1.1f);
                dl->AddLine(ImVec2(t2.x, P(0, T).y), P(R - 0.012f, T), line, th * 1.1f);
                TextInStyled(dl, font, title, ts, P(0.04f, Y0), P(right, y1), 0, CorCol(col.text, al), TextLook{ it.weight, it.outline, it.outlineColor });
            }
            return;
        }
        // ---- the scan visor (Metroid Prime 3's menus): a dark bezel, double lines with notches top and bottom, a ruler, ticks, hatched bars, crosshairs, readouts
        const float X0 = 0.0375f, X1 = 0.9625f, Y0 = 0.025f, Y1 = 0.965f, L = 0.092f, R = 0.908f, T1 = 0.164f, T0 = 0.132f, B1 = 0.91f, B0 = 0.882f;
        dl->AddRectFilled(a, P(1, Y0), black); dl->AddRectFilled(P(0, Y1), b, black); dl->AddRectFilled(P(0, Y0), P(X0, Y1), black); dl->AddRectFilled(P(X1, Y0), P(1, Y1), black);
        ImU32 bz = CorCol(col.fill, col.fillAlpha * al), bzHi = CorCol(CorMix(col.fill, col.accent, 0.3f), col.fillAlpha * al);
        dl->AddRectFilled(P(X0, Y0), P(X1, T0), bz); dl->AddRectFilled(P(X0, B1), P(X1, Y1), bz);
        dl->AddRectFilledMultiColor(P(X0, T0), P(L, B1), bzHi, bz, bz, bzHi); dl->AddRectFilledMultiColor(P(R, T0), P(X1, B1), bz, bzHi, bzHi, bz);   // (the sides lit a little from outside)
        quad(P(L, T0), P(0.15f, T0), P(0.135f, T1), P(L, T1), bz); quad(P(0.65f, T0), P(R, T0), P(R, T1), P(0.665f, T1), bz);
        quad(P(0.345f, B1), P(0.36f, B0), P(0.65f, B0), P(0.665f, B1), bz);
        dl->AddRect(P(X0, Y0), P(X1, Y1), CorCol(col.accent, 0.3f * al), H * 0.018f, th * 0.8f, ImDrawFlags_None);
        dl->AddRect(P(0.0625f, 0.053f), P(0.9375f, 0.9375f), CorCol(col.accent, 0.7f * al), H * 0.008f, th * 0.7f, ImDrawFlags_None);
        float c = 0.012f, cy = c * W / H;
        float px[16] = { L, L + c, 0.135f, 0.15f, 0.65f, 0.665f, R - c, R, R, R - c, 0.665f, 0.65f, 0.36f, 0.345f, L + c, L };
        float py[16] = { T1 + cy, T1, T1, T0, T0, T1, T1, T1 + cy, B1 - cy, B1, B1, B0, B0, B1, B1, B1 - cy };
        ImVec2 pts[16], inner[16]; float dx = 0.008f * H / W, dy = 0.008f;
        for (int i = 0; i < 16; i++) { pts[i] = P(px[i], py[i]); inner[i] = P(px[i] + (px[i] < 0.5f ? dx : -dx), py[i] + (py[i] < 0.5f ? dy : -dy)); }
        dl->AddPolyline(pts, 16, CorCol(0x000000, 0.35f * al), ImDrawFlags_Closed, th * 2.6f);   // (a dark edge so the lines read over a bright scan)
        dl->AddPolyline(pts, 16, line, ImDrawFlags_Closed, th * 1.3f);
        dl->AddPolyline(inner, 16, CorCol(col.accent, 0.45f * al), ImDrawFlags_Closed, th * 0.6f);
        for (int i = 0; i * 0.0078f + 0.16f < 0.52f; i++) { float x = 0.16f + i * 0.0078f; bool big = i % 8 == 0; dl->AddLine(P(x, T0 + (big ? 0.012f : 0.018f)), P(x, T0 + (big ? 0.042f : 0.027f)), CorCol(col.accent, (big ? 0.7f : 0.45f) * al), th * 0.6f); }   // a ruler under the top
        for (float y : { 0.29f, 0.405f, 0.52f, 0.635f, 0.75f }) { dl->AddLine(P(L, y), P(L + 0.017f, y), line, th); dl->AddLine(P(R - 0.017f, y), P(R, y), line, th); }   // ticks along the sides
        for (int s = 0; s < 2; s++) {   // hatched bars in the sides
            ImVec2 h0 = P(s ? 0.9125f : 0.0765f, 0.236f), h1 = P(s ? 0.9235f : 0.0875f, 0.806f);
            CorHatch(dl, h0, h1, CorCol(col.accent, 0.5f * al), H * 0.011f, th * 0.7f); dl->AddRect(h0, h1, CorCol(col.accent, 0.7f * al), 0, th * 0.7f, ImDrawFlags_None);
        }
        for (int i = 0; i < 4; i++) {   // little arrows in the corners: up at the top, down at the bottom
            ImVec2 cpt = P(i % 2 ? 0.9235f : 0.0765f, i < 2 ? 0.079f : 0.91f); float s = H * 0.009f, d = i < 2 ? -1.f : 1.f;
            dl->AddTriangleFilled(ImVec2(cpt.x, cpt.y + d * s), ImVec2(cpt.x - s, cpt.y - d * s * 0.7f), ImVec2(cpt.x + s, cpt.y - d * s * 0.7f), CorCol(col.accent, 0.75f * al));
            dl->AddRect(ImVec2(cpt.x - s * 1.7f, cpt.y - s * 1.6f), ImVec2(cpt.x + s * 1.7f, cpt.y + s * 1.6f), CorCol(col.accent, 0.4f * al), 0, th * 0.6f, ImDrawFlags_None);
        }
        for (int i = 0; 0.148f + i * 0.117f < 0.9f; i++) for (float y : { 0.282f, 0.5f, 0.718f }) {   // faint crosshairs over the scan
            ImVec2 q = P(0.148f + i * 0.117f, y); float s = H * 0.008f; ImU32 cc = CorCol(col.accent, 0.3f * al);
            dl->AddLine(ImVec2(q.x - s, q.y), ImVec2(q.x + s, q.y), cc, th * 0.6f); dl->AddLine(ImVec2(q.x, q.y - s), ImVec2(q.x, q.y + s), cc, th * 0.6f);
        }
        dl->AddRectFilled(P(0.47f, 0.0505f), P(0.53f, 0.0555f), CorCol(col.accent, 0.55f * al));   // a mark in the middle of the top
        float tx = 0.105f;
        if (!title.empty()) {
            TextInStyled(dl, font, title, ts, P(0.105f, 0.058f), P(0.6f, 0.124f), 0, CorCol(col.text, al), TextLook{ it.weight, it.outline, it.outlineColor });
            tx += font->CalcTextSizeA(ts, FLT_MAX, 0, title.c_str()).x / W + 0.02f;
        }
        dl->AddRectFilled(P(tx, 0.085f), P(tx + 0.04f, 0.097f), CorCol(col.accent, 0.28f * al));   // a small plate after the title
        float tiny = H * 0.0145f;   // (not "small": a Windows macro)
        CodeBits cb = codeBits(title.empty() ? std::string("SCAN") : title);
        TextIn(dl, font, cb.top + "   " + cb.tag, tiny, P(0.55f, 0.065f), P(0.89f, 0.09f), 2, CorCol(col.dim, 0.55f * al));
        {   // the readout bottom right: "Target  V1 v  A1 v"
            float ry0 = 0.912f, ry1 = 0.936f, rs = H * 0.0165f; ImU32 rc = CorCol(col.dim, 0.85f * al);
            TextIn(dl, font, "Target", rs, P(0.668f, ry0), P(0.73f, ry1), 0, rc); TextIn(dl, font, "V1", rs, P(0.735f, ry0), P(0.76f, ry1), 0, rc); TextIn(dl, font, "A1", rs, P(0.79f, ry0), P(0.815f, ry1), 0, rc);
            for (float x : { 0.765f, 0.82f }) { ImVec2 q = P(x, (ry0 + ry1) * 0.5f); float s = rs * 0.3f; dl->AddTriangleFilled(ImVec2(q.x - s, q.y - s * 0.6f), ImVec2(q.x + s, q.y - s * 0.6f), ImVec2(q.x, q.y + s * 0.7f), rc); }
        }
    }

void App::DrawCodeCloud(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {   // made-up code words popping up one at a time, corrupting, bursting outward
        float bw = std::max(1.f, b.x - a.x), bh = std::max(1.f, b.y - a.y), aspect = bw / bh;
        static std::map<std::string, std::vector<CodeWord>> cache;
        char ak[32]; snprintf(ak, sizeof ak, "%.3f", aspect);
        std::string key = it.codeWords + "|" + it.codeRates + "|" + it.codeBeats + "|" + std::to_string(it.codeSeed) + "|" + std::to_string(it.codeSize) + "|" + std::to_string(it.codeBurst) + "|" + ak;
        auto f = cache.find(key); if (f == cache.end()) { if (cache.size() > 16) cache.clear(); f = cache.emplace(key, codeCloud(it, aspect)).first; }
        ImFont* font = FontOf(it.font); ImVec2 C((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
        float burst = it.codeBurst > 0 && screenT >= it.codeBurst ? (float)std::clamp((screenT - it.codeBurst) / 0.7, 0.0, 1.0) : 0.f;
        if (burst >= 1) return;
        uint32_t cols[4] = { it.col.accent, it.col.text, it.col.picked, it.col.dim }; uint32_t frame = (uint32_t)(screenT * 8);   // (corrupted letters change 8 times a second)
        for (size_t wi = 0; wi < f->second.size(); wi++) {
            const CodeWord& w = f->second[wi]; if (w.t > screenT) break;
            float age = (float)(screenT - w.t), hgt = (w.size == 3 ? 0.062f : w.size == 2 ? 0.042f : 0.024f) * it.codeSize * bh;
            size_t n = std::min(w.text.size(), (size_t)(age / 0.3f * w.text.size()) + 1);   // typing in
            bool bad = it.codeCorrupt > 0 && w.corrupts && screenT >= std::max(it.codeCorrupt, w.t + 0.3f);
            std::string s = bad ? corruptWord(w.text, frame + (uint32_t)wi) : w.text; s.resize(n);
            uint32_t c = bad ? it.col.fill : cols[w.color];
            float flash = age < 0.25f ? 1 - age / 0.25f : 0, alpha = al * (1 - burst);
            ImVec2 p(a.x + w.x * bw, a.y + w.y * bh); if (burst > 0) { float k = 1.8f * burst * burst; p.x += (p.x - C.x) * k; p.y += (p.y - C.y) * k; }
            ImVec2 sz = font->CalcTextSizeA(hgt, FLT_MAX, 0, w.text.c_str());
            int v0 = dl->VtxBuffer.Size;
            ImU32 col = IM_COL32(std::min(255, (int)((c >> 16) & 255) + (int)(flash * 120)), std::min(255, (int)((c >> 8) & 255) + (int)(flash * 120)), std::min(255, (int)(c & 255) + (int)(flash * 120)), (int)(255 * std::clamp(alpha, 0.f, 1.f)));
            dl->AddText(font, hgt, ImVec2(p.x - sz.x * 0.5f, p.y - sz.y * 0.5f), col, s.c_str());
            if (w.upright) for (int vi = v0; vi < dl->VtxBuffer.Size; vi++) { ImVec2& q = dl->VtxBuffer[vi].pos; float dx = q.x - p.x, dy = q.y - p.y; q = ImVec2(p.x + dy, p.y - dx); }   // (standing up: turned a quarter)
        }
    }

void App::DrawFlare(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {   // a light: a core, a glow, a long flat streak
        float v = flareAt(it, screenT) * al; if (v < 0.003f) return;
        ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); ImVec2 ds = ImGui::GetIO().DisplaySize; float H = ds.y;
        uint32_t g = it.col.accent; int gr = (g >> 16) & 255, gg = (g >> 8) & 255, gb = g & 255;
        auto C = [&](int r, int gg2, int bb, float k) { return IM_COL32(std::min(255, r), std::min(255, gg2), std::min(255, bb), (int)(255 * std::clamp(k, 0.f, 1.f))); };
        float R = H * 0.05f * (0.4f + 0.6f * std::min(v, 3.f));
        for (int k = 10; k >= 1; k--) { float f = (float)k / 10; dl->AddCircleFilled(c, R * (0.15f + 2.6f * f * f), C(gr, gg, gb, std::min(1.f, v) * 0.06f * (1.2f - f)), 40); }   // the glow
        float sl = ds.x * it.flareStreak * (0.3f + 0.7f * std::min(v, 2.f) / 2.f), sh = std::max(1.f, H * 0.0025f * (1 + v));
        for (int k = 3; k >= 1; k--) dl->AddRectFilledMultiColor(ImVec2(c.x - sl * k / 3, c.y - sh * k), ImVec2(c.x, c.y + sh * k), C(gr, gg, gb, 0), C(gr, gg, gb, v * 0.25f / k), C(gr, gg, gb, v * 0.25f / k), C(gr, gg, gb, 0));
        for (int k = 3; k >= 1; k--) dl->AddRectFilledMultiColor(ImVec2(c.x, c.y - sh * k), ImVec2(c.x + sl * k / 3, c.y + sh * k), C(gr, gg, gb, v * 0.25f / k), C(gr, gg, gb, 0), C(gr, gg, gb, 0), C(gr, gg, gb, v * 0.25f / k));
        dl->AddCircleFilled(c, std::max(1.5f, R * 0.18f), C(255, 255, 255, std::min(1.f, v * 1.2f)), 24);   // the core
        if (v > 1) { ImVec4 w(1, 1, 1, std::clamp((v - 1) / 2.f, 0.f, 1.f) * 0.85f); dl->AddRectFilled(ImVec2(0, 0), ds, ImGui::GetColorU32(w)); }   // blinding: the whole screen washes white
    }

void App::DrawShadow(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {   // something vast and dark passing across
        std::vector<ShadowSlice> body; std::vector<ShadowSpike> spikes; shadowAt(it, screenT, body, spikes); if (body.size() < 2 || al < 0.003f) return;
        float bw = b.x - a.x, bh = b.y - a.y; auto P = [&](float x, float y) { return ImVec2(a.x + x * bw, a.y + y * bh); };
        uint32_t d = it.col.fill, e = it.col.accent; ImU32 dark = IM_COL32((d >> 16) & 255, (d >> 8) & 255, d & 255, (int)(255 * std::clamp(al, 0.f, 1.f)));
        ImU32 edge = IM_COL32((e >> 16) & 255, (e >> 8) & 255, e & 255, (int)(110 * std::clamp(al, 0.f, 1.f)));
        for (size_t i = 0; i + 1 < body.size(); i++) {   // a faint lit edge along its back, then the body over it
            const ShadowSlice& p = body[i]; const ShadowSlice& q = body[i + 1];
            dl->AddQuadFilled(P(p.x, p.top - 0.006f), P(q.x, q.top - 0.006f), P(q.x, q.top + 0.01f), P(p.x, p.top + 0.01f), edge);
        }
        for (const ShadowSpike& s : spikes) dl->AddTriangleFilled(P(s.x0, s.base), P(s.x1, s.base), P(s.tipX, s.tipY), dark);
        for (size_t i = 0; i + 1 < body.size(); i++) { const ShadowSlice& p = body[i]; const ShadowSlice& q = body[i + 1];
            dl->AddQuadFilled(P(p.x, p.top), P(q.x, q.top), P(q.x, q.bottom), P(p.x, p.bottom), dark); }
    }

void App::DrawDust(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {   // specks drifting, twinkling
        float bw = b.x - a.x, bh = b.y - a.y, H = ImGui::GetIO().DisplaySize.y; uint32_t c = it.col.accent;
        for (const DustMote& m : dustAt(it, screenT)) dl->AddCircleFilled(ImVec2(a.x + m.x * bw, a.y + m.y * bh), std::max(0.6f, m.size * H / 1080.f), IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(255 * std::clamp(m.bright * al, 0.f, 1.f))), 8);
    }

void App::DrawSignal(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {   // a signal line across the middle of its box
        float bw = b.x - a.x, bh = b.y - a.y, H = ImGui::GetIO().DisplaySize.y, th = std::max(1.f, 1.4f * H / 1080.f); if (bw < 4) return;
        int n = std::clamp((int)(bw / 4), 32, 600); std::vector<ImVec2> pts(n + 1);
        for (int i = 0; i <= n; i++) { float x = (float)i / n; pts[i] = ImVec2(a.x + bw * x, (a.y + b.y) * 0.5f - signalAt(it, screenT, x) * it.sigAmp * bh * 4); }
        uint32_t c = it.col.accent; auto C = [&](float k) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(255 * std::clamp(k, 0.f, 1.f))); };
        dl->AddPolyline(pts.data(), (int)pts.size(), C(al * 0.18f), 0, th * 4);
        dl->AddPolyline(pts.data(), (int)pts.size(), C(al * 0.85f), 0, th);
    }

void App::DrawVeins(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {   // glowing veins creeping in, a light running through them on the beats, bursting outward
        VeinsNow now = veinsAt(it, screenT); if (al <= 0.003f) return;
        static std::map<std::string, std::vector<VeinSeg>> cache;   // (the pattern: the same for the same settings)
        std::string key = std::to_string(it.veinSeed) + "/" + std::to_string(it.veinCount) + "/" + std::to_string(it.veinReach);
        auto f = cache.find(key); if (f == cache.end()) { if (cache.size() > 32) cache.clear(); f = cache.emplace(key, veinTree(it)).first; }
        const std::vector<VeinSeg>& T = f->second;
        ImVec2 C((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float H = ImGui::GetIO().DisplaySize.y, px = std::max(0.5f, it.veinThick * H / 1080.f);
        auto P = [&](float x, float y) { ImVec2 q(a.x + (b.x - a.x) * x, a.y + (b.y - a.y) * y); if (now.burst > 0) { float k = 1.6f * now.burst * now.burst; q.x += (q.x - C.x) * k; q.y += (q.y - C.y) * k; } return q; };
        float fade = al * (1 - now.burst);
        auto rgb = [](uint32_t c, float m) { return ImVec4(((c >> 16) & 255) / 255.f * m, ((c >> 8) & 255) / 255.f * m, (c & 255) / 255.f * m, 1); };
        ImVec4 vein = rgb(it.col.accent, 1), lit = rgb(it.col.picked, 1);
        if (fade > 0.003f) for (int pass = 0; pass < 2; pass++)   // a soft glow under them, then the veins
            for (const VeinSeg& s : T) {
                if (s.at0 >= now.grow) continue;
                float k = std::min(1.f, (now.grow - s.at0) / std::max(1e-4f, s.at1 - s.at0));   // the growing tip: part of it
                float x1 = s.x0 + (s.x1 - s.x0) * k, y1 = s.y0 + (s.y1 - s.y0) * k;
                float pulse = std::min(1.5f, veinPulseAt(it, screenT, s.at1)), m = std::min(1.f, pulse);
                ImVec4 c(vein.x + (lit.x - vein.x) * m, vein.y + (lit.y - vein.y) * m, vein.z + (lit.z - vein.z) * m, 1);
                float w = px * s.w * (1.f - 0.55f * s.at1) * (1 + 0.5f * pulse), a0 = fade * (0.75f + 0.25f * m);
                if (pass == 0) { c.w = a0 * (0.16f + 0.3f * pulse); dl->AddLine(P(s.x0, s.y0), P(x1, y1), ImGui::GetColorU32(c), w * 4.f); }
                else { c.w = a0; dl->AddLine(P(s.x0, s.y0), P(x1, y1), ImGui::GetColorU32(c), w); }
            }
        if (now.glow > 0.003f) {   // the glow in the middle
            float R = 0.16f * std::min(b.x - a.x, b.y - a.y) * (0.6f + 0.6f * now.glow);
            for (int k = 7; k >= 1; k--) { ImVec4 c = lit; c.w = al * std::min(1.f, now.glow) * 0.07f * (8 - k) / 7.f; dl->AddCircleFilled(C, R * k / 7.f, ImGui::GetColorU32(c), 48); }
        }
    }

void App::DrawRings(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {   // rings turning around the middle, every other one the other way, a glow in the middle
        const ScreenColors& col = it.col; ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float R = 0.5f * std::max(b.x - a.x, b.y - a.y); if (R < 4) return;
        float t = (float)screenT, spd = it.speed * 6.2831853f, th = std::max(1.f, R / 700.f);
        auto sector = [&](float r0, float r1, float a0, float a1, ImU32 cc) {   // a piece of a ring (in steps small enough to look round)
            int n = std::max(1, (int)std::ceil((a1 - a0) * r1 / std::max(6.f, R * 0.02f)));
            for (int k = 0; k < n; k++) {
                float u0 = a0 + (a1 - a0) * k / n, u1 = a0 + (a1 - a0) * (k + 1) / n, c0 = std::cos(u0), s0 = std::sin(u0), c1 = std::cos(u1), s1 = std::sin(u1);
                dl->AddQuadFilled(ImVec2(c.x + c0 * r0, c.y + s0 * r0), ImVec2(c.x + c0 * r1, c.y + s0 * r1), ImVec2(c.x + c1 * r1, c.y + s1 * r1), ImVec2(c.x + c1 * r0, c.y + s1 * r0), cc);
            }
        };
        const int N = 11;
        for (int k = N - 1; k >= 0; k--) {
            float r0 = R * (0.07f + 0.088f * k), r1 = r0 + R * (0.05f + 0.014f * (k % 3)), h = CorHash(k * 7 + 3), depth = 1 - (float)k / N;
            float ang = (k % 2 ? 1.f : -1.f) * spd * t * (1.1f - 0.06f * k) + k * 0.7f;
            uint32_t shade = CorMix(col.fill, col.accent, 0.1f + 0.32f * depth * (0.5f + h));
            int segs = 4 + k * 3 + (int)(h * 4); float gap = 0.04f + 0.16f * CorHash(k * 13 + 1);
            for (int s = 0; s < segs; s++) {
                float a0 = ang + s * 6.2831853f / segs, a1 = a0 + 6.2831853f / segs * (1 - gap * (0.6f + 0.8f * CorHash(k * 31 + s)));
                sector(r0, r1, a0, a1, CorCol(shade, (0.4f + 0.45f * depth) * al));
            }
            dl->AddCircle(c, r0, CorCol(col.accent, (0.12f + 0.25f * depth) * al), 96, th);
            dl->AddCircle(c, r1, CorCol(col.dim, 0.6f * al), 96, th * 1.5f);
            if (k % 3 == 1) for (int s = 0; s < 72; s++) { float u = ang * 0.5f + s * 6.2831853f / 72; dl->AddLine(ImVec2(c.x + std::cos(u) * r1, c.y + std::sin(u) * r1), ImVec2(c.x + std::cos(u) * (r1 + R * 0.012f), c.y + std::sin(u) * (r1 + R * 0.012f)), CorCol(col.accent, 0.3f * al), th); }
        }
        for (int s = 0; s < 36; s++) { float u = -spd * t * 0.2f + s * 6.2831853f / 36; dl->AddLine(ImVec2(c.x + std::cos(u) * R * 0.12f, c.y + std::sin(u) * R * 0.12f), ImVec2(c.x + std::cos(u) * R, c.y + std::sin(u) * R), CorCol(col.accent, 0.05f * al), th); }
        for (int g = 8; g >= 1; g--) dl->AddCircleFilled(c, R * 0.018f * g, CorCol(col.picked, 0.1f * al), 48);   // the glow in the middle
        dl->AddCircleFilled(c, R * 0.02f, CorCol(0xFFFFFF, 0.9f * al), 32);
    }

void App::DrawTargetLines(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {   // lines fanning out from the top right corner to the lower left, a dot at each end, growing out one after another
        float w = b.x - a.x, h = b.y - a.y; if (w < 2 || h < 2) return;
        int n = std::clamp(it.slots, 1, 12); ImVec2 o(b.x, a.y); float t = (float)(screenT - it.showAt), th = std::max(1.f, (b.y - a.y) / 300.f);
        for (int i = 0; i < n; i++) {
            float u = n > 1 ? (float)i / (n - 1) : 0.5f; ImVec2 e = u < 0.5f ? ImVec2(a.x, a.y + h * (0.25f + 1.5f * u * 0.75f)) : ImVec2(a.x + w * 0.55f * (u - 0.5f) * 2, b.y);
            float len = 0.78f + 0.22f * CorHash(i * 17 + 5), wob = 0.012f * std::sin(t * 0.9f + i * 1.7f);
            ImVec2 d((e.x - o.x) * len, (e.y - o.y) * len); float cs = std::cos(wob), sn = std::sin(wob); d = ImVec2(d.x * cs - d.y * sn, d.x * sn + d.y * cs);
            float g = std::clamp((t - i * 0.07f) / 0.3f, 0.f, 1.f); g = 1 - (1 - g) * (1 - g); if (g <= 0) continue;
            ImVec2 s0(o.x + d.x * 0.08f, o.y + d.y * 0.08f), s1(o.x + d.x * (0.08f + 0.92f * g), o.y + d.y * (0.08f + 0.92f * g));
            dl->AddLine(s0, s1, CorCol(it.col.accent, 0.8f * al), th);
            if (g >= 1) dl->AddCircleFilled(s1, th * 2.4f, CorCol(it.col.accent, al), 10);
        }
    }

const std::vector<std::string>& App::GalleryFiles(const std::string& folder) {
        auto& e = galleryFiles[folder];
        if (e.first <= 0 || uiClock - e.first > 3) {   // (looked at again every few seconds: pictures put in later show up)
            e.first = uiClock + 1e-6; e.second.clear(); std::error_code ec;
            std::string dirS = ScreensDir() + "/" + folder;
            for (const VfsEntry& vf : vfsList(dirS)) {
                if (vf.dir) continue; fs::path fp = fs::u8path(dirS + "/" + vf.name); struct { fs::path p; const fs::path& path() const { return p; } } fobj{ fp }; auto& f = fobj;
                std::string ext = f.path().extension().u8string(); for (char& ch : ext) ch = (char)std::tolower((unsigned char)ch);
                if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".gif" || ext == ".bmp") e.second.push_back(f.path().filename().u8string());
            }
            std::sort(e.second.begin(), e.second.end());
        }
        return e.second;
    }

void App::DrawGallery(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float ts, float al, bool live) {   // the picked picture (fitted), its name and "3 / 12" under it, arrows at the sides
        const ScreenColors& col = it.col; ImFont* font = FontOf(it.font); std::string folder = it.image.empty() ? std::string("gallery") : it.image;
        const std::vector<std::string>& files = GalleryFiles(folder);
        float aw = (b.x - a.x) * 0.06f, capH = ts * 2.0f, th = std::max(1.f, it.border * (b.y - a.y) / 700.f);
        dl->AddRectFilled(a, b, CorCol(col.fill, col.fillAlpha * al)); dl->AddRect(a, b, CorCol(col.accent, 0.7f * al), 0, th, ImDrawFlags_None);
        if (files.empty()) { TextIn(dl, font, live ? "Nothing here yet." : "Put pictures (PNG, JPG, GIF) in screens/" + folder, ts, a, b, 1, CorCol(col.dim, al)); return; }
        int n = (int)files.size(), k = ((galleryPick % n) + n) % n;
        ImVec2 pa(a.x + aw, a.y + ts * 0.5f), pb(b.x - aw, b.y - capH);
        int iw = 0, ih = 0; ID3D11ShaderResourceView* im = PictureAt(folder + "/" + files[k], screenT, true, &iw, &ih);
        if (im) { float r[4]; FitRect(iw, ih, (int)(pb.x - pa.x), (int)(pb.y - pa.y), 1, r); ImVec2 q0(pa.x + r[0] * (pb.x - pa.x), pa.y + r[1] * (pb.y - pa.y)), q1(pa.x + r[2] * (pb.x - pa.x), pa.y + r[3] * (pb.y - pa.y));
                  dl->AddImage((ImTextureID)(intptr_t)im, q0, q1, ImVec2(0, 0), ImVec2(1, 1), CorCol(0xFFFFFF, al)); dl->AddRect(q0, q1, CorCol(col.accent, 0.5f * al), 0, th * 0.8f, ImDrawFlags_None); }
        std::string name = files[k].substr(0, files[k].find_last_of('.')); for (char& ch : name) if (ch == '_' || ch == '-') ch = ' ';
        dl->AddLine(ImVec2(a.x + aw, b.y - capH), ImVec2(b.x - aw, b.y - capH), CorCol(col.accent, 0.4f * al), th * 0.8f);
        TextIn(dl, font, name, ts, ImVec2(a.x + aw, b.y - capH), ImVec2(b.x - aw, b.y), 0, CorCol(col.text, al));
        TextIn(dl, font, std::to_string(k + 1) + " / " + std::to_string(n), ts * 0.85f, ImVec2(a.x + aw, b.y - capH), ImVec2(b.x - aw, b.y), 2, CorCol(col.dim, al));
        for (int s = 0; s < 2; s++) {   // the arrows: a click (or Enter) flips; left / right do too
            ImVec2 h0(s ? b.x - aw : a.x, a.y), h1(s ? b.x : a.x + aw, b.y - capH);
            MenuHit hh{ 0, ImVec4(h0.x, h0.y, h1.x, h1.y), 12, s ? 1 : -1, MenuAct::None, "" }; screenHits.push_back(hh);
            bool sel = live && (int)screenHits.size() - 1 == screenSel; float mx = (h0.x + h1.x) * 0.5f, my = (h0.y + h1.y) * 0.5f, z = aw * 0.22f, dir = s ? 1.f : -1.f;
            if (sel) dl->AddRectFilled(h0, h1, CorCol(col.picked, 0.18f * al));
            dl->AddTriangleFilled(ImVec2(mx + dir * z, my), ImVec2(mx - dir * z * 0.6f, my - z * 1.2f), ImVec2(mx - dir * z * 0.6f, my + z * 1.2f), CorCol(sel ? col.picked : col.accent, (sel ? 1.f : 0.7f) * al));
        }
    }

void App::DrawPointer(ImDrawList* dl, int W, int H) {   // the visor pointer: a glowing blue arrowhead where the mouse is (it fades when the mouse rests a while)
        ImGuiIO& io = ImGui::GetIO(); ImVec2 m(io.MousePos.x - vx, io.MousePos.y - vy);
        if (m.x != pointerLast.x || m.y != pointerLast.y) { pointerLast = m; pointerMovedAt = uiClock; }
        if (m.x < 0 || m.y < 0 || m.x > W || m.y > H || !ImGui::IsMousePosValid()) return;
        float al = std::clamp(1.f - (float)(uiClock - pointerMovedAt - 4.0) / 0.8f, 0.f, 1.f); if (al <= 0) return;
        ImGui::SetMouseCursor(ImGuiMouseCursor_None);
        float s = H * 0.034f; ImVec2 p0 = m, p1(m.x + s * 0.98f, m.y + s * 0.4f), p2(m.x + s * 0.4f, m.y + s * 0.98f), mid(m.x + s * 0.5f, m.y + s * 0.5f);
        for (int g = 3; g >= 1; g--) { float e = g * s * 0.09f; dl->AddTriangleFilled(ImVec2(p0.x - e, p0.y - e), ImVec2(p1.x + e, p1.y), ImVec2(p2.x, p2.y + e), CorCol(0x4FB4FF, 0.09f * al)); }
        dl->AddTriangleFilled(p0, p1, p2, CorCol(0x2C78E0, al));
        dl->AddTriangleFilled(p0, p1, mid, CorCol(0x8CD2FF, al));   // (lit on one side)
        ImVec2 tri[3] = { p0, p1, p2 }; dl->AddPolyline(tri, 3, CorCol(0x0A2A5C, al), ImDrawFlags_Closed, std::max(1.f, s * 0.05f));
    }

void App::TransitionStep(double dt, bool ev) {
        bool want = !ev && screen == Screen::Game && (playMode || curScreen >= 0) && psTrans && cw > 8 && ch > 8;
        if (!want) { transOn = false; transHave = false; transPrev = curScreen; pendingTransSet = false; return; }
        if (!cbTrans) { D3D11_BUFFER_DESC d{}; d.ByteWidth = sizeof(TransCB); d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_CONSTANT_BUFFER; HR(dev->CreateBuffer(&d, nullptr, &cbTrans)); }
        if (transFromRT.w != cw || transFromRT.h != ch) transHave = false;
        MakeCompRT(transFromRT, cw, ch, DXGI_FORMAT_R8G8B8A8_UNORM); MakeCompRT(transToRT, cw, ch, DXGI_FORMAT_R8G8B8A8_UNORM);
        ComPtr<ID3D11Resource> bb; backRTV->GetResource(&bb);
        if (curScreen != transPrev && transPrev != -2 && transHave) {   // the screen changed: which way it goes
            Transition t; bool out = false; int n = (int)screens.screens.size();
            if (pendingTransSet) t = pendingTrans;
            else if (curScreen >= 0 && curScreen < n && screens.screens[curScreen].in.kind != TransKind::None) t = screens.screens[curScreen].in;
            else if (transPrev >= 0 && transPrev < n && screens.screens[transPrev].out.kind != TransKind::None) { t = screens.screens[transPrev].out; out = true; }
            if (t.kind != TransKind::None && t.time > 0.01f) { transOn = true; transT = 0; transNow = t; transOut = out; }
        }
        pendingTransSet = false; transPrev = curScreen;
        if (transOn) {
            transT += (float)dt; float lin = transT / std::max(0.01f, transNow.time);
            if (lin >= 1) transOn = false;
            else {
                ctx->CopyResource(transToRT.t.Get(), bb.Get());
                TransCB c{}; c.tr[0] = transEase(transNow.ease, lin); c.tr[1] = (float)(int)transNow.kind; c.tr[2] = (float)transNow.dir; c.tr[3] = transOut ? 1.f : 0.f;
                CompColor(c.col, transNow.color); c.col[3] = (float)std::fmod(uiClock, 1000.0);
                c.size[0] = (float)cw / ch; c.size[1] = 1.f / cw; c.size[2] = 1.f / ch; c.size[3] = lin;
                ctx->UpdateSubresource(cbTrans.Get(), 0, nullptr, &c, 0, 0);
                ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr);
                D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v);
                ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->RSSetState(rsNoCull.Get());
                ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                ctx->VSSetShader(vsBlit.Get(), nullptr, 0); ctx->PSSetShader(psTrans.Get(), nullptr, 0); ctx->PSSetConstantBuffers(12, 1, cbTrans.GetAddressOf());
                ID3D11SamplerState* sm[2] = { sampLinear.Get(), sampClamp.Get() }; ctx->PSSetSamplers(2, 2, sm);
                ID3D11ShaderResourceView* in[2] = { transFromRT.srv.Get(), transToRT.srv.Get() }; ctx->PSSetShaderResources(44, 2, in);
                ctx->Draw(3, 0);
                ID3D11ShaderResourceView* none2[2] = {}; ctx->PSSetShaderResources(44, 2, none2);
                return;   // (the old picture stays as it was until it is done)
            }
        }
        ctx->CopyResource(transFromRT.t.Get(), bb.Get()); transHave = true;
    }

void App::SaveCards(ImDrawList* dl, ImFont* font, const ScreenItem& it, ImVec2 a, ImVec2 b, float ts, float al, bool live) {
        const ScreenColors& col = it.col; ImFont* fh = it.font ? FontOf(1) : font; ImFont* fb = it.font ? FontOf(2) : font;   // (headings / the rest)
        auto C = [&](uint32_t c, float x) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(std::clamp(x, 0.f, 1.f) * 255)); };
        int n = std::clamp(it.slots, 1, 12); float gap = (b.x - a.x) * 0.025f, cw = ((b.x - a.x) - gap * (n - 1)) / n, H = b.y - a.y;
        for (int k = 1; k <= n; k++) {
            ImVec2 p0(a.x + (k - 1) * (cw + gap), a.y), p1(p0.x + cw, b.y);
            MenuHit h{ 0, ImVec4(p0.x, p0.y, p1.x, p1.y), 10, k, MenuAct::None, "" }; screenHits.push_back(h);
            bool sel = live && (int)screenHits.size() - 1 == screenSel; auto info = slotInfo.find(k); bool used = info != slotInfo.end();
            if (sel) { p0.y -= H * 0.02f; p1.y -= H * 0.02f; }   // (the picked card lifts a little)
            dl->AddRectFilled(p0, p1, sel ? C(col.accent, std::min(it.pickFill, 0.35f) * al) : C(col.fill, col.fillAlpha * al));
            dl->AddRect(p0, p1, C(col.accent, (sel ? 1.f : 0.35f) * al), 0.f, sel ? it.border + 1 : it.border, ImDrawFlags_None);
            if (sel && it.corners) {
                float L = cw * 0.1f, th = it.border + 1.5f; ImU32 c = C(col.picked, al);
                dl->AddLine(ImVec2(p0.x - 3, p0.y - 3), ImVec2(p0.x - 3 + L, p0.y - 3), c, th); dl->AddLine(ImVec2(p0.x - 3, p0.y - 3), ImVec2(p0.x - 3, p0.y - 3 + L), c, th);
                dl->AddLine(ImVec2(p1.x + 3, p1.y + 3), ImVec2(p1.x + 3 - L, p1.y + 3), c, th); dl->AddLine(ImVec2(p1.x + 3, p1.y + 3), ImVec2(p1.x + 3, p1.y + 3 - L), c, th);
            }
            float pad = cw * 0.07f, x0 = p0.x + pad, x1 = p1.x - pad, y = p0.y + pad;
            ImU32 head = sel ? C(col.picked, al) : C(col.text, al), dim = C(col.dim, al), acc = C(col.accent, al);
            if (!used) {
                float mid = (p0.y + p1.y) * 0.5f, s = ts * 1.1f;
                dl->AddLine(ImVec2((x0 + x1) * 0.5f - s, mid - ts * 2.2f), ImVec2((x0 + x1) * 0.5f + s, mid - ts * 2.2f), acc, 3); dl->AddLine(ImVec2((x0 + x1) * 0.5f, mid - ts * 2.2f - s), ImVec2((x0 + x1) * 0.5f, mid - ts * 2.2f + s), acc, 3);
                TextIn(dl, fh, "FILE " + std::to_string(k), ts * 1.3f, ImVec2(x0, mid - ts), ImVec2(x1, mid + ts * 0.4f), 1, head);
                TextIn(dl, fb, "Empty  -  start a new game", ts * 0.8f, ImVec2(x0, mid + ts * 0.5f), ImVec2(x1, mid + ts * 1.6f), 1, dim);
                continue;
            }
            const SaveGame& g = info->second;
            TextIn(dl, fh, "FILE " + std::to_string(k), ts * 1.3f, ImVec2(x0, y), ImVec2(x1, y + ts * 1.5f), 0, head);
            char pc[16]; std::snprintf(pc, sizeof pc, "%d%%", (int)std::lround(g.completion * 100));
            TextIn(dl, fh, pc, ts * 0.9f, ImVec2(x0, y), ImVec2(x1, y + ts * 1.5f), 2, acc);
            y += ts * 2.4f;
            TextIn(dl, fh, "LAST SAVE", ts * 0.6f, ImVec2(x0, y), ImVec2(x1, y + ts * 0.8f), 0, dim); y += ts * 0.9f;
            std::string endG = endingOf(g);
            if (!endG.empty()) { TextIn(dl, fh, "CLEARED", ts * 0.6f, ImVec2(x0, y - ts * 0.9f), ImVec2(x1, y - ts * 0.1f), 2, acc); }
            TextIn(dl, fb, !endG.empty() ? endG : g.place.empty() ? g.world : g.place, ts, ImVec2(x0, y), ImVec2(x1, y + ts * 1.2f), 0, C(col.text, al)); y += ts * 1.2f;
            TextIn(dl, fb, g.world, ts * 0.75f, ImVec2(x0, y), ImVec2(x1, y + ts), 0, dim); y += ts * 1.8f;
            TextIn(dl, fh, "ENERGY", ts * 0.6f, ImVec2(x0, y), ImVec2(x1, y + ts * 0.8f), 0, dim); y += ts * 1.0f;
            {   // energy tanks: one square per 100 above the first 99, filled as far as the energy goes
                int tanks = std::max(0, (int)std::lround((g.maxHealth - 99) / 100.0)), full = std::max(0, (int)std::floor((g.health - 99) / 100.0 + 1e-3));
                float sq = ts * 0.75f, gp = sq * 0.35f, x = x0;
                for (int t = 0; t < tanks && x + sq <= x1; t++, x += sq + gp) {
                    if (t < full) dl->AddRectFilled(ImVec2(x, y), ImVec2(x + sq, y + sq), acc); else dl->AddRect(ImVec2(x, y), ImVec2(x + sq, y + sq), C(col.accent, 0.5f * al), 0.f, 2.f, ImDrawFlags_None);
                }
                char e[32]; std::snprintf(e, sizeof e, "%d", (int)std::lround(std::max(0.f, g.health)));
                TextIn(dl, fb, std::string(e), ts * 0.9f, ImVec2(x + gp, y - ts * 0.15f), ImVec2(x1, y + sq + ts * 0.15f), 0, C(col.text, al));
                y += sq + ts * 1.2f;
            }
            char line[96]; int mis = 0; { auto m = g.counts.find(weapons.missileCounter); if (m != g.counts.end()) mis = m->second; }
            std::snprintf(line, sizeof line, "%s played", playTimeText(g.playTime).c_str());
            TextIn(dl, fb, line, ts * 0.8f, ImVec2(x0, p1.y - pad - ts), ImVec2(x1, p1.y - pad), 0, dim);
            if (!weapons.missileCounter.empty()) { std::snprintf(line, sizeof line, "%d missiles", mis); TextIn(dl, fb, line, ts * 0.8f, ImVec2(x0, p1.y - pad - ts), ImVec2(x1, p1.y - pad), 2, dim); }
            if (eraseArm == k && uiClock - eraseArmT < 3) TextIn(dl, fb, "Delete again: erase", ts * 0.8f, ImVec2(x0, p1.y - pad - ts * 2.4f), ImVec2(x1, p1.y - pad - ts * 1.2f), 1, IM_COL32(255, 90, 70, (int)(255 * al)));
        }
    }

void App::BuildScreenList(const mc::Screen& sc, int W, int H, bool live) {
        if (!screenList) screenList = std::make_unique<ImDrawList>(ImGui::GetDrawListSharedData());
        ImDrawList* dl = screenList.get(); dl->_ResetForNewFrame(); dl->_SetPixelDensity(1.0f); screenHits.clear(); if (live) screenTrans.clear();
        dl->PushClipRect(ImVec2(0, 0), ImVec2((float)W, (float)H)); dl->PushTexture(ImGui::GetIO().Fonts->TexRef);
        auto C = [&](uint32_t c, float a) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); };
        auto brackets = [&](ImVec2 a, ImVec2 b, ImU32 c, float th) {   // a visor frame's corners: short L shapes just outside the box
            float L = std::min(b.x - a.x, b.y - a.y) * 0.16f; L = std::clamp(L, 6.f, 40.f); float o = th * 0.5f + 1;
            ImVec2 A(a.x - o, a.y - o), B(b.x + o, b.y + o);
            dl->AddLine(A, ImVec2(A.x + L, A.y), c, th); dl->AddLine(A, ImVec2(A.x, A.y + L), c, th);
            dl->AddLine(ImVec2(B.x, A.y), ImVec2(B.x - L, A.y), c, th); dl->AddLine(ImVec2(B.x, A.y), ImVec2(B.x, A.y + L), c, th);
            dl->AddLine(ImVec2(A.x, B.y), ImVec2(A.x + L, B.y), c, th); dl->AddLine(ImVec2(A.x, B.y), ImVec2(A.x, B.y - L), c, th);
            dl->AddLine(B, ImVec2(B.x - L, B.y), c, th); dl->AddLine(B, ImVec2(B.x, B.y - L), c, th);
        };
        std::string tipNow;   // the picked button's tip (for {tip})
        const std::vector<ScreenItem>* itemList = &sc.items; std::vector<ScreenItem> merged;
        if (sc.useStack) { merged = buildStack(sc.stack).items; merged.insert(merged.end(), sc.items.begin(), sc.items.end()); itemList = &merged; }   // (a stack: its steps' items, then the screen's own)
        for (int ii = 0; ii < (int)itemList->size(); ii++) {
            const ScreenItem& it = (*itemList)[ii]; const ScreenColors& col = it.col;
            ImFont* font = FontOf(it.font);   // (its letters: the engine's, display or text)
            if (it.kind == ScreenItemKind::Sound) {   // a sound cue: plays when its time comes
                if ((live || screenAudible) && !it.sound.empty() && screenPrevT < it.showAt && screenT >= it.showAt && screenT - it.showAt < 0.5) PlaySoundIn(SND_MENUS, it.sound);
                continue;
            }
            float shown = itemShown(it, screenT); if (shown <= 0.002f) continue;   // (not yet / not any more)
            float fxp = inFxProgress(it, screenT); if (fxp < 1 && screenT >= it.showAt) shown = std::max(shown, 1.f);   // (coming in with an effect: the effect shows it, not a fade)
            ItemPose ps = itemPose(it, screenT);
            float al0 = it.alpha * shown * std::clamp(ps.alpha, 0.f, 1.f), age = (float)std::max(0.0, screenT - it.showAt), k = (1 + it.grow * age) * std::max(0.01f, ps.scale);
            if (it.pulse > 0.01f) al0 *= 0.62f + 0.38f * (float)std::cos((screenT - it.showAt) * 6.2831853 / it.pulse);   // (breathing)
            if (diveOn && sc.dive > 0 && &sc == CurScreen()) al0 *= std::clamp(1.f - (float)(diveT / (sc.dive * 0.3)), 0.f, 1.f);   // (diving into the planet: the title and the rest fade away)
            float cx = (ps.x + it.w * 0.5f + it.driftX * age) * W, cy = (ps.y + it.h * 0.5f + it.driftY * age) * H;
            ImVec2 a0(cx - it.w * W * 0.5f * k, cy - it.h * H * 0.5f * k), b0(cx + it.w * W * 0.5f * k, cy + it.h * H * 0.5f * k);
            ImVec2 typedEnd(-1, -1); float typedH = 0;   // (Text: where the typed letters end - for the cursor)
            auto drawIt = [&](ImVec2 a, ImVec2 b, float al) {
            float ts = std::max(6.f, it.textSize * H * k), rnd = it.rounding * (b.y - a.y) * 0.5f;
            switch (it.kind) {
            case ScreenItemKind::Panel:
                if (it.filled && it.fillFade > 0.001f) { ImU32 l = C(col.fill, col.fillAlpha * al), r = C(col.fill, col.fillAlpha * al * (1 - it.fillFade)); dl->AddRectFilledMultiColor(a, b, l, r, r, l); }   // (fading toward the right: square)
                else if (it.filled) dl->AddRectFilled(a, b, C(col.fill, col.fillAlpha * al), rnd);
                if (it.frame) dl->AddRect(a, b, C(col.accent, 0.8f * al), rnd, it.border, ImDrawFlags_None);
                if (it.corners) brackets(a, b, C(col.picked, 0.9f * al), it.border + 1.5f);
                break;
            case ScreenItemKind::Text: {
                std::string s = menuFill(it.text, [&](const std::string& n) { return MenuValue(n); });
                if (it.inFx == 4) { float dp = inFxProgress(it, screenT); if (dp < 1) s = decodeText(s, dp, (uint32_t)(screenT * 12)); }   // Decode: scrambled letters locking in from the left
                size_t n = s.size();
                if (it.typeSpeed > 0) {   // typed letter by letter (a sound per letter)
                    n = typedBytes(s, it, screenT);
                    if (live || screenAudible) { size_t& was = typed[ii]; if (n > was && n <= s.size() && !std::isspace((unsigned char)s[n - 1])) { if (!it.typeSound.empty()) PlaySoundIn(SND_MENUS, it.typeSound); else PlayUi(4); } was = n; }   // (its own letter sound, else the game's)
                }
                else if ((live || screenAudible) && !s.empty() && !appeared.count(ii)) { appeared.insert(ii); PlayUi(3); }   // a text appearing all at once: the game's "text appears" sound
                if (it.inFx == 5) {   // glitch typing: a junk letter as the cursor, letters jittering with a blue / cyan split, "_" at the end, scrambling away as it goes
                    auto hs = [](uint32_t v) { v ^= v * 0x9E3779B9u; v ^= v >> 15; v *= 0x85EBCA6Bu; v ^= v >> 13; return (v & 0xFFFF) / 65535.f; };
                    float fo = it.fadeOutTime(), outP = 0;
                    if (it.hideAt > 0 && fo > 0.01f) outP = std::clamp((float)((screenT - (it.hideAt - fo)) / fo), 0.f, 1.f);
                    const float gap = ts * 0.28f;   // (its letters spread wide)
                    auto letters = [&](const char* p0, const char* p1) { int k = 0; for (const char* q = p0; q < p1; q++) if (((unsigned char)*q & 0xC0) != 0x80) k++; return k; };
                    auto measure = [&](const char* p0, const char* p1) { return font->CalcTextSizeA(ts, FLT_MAX, 0, p0, p1).x + gap * letters(p0, p1); };
                    std::vector<TextLine> lines = wrapText(s, b.x - a.x, measure);
                    TextLook look{ it.weight, it.outline, it.outlineColor };
                    float lh = ts * 1.2f, total = lines.empty() ? 0 : lh * (lines.size() - 1) + ts, px = std::max(1.f, H / 1080.f);
                    float y = it.valign == 0 ? a.y : it.valign == 2 ? b.y - total : (a.y + b.y - total) * 0.5f;
                    uint32_t fr = (uint32_t)(screenT * 16) + (uint32_t)(it.showAt * 977);
                    ImU32 cMain = C(col.text, al), cBlue = C(0x2A5BFF, al * 0.55f), cCyan = C(0x3AF0FF, al * 0.45f);
                    ImVec2 endAt(-1, -1);
                    for (const TextLine& ln : lines) {
                        float lw = measure(s.data() + ln.start, s.data() + ln.end) - gap;   // (no gap after the last letter)
                        float x0 = it.align == 0 ? a.x : it.align == 2 ? b.x - lw : (a.x + b.x - lw) * 0.5f;
                        size_t vis = std::min(ln.end, n);
                        for (size_t i = ln.start; i < vis;) {
                            size_t j = i + 1; while (j < vis && ((unsigned char)s[j] & 0xC0) == 0x80) j++;
                            std::string ch = s.substr(i, j - i);
                            if (outP > 0 && !std::isspace((unsigned char)s[i]) && hs((uint32_t)i * 131u + fr) < outP) ch = std::string(1, glitchJunk((uint32_t)(hs((uint32_t)i + fr * 7u) * 9973)));
                            float lx = x0 + measure(s.data() + ln.start, s.data() + i);
                            GlitchLetter g = glitchLetter(it, i, screenT); float dx = g.dx * ts;
                            if (g.split) { StyledText(dl, font, ts, ImVec2(lx + dx - px, y), cBlue, ch.data(), ch.data() + ch.size(), look); StyledText(dl, font, ts, ImVec2(lx + dx + px, y), cCyan, ch.data(), ch.data() + ch.size(), look); }
                            StyledText(dl, font, ts, ImVec2(lx + dx, y), cMain, ch.data(), ch.data() + ch.size(), look);
                            i = j;
                        }
                        if (n > ln.start || endAt.x < 0) endAt = ImVec2(x0 + measure(s.data() + ln.start, s.data() + std::min(std::max(n, ln.start), ln.end)), y);
                        y += lh;
                    }
                    if (endAt.x >= 0 && outP <= 0) {   // the cursor: a junk letter flickering while it types, then "_"
                        bool typing = n < s.size() && screenT >= it.showAt;
                        std::string cur = typing ? std::string(1, glitchJunk((uint32_t)(screenT * 14) * 2654435761u >> 7)) : std::string("_");
                        StyledText(dl, font, ts, ImVec2(endAt.x + ts * 0.06f, endAt.y), C(typing ? col.accent : col.text, al), cur.data(), cur.data() + cur.size(), look);
                    }
                    typedEnd = endAt; typedH = ts;
                    break;
                }
                // laid out whole (typed letters appear where they will stay), lined up left / middle / right and top / middle / bottom
                auto measure = [&](const char* p0, const char* p1) { return font->CalcTextSizeA(ts, FLT_MAX, 0, p0, p1).x; };
                std::vector<TextLine> lines = wrapText(s, b.x - a.x, measure);
                TextLook look{ it.weight, it.outline, it.outlineColor };
                float lh = ts * 1.2f, total = lines.empty() ? 0 : lh * (lines.size() - 1) + ts;
                float y = it.valign == 0 ? a.y : it.valign == 2 ? b.y - total : (a.y + b.y - total) * 0.5f;
                for (const TextLine& ln : lines) {
                    size_t vis = std::min(ln.end, n);
                    if (vis > ln.start) {
                        float lw = measure(s.data() + ln.start, s.data() + ln.end);
                        float x = it.align == 0 ? a.x : it.align == 2 ? b.x - lw : (a.x + b.x - lw) * 0.5f;
                        StyledText(dl, font, ts, ImVec2(x, y), C(col.text, al), s.data() + ln.start, s.data() + vis, look);
                        typedEnd = ImVec2(x + measure(s.data() + ln.start, s.data() + vis), y); typedH = ts;
                    }
                    else if (typedEnd.x < 0) { float lw = measure(s.data() + ln.start, s.data() + ln.end); typedEnd = ImVec2(it.align == 0 ? a.x : it.align == 2 ? b.x - lw : (a.x + b.x - lw) * 0.5f, y); typedH = ts; }
                    y += lh;
                }
                break; }
            case ScreenItemKind::ItemModel: {   // the found item, turning (in the editor: the Morph Ball)
                std::string mdl = !itemGetNow.model.empty() ? itemGetNow.model : std::string("@morph-ball");
                imModel = mdl; imWantW = std::max(8, (int)(b.x - a.x)); imWantH = std::max(8, (int)(b.y - a.y));
                if (itemModelView.srv && imDW == imWantW && imDH == imWantH) dl->AddImage((ImTextureID)(intptr_t)itemModelView.srv.Get(), a, b, ImVec2(0, 0), ImVec2(1, 1), C(0xFFFFFF, al));
                else if (!live) dl->AddRect(a, b, C(col.accent, 0.35f * al), 6.f, 2.f, ImDrawFlags_None);
                break; }
            case ScreenItemKind::Image: {
                int iw = 0, ih = 0; ID3D11ShaderResourceView* im = it.image.empty() ? nullptr : PictureAt(it.image, screenT, true, &iw, &ih);
                if (!im) {   // not there (yet): its text stands in (a logo before its picture is made); else, in the editor, an outline
                    if (!it.text.empty()) TextInStyled(dl, font, it.text, ts, a, b, 1, C(col.text, al), TextLook{ it.weight, it.outline, it.outlineColor });
                    else if (!live) dl->AddRect(a, b, C(col.accent, 0.35f * al), 6.f, 2.f, ImDrawFlags_None);
                    break;
                }
                float r[4]; FitRect(iw, ih, (int)(b.x - a.x), (int)(b.y - a.y), 1, r);
                if (it.sharp) dl->AddCallback(PointSampling, nullptr);   // (pixel art: each pixel a sharp square)
                dl->AddImage((ImTextureID)(intptr_t)im, ImVec2(a.x + r[0] * (b.x - a.x), a.y + r[1] * (b.y - a.y)), ImVec2(a.x + r[2] * (b.x - a.x), a.y + r[3] * (b.y - a.y)), ImVec2(0, 0), ImVec2(1, 1), C(0xFFFFFF, al));
                if (it.sharp) dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
                break; }
            case ScreenItemKind::Button: {
                bool off = it.act == ScreenAct::Continue && (playMode ? curSlot < 0 : NewestSlot() == 0);   // (nothing saved yet)
                MenuHit h{ 0, ImVec4(a.x, a.y, b.x, b.y), off ? 9 : 8, (int)it.act, MenuAct::None, it.target }; screenHits.push_back(h);
                if (it.ownTrans) { screenHits.back().trans = (int)screenTrans.size(); screenTrans.push_back(it.trans); }
                bool sel = live && (int)screenHits.size() - 1 == screenSel;
                if (sel) tipNow = it.tip;
                if (it.style == 1) {   // Corruption: a box (its fill fading to the right), the label in [ brackets ]; the picked one lit in the Picked colour, a shimmer passing over it
                    float ff = std::clamp(it.fillFade, 0.f, 1.f), bw = b.x - a.x;
                    auto grad = [&](uint32_t c, float aL) { ImU32 l = C(c, aL), r = C(c, aL * (1 - ff)); dl->AddRectFilledMultiColor(a, b, l, r, r, l); };
                    if (sel) {
                        for (int g = 2; g >= 1; g--) dl->AddRect(ImVec2(a.x - g * 3.f, a.y - g * 3.f), ImVec2(b.x + g * 3.f, b.y + g * 3.f), C(col.picked, 0.16f * al / g), 0, 2.f, ImDrawFlags_None);
                        grad(col.picked, it.pickFill * al);
                        float sx = a.x + ((float)std::fmod(uiClock * 0.45, 1.6) - 0.3f) * bw, hw = bw * 0.07f; ImU32 z = C(0xFFFFFF, 0), w = C(0xFFFFFF, 0.2f * al);
                        dl->PushClipRect(a, b, true);
                        dl->AddRectFilledMultiColor(ImVec2(sx - hw, a.y), ImVec2(sx, b.y), z, w, w, z); dl->AddRectFilledMultiColor(ImVec2(sx, a.y), ImVec2(sx + hw, b.y), w, z, z, w);
                        dl->PopClipRect();
                    }
                    else if (it.filled) grad(col.fill, col.fillAlpha * al);
                    if (it.corners && sel) brackets(a, b, C(col.picked, al), it.border + 1);
                    if (it.frame || sel) dl->AddRect(a, b, sel ? C(col.picked, al) : C(col.accent, 0.85f * al), 0, sel ? it.border + 0.5f : it.border, ImDrawFlags_None);
                    float pad = (b.y - a.y) * 0.3f;
                    TextInStyled(dl, font, menuFill(it.text, [&](const std::string& n) { return MenuValue(n); }), ts, ImVec2(a.x + pad, a.y), ImVec2(b.x - pad, b.y), it.align,
                                 off ? C(col.dim, 0.6f * al) : C(col.text, al), TextLook{ it.weight, it.outline, it.outlineColor });
                    break;
                }
                bool solid = sel && it.pickFill >= 0.99f;
                if (solid) for (int g = 3; g >= 1; g--) dl->AddRectFilled(ImVec2(a.x - g * 4, a.y - g * 4), ImVec2(b.x + g * 4, b.y + g * 4), C(col.accent, 0.06f * al), rnd + g * 4);   // (a soft glow around a solid bar)
                if (it.filled || sel) dl->AddRectFilled(a, b, sel ? C(col.accent, it.pickFill * al) : C(col.fill, col.fillAlpha * al), rnd);
                if (sel && it.corners) brackets(a, b, C(col.accent, al), it.border + 1);
                if (it.frame || sel) dl->AddRect(a, b, C(col.accent, (sel ? 0.95f : 0.45f) * al), rnd, sel ? it.border + 1 : it.border, ImDrawFlags_None);
                float pad = (b.y - a.y) * 0.45f;
                if (sel) { float mid = (a.y + b.y) * 0.5f, s2 = (b.y - a.y) * 0.18f; dl->AddTriangleFilled(ImVec2(a.x + pad * 0.5f, mid - s2), ImVec2(a.x + pad * 0.5f, mid + s2), ImVec2(a.x + pad * 0.5f + s2 * 1.4f, mid), solid ? C(col.picked, al) : C(col.accent, al)); }
                TextInStyled(dl, font, menuFill(it.text, [&](const std::string& n) { return MenuValue(n); }), ts, ImVec2(a.x + pad * (it.align == 0 ? 1.6f : 1), a.y), ImVec2(b.x - pad, b.y), it.align,
                       off ? C(col.dim, 0.6f * al) : sel ? C(col.picked, al) : C(col.text, al), TextLook{ it.weight, it.outline, it.outlineColor });
                break; }
            case ScreenItemKind::Options: {
                OptColors oc{ col.accent, col.text, col.picked, col.dim, al };
                optColSel = &screenSel; DrawOptionsBlock(dl, a, b, ts, oc, it.group, 9000 + ii, screenHits, live ? screenSel : -1, 0, false);
                break; }
            case ScreenItemKind::SaveSlots: {   // the save files: a card each (an empty one starts a new game)
                if (it.cards == 1) { SaveCards(dl, font, it, a, b, ts, al, live); break; }
                int n = std::clamp(it.slots, 1, 12); float gap = (b.y - a.y) * 0.03f, cardH = ((b.y - a.y) - gap * (n - 1)) / n;
                for (int k = 1; k <= n; k++) {
                    ImVec2 p0(a.x, a.y + (k - 1) * (cardH + gap)), p1(b.x, p0.y + cardH);
                    MenuHit h{ 0, ImVec4(p0.x, p0.y, p1.x, p1.y), 10, k, MenuAct::None, "" }; screenHits.push_back(h);
                    bool sel = live && (int)screenHits.size() - 1 == screenSel; auto info = slotInfo.find(k); bool used = info != slotInfo.end();
                    if (it.style == 1) {   // Corruption: a box like its buttons - "[ File 1 ]", then where it was saved and how far along (or "New Game")
                        float ff = std::clamp(it.fillFade, 0.f, 1.f); uint32_t fc = sel ? col.picked : col.fill; float fa = sel ? it.pickFill : col.fillAlpha;
                        ImU32 l = C(fc, fa * al), r = C(fc, fa * al * (1 - ff)); dl->AddRectFilledMultiColor(p0, p1, l, r, r, l);
                        if (sel) for (int g = 2; g >= 1; g--) dl->AddRect(ImVec2(p0.x - g * 3.f, p0.y - g * 3.f), ImVec2(p1.x + g * 3.f, p1.y + g * 3.f), C(col.picked, 0.16f * al / g), 0, 2.f, ImDrawFlags_None);
                        dl->AddRect(p0, p1, sel ? C(col.picked, al) : C(col.accent, 0.85f * al), 0, sel ? it.border + 0.5f : it.border, ImDrawFlags_None);
                        float pad = cardH * 0.16f, colW = (p1.x - p0.x) * 0.3f; TextLook lk{ it.weight, it.outline, it.outlineColor };
                        TextInStyled(dl, font, "[ File " + std::to_string(k) + " ]", ts * 1.15f, ImVec2(p0.x + pad, p0.y), ImVec2(p0.x + colW, p1.y), 0, C(col.text, al), lk);
                        if (!used) { TextInStyled(dl, font, "New Game", ts, ImVec2(p0.x + colW, p0.y), ImVec2(p1.x - pad, p1.y), 0, C(col.dim, al), lk); }
                        else {
                            const SaveGame& g = info->second; float mid = (p0.y + p1.y) * 0.5f; ImFont* fb = it.font ? FontOf(2) : font;
                            std::string endG = endingOf(g);
                            TextInStyled(dl, font, !endG.empty() ? "CLEARED  -  " + endG : g.place.empty() ? g.world : g.place + "  -  " + g.world, ts, ImVec2(p0.x + colW, p0.y + cardH * 0.08f), ImVec2(p1.x - pad, mid), 0, C(col.text, al), lk);
                            char line[160]; std::snprintf(line, sizeof line, "%s      Energy %d      %d%%", playTimeText(g.playTime).c_str(), (int)std::lround(g.health), (int)std::lround(g.completion * 100));
                            TextInStyled(dl, fb, line, ts * 0.82f, ImVec2(p0.x + colW, mid), ImVec2(p1.x - pad, p1.y - cardH * 0.08f), 0, C(col.dim, al), lk);
                        }
                        if (eraseArm == k && uiClock - eraseArmT < 3) TextIn(dl, font, "Delete again: erase", ts * 0.8f, ImVec2(p0.x, p0.y), ImVec2(p1.x - pad, p0.y + cardH * 0.4f), 2, IM_COL32(255, 90, 70, (int)(255 * al)));
                        continue;
                    }
                    float rr = cardH * 0.18f;
                    dl->AddRectFilled(p0, p1, sel ? C(col.accent, 0.22f * al) : C(col.fill, col.fillAlpha * al), rr);
                    dl->AddRect(p0, p1, C(col.accent, (sel ? 0.95f : 0.4f) * al), rr, sel ? it.border + 1 : it.border, ImDrawFlags_None);
                    float pad = cardH * 0.18f, colW = (p1.x - p0.x) * 0.28f;
                    TextIn(dl, font, "FILE " + std::to_string(k), ts * 1.25f, ImVec2(p0.x + pad, p0.y), ImVec2(p0.x + colW, p1.y), 0, sel ? C(col.picked, al) : C(col.accent, al));
                    if (!used) { TextIn(dl, font, "Empty  -  a new game", ts, ImVec2(p0.x + colW, p0.y), ImVec2(p1.x - pad, p1.y), 0, C(col.dim, al)); continue; }
                    const SaveGame& g = info->second; float mid = (p0.y + p1.y) * 0.5f;
                    TextIn(dl, font, g.world + (g.place.empty() ? "" : "  -  " + g.place), ts, ImVec2(p0.x + colW, p0.y + cardH * 0.08f), ImVec2(p1.x - pad, mid), 0, C(col.text, al));
                    char line[160]; std::snprintf(line, sizeof line, "Time %s      Energy %d / %d      Items %d%%", playTimeText(g.playTime).c_str(), (int)std::lround(g.health), (int)std::lround(g.maxHealth), (int)std::lround(g.completion * 100));
                    TextIn(dl, font, line, ts * 0.82f, ImVec2(p0.x + colW, mid), ImVec2(p1.x - pad, p1.y - cardH * 0.08f), 0, C(col.dim, al * 1.2f));
                    if (eraseArm == k && uiClock - eraseArmT < 3) TextIn(dl, font, "Delete again: erase", ts * 0.8f, ImVec2(p0.x, p0.y), ImVec2(p1.x - pad, p0.y + cardH * 0.4f), 2, IM_COL32(255, 90, 70, (int)(255 * al)));
                }
                break; }
            case ScreenItemKind::ScanList: {   // the codex: the picked file's scans by category on the left, the picked one's text on the right
                const std::vector<ScanEntry>* list = nullptr;
                auto fi = slotInfo.find(fileMenuSlot); if (fileMenuSlot > 0 && fi != slotInfo.end()) list = &fi->second.scans; else list = &ShownScans().entries;   // (in the editor: every entry, as an example)
                float lw = (b.x - a.x) * 0.36f, rowH = ts * 1.65f, gap = (b.x - a.x) * 0.02f;
                dl->AddRectFilled(a, ImVec2(a.x + lw, b.y), C(col.fill, col.fillAlpha * al)); dl->AddRect(a, ImVec2(a.x + lw, b.y), C(col.accent, 0.5f * al), 0, 1.f, ImDrawFlags_None);
                ImVec2 ra(a.x + lw + gap, a.y), rb = b;
                dl->AddRectFilled(ra, rb, C(col.fill, col.fillAlpha * al)); dl->AddRect(ra, rb, C(col.accent, 0.5f * al), 0, 1.f, ImDrawFlags_None);
                if (list->empty()) { TextIn(dl, font, "Nothing scanned yet.", ts, ImVec2(a.x + ts, a.y + ts * 0.5f), ImVec2(a.x + lw - ts, a.y + rowH), 0, C(col.dim, al)); break; }
                std::vector<std::string> cats; for (const ScanEntry& e : *list) if (std::find(cats.begin(), cats.end(), e.category) == cats.end()) cats.push_back(e.category);
                struct Row { int entry; std::string head; }; std::vector<Row> rows;
                for (const std::string& c : cats) { rows.push_back({ -1, c.empty() ? std::string("OTHER") : c }); for (int e = 0; e < (int)list->size(); e++) if ((*list)[e].category == c) rows.push_back({ e, "" }); }
                codexPick = std::clamp(codexPick, 0, (int)list->size() - 1);
                int pickRow = 0; for (int r = 0; r < (int)rows.size(); r++) if (rows[r].entry == codexPick) pickRow = r;
                float viewH = b.y - a.y - ts, want = pickRow * rowH;   // (keeps the picked one in view)
                if (want - codexScroll > viewH - rowH * 1.5f) codexScroll = want - viewH + rowH * 1.5f; if (want - codexScroll < rowH) codexScroll = std::max(0.f, want - rowH);
                dl->PushClipRect(a, ImVec2(a.x + lw, b.y), true);
                for (int r = 0; r < (int)rows.size(); r++) {
                    float y0 = a.y + ts * 0.5f + r * rowH - codexScroll; if (y0 + rowH < a.y || y0 > b.y) continue;
                    ImVec2 p0(a.x + ts * 0.5f, y0), p1(a.x + lw - ts * 0.5f, y0 + rowH * 0.9f);
                    if (rows[r].entry < 0) { TextIn(dl, font, rows[r].head, ts * 0.8f, p0, p1, 0, C(col.dim, al)); continue; }
                    const ScanEntry& e = (*list)[rows[r].entry];
                    MenuHit h{ 0, ImVec4(p0.x, p0.y, p1.x, p1.y), 11, rows[r].entry, MenuAct::None, "" }; screenHits.push_back(h);
                    bool sel = (live && (int)screenHits.size() - 1 == screenSel) || (!live && rows[r].entry == codexPick); if (sel && live) codexPick = rows[r].entry;
                    if (sel || rows[r].entry == codexPick) { dl->AddRectFilled(p0, p1, C(col.accent, (sel ? 0.25f : 0.12f) * al)); brackets(p0, p1, C(col.accent, al), 1.5f); }
                    TextIn(dl, font, e.name, ts, ImVec2(p0.x + ts * 0.5f, p0.y), p1, 0, e.important ? C(col.accent, al) : C(sel ? col.picked : col.text, al));
                }
                dl->PopClipRect();
                {   // the picked one
                    const ScanEntry& e = (*list)[codexPick]; float pad = ts;
                    TextIn(dl, FontOf(1), e.name, ts * 1.35f, ImVec2(ra.x + pad, ra.y + pad * 0.5f), ImVec2(rb.x - pad, ra.y + pad * 0.5f + ts * 1.8f), 0, C(col.picked, al));
                    TextIn(dl, font, e.category, ts * 0.75f, ImVec2(ra.x + pad, ra.y + pad * 0.5f + ts * 1.7f), ImVec2(rb.x - pad, ra.y + pad * 0.5f + ts * 2.6f), 0, C(col.dim, al));
                    ImFont* tf = FontOf(2); auto measure = [&](const char* p0, const char* p1) { return tf->CalcTextSizeA(ts, FLT_MAX, 0, p0, p1).x; };
                    std::vector<TextLine> lines = wrapText(e.text, rb.x - ra.x - pad * 2, measure); float y = ra.y + pad * 0.5f + ts * 3.2f;
                    for (const TextLine& ln : lines) { if (y + ts > rb.y - pad * 0.5f) break; dl->AddText(tf, ts, ImVec2(ra.x + pad, y), C(col.text, al), e.text.data() + ln.start, e.text.data() + ln.end); y += ts * 1.3f; }
                }
                break; }
            case ScreenItemKind::Credits: {   // the roll: comes up from below, line by line ("# " a heading)
                std::string s = menuFill(it.text, [&](const std::string& n) { return MenuValue(n); });
                std::vector<std::string> lines; { std::stringstream ss(s); std::string l; while (std::getline(ss, l)) lines.push_back(l); }
                float lh = ts * 1.45f, total = 0; for (const std::string& l : lines) total += l.rfind("# ", 0) == 0 ? lh * 1.5f : lh;
                float span = (b.y - a.y) + total, off = (float)std::fmod(screenT * it.speed * H, (double)std::max(1.f, span));
                float y = b.y - off;
                dl->PushClipRect(a, b, true);
                for (const std::string& l : lines) {
                    bool head = l.rfind("# ", 0) == 0; float hh = head ? lh * 1.5f : lh;
                    if (y + hh > a.y && y < b.y) TextInStyled(dl, head && it.font ? FontOf(1) : font, head ? l.substr(2) : l, head ? ts * 1.35f : ts, ImVec2(a.x, y), ImVec2(b.x, y + hh), it.align, head ? C(col.accent, al) : C(col.text, al), TextLook{ it.weight, it.outline, it.outlineColor });
                    y += hh;
                }
                dl->PopClipRect();
                break; }
            case ScreenItemKind::Frame: DrawFrame(dl, it, a, b, al); break;
            case ScreenItemKind::Rings: DrawRings(dl, it, a, b, al); break;
            case ScreenItemKind::Veins: DrawVeins(dl, it, a, b, al); break;
            case ScreenItemKind::CodeCloud: DrawCodeCloud(dl, it, a, b, al); break;
            case ScreenItemKind::Flare: DrawFlare(dl, it, a, b, al); break;
            case ScreenItemKind::Shadow: DrawShadow(dl, it, a, b, al); break;
            case ScreenItemKind::Dust: DrawDust(dl, it, a, b, al); break;
            case ScreenItemKind::Signal: DrawSignal(dl, it, a, b, al); break;
            case ScreenItemKind::TargetLines: DrawTargetLines(dl, it, a, b, al); break;
            case ScreenItemKind::Gallery: DrawGallery(dl, it, a, b, ts, al, live); break;
            case ScreenItemKind::Minimap: DrawScreenMinimap(dl, it, a, b, al); break;
            case ScreenItemKind::Messages: DrawScreenMessages(dl, it, a, b, font, ts, al); break;
            case ScreenItemKind::HudPart: DrawScreenHudPart(dl, it, a, b, al); break;
            case ScreenItemKind::Grid: {   // a terminal's backdrop: faint grid lines drifting up-left, technical drawings in them
                float bw = b.x - a.x, bh = b.y - a.y; if (bw < 4 || bh < 4) break;
                float cell = bh / (float)std::max(2, it.gridCells), off = (float)std::fmod(screenT * it.gridDrift, 4.0) * cell;
                ImU32 l1 = C(col.accent, 0.12f * al), l4 = C(col.accent, 0.26f * al), pc = C(col.accent, 0.34f * al), lab = C(col.dim, 0.75f * al);
                float th = std::max(1.f, H / 1080.f);
                dl->PushClipRect(a, b, true);
                int k = 0; for (float x = a.x - off; x <= b.x; x += cell, k++) dl->AddLine(ImVec2(x, a.y), ImVec2(x, b.y), k % 4 == 0 ? l4 : l1, th);
                k = 0; for (float y = a.y - off; y <= b.y; y += cell, k++) dl->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), k % 4 == 0 ? l4 : l1, th);
                for (const SchemPart& p : gridSchematics(it)) {
                    ImVec2 p0(a.x + p.x0 * bw, a.y + p.y0 * bh), p1(a.x + p.x1 * bw, a.y + p.y1 * bh);
                    switch (p.kind) {
                    case 0: dl->AddRect(p0, p1, pc, 0, th, 0); dl->AddLine(ImVec2(p0.x, p0.y + (p1.y - p0.y) * 0.3f), ImVec2(p1.x, p0.y + (p1.y - p0.y) * 0.3f), pc, th); break;
                    case 1: { float r = std::max(3.f, (p.x1 - p.x0) * bw); dl->AddCircle(p0, r, pc, 40, th); dl->AddCircle(p0, r * 0.55f, pc, 32, th);
                              dl->AddLine(ImVec2(p0.x - r * 1.2f, p0.y), ImVec2(p0.x + r * 1.2f, p0.y), pc, th); dl->AddLine(ImVec2(p0.x, p0.y - r * 1.2f), ImVec2(p0.x, p0.y + r * 1.2f), pc, th); break; }
                    case 2: { float tk = bh * 0.008f; dl->AddLine(ImVec2(p0.x, p0.y), ImVec2(p1.x, p0.y), pc, th); dl->AddLine(ImVec2(p0.x, p0.y - tk), ImVec2(p0.x, p0.y + tk), pc, th);
                              dl->AddLine(ImVec2(p1.x, p0.y - tk), ImVec2(p1.x, p0.y + tk), pc, th); for (int q = 1; q < 8; q++) { float x = p0.x + (p1.x - p0.x) * q / 8; dl->AddLine(ImVec2(x, p0.y), ImVec2(x, p0.y + tk * 0.6f), pc, th); } break; }
                    case 3: { ImVec2 c((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f); float r = (p1.y - p0.y) * 0.35f; dl->AddCircle(c, r, pc, 24, th);
                              dl->AddLine(ImVec2(c.x - r * 1.8f, c.y), ImVec2(c.x - r * 0.5f, c.y), pc, th); dl->AddLine(ImVec2(c.x + r * 0.5f, c.y), ImVec2(c.x + r * 1.8f, c.y), pc, th);
                              dl->AddLine(ImVec2(c.x, c.y - r * 1.8f), ImVec2(c.x, c.y - r * 0.5f), pc, th); dl->AddLine(ImVec2(c.x, c.y + r * 0.5f), ImVec2(c.x, c.y + r * 1.8f), pc, th); break; }
                    default: { ImFont* fb = FontOf(0); float tsz = std::max(7.f, bh * 0.016f); dl->AddText(fb, tsz, p0, lab, p.text.c_str()); break; }
                    }
                }
                dl->PopClipRect();
                break; }
            default: break;
            }
            };
            bool fxKind = (it.kind == ScreenItemKind::Text || it.kind == ScreenItemKind::Image || it.kind == ScreenItemKind::Panel) && it.inFx != 4;   // (Decode: the text itself scrambles)
            if (fxp >= 1 || !fxKind) drawIt(a0, b0, al0);
            else ItemComeIn(dl, it, fxp, a0, b0, al0, drawIt);
            if (it.kind == ScreenItemKind::Text && (it.cursor || it.code)) TextExtras(dl, it, ii, a0, b0, al0, typedEnd, typedH);
        }
        if (live && sc.pointer) DrawPointer(dl, W, H);   // (over everything, through the compositor: it glows with the rest)
        dl->PopTexture(); dl->PopClipRect();
        screenPrevT = screenT; if (live) pickedTip = tipNow;
        if (live) {
            if (optSelTab >= 0) { for (int i = 0; i < (int)screenHits.size(); i++) if (screenHits[i].kind == 6 && screenHits[i].arg == optSelTab) screenSel = i; optSelTab = -1; }
            if (screenSel == -2 || screenSel >= (int)screenHits.size()) { screenSel = -1; for (int i = 0; i < (int)screenHits.size(); i++) if (screenHits[i].kind == 8 || screenHits[i].kind == 10 || screenHits[i].kind == 5 || screenHits[i].kind == 7) { screenSel = i; break; } }
        }
    }

void App::ItemComeIn(ImDrawList* dl, const ScreenItem& it, float p, ImVec2 a, ImVec2 b, float al, const std::function<void(ImVec2, ImVec2, float)>& draw) {
        auto hs = [](uint32_t v) { v ^= v * 0x9E3779B9u; v ^= v >> 15; v *= 0x85EBCA6Bu; v ^= v >> 13; return (v & 0xFFFF) / 65535.f; };
        uint32_t fr = (uint32_t)(screenT * 30) + (uint32_t)(it.showAt * 977);   // (new glitches 30 times a second)
        float w = std::max(1.f, b.x - a.x), h = std::max(1.f, b.y - a.y), pad = h * 0.6f;   // (letters can stick out of their box a little)
        auto clipDraw = [&](ImVec2 c0, ImVec2 c1, float dx, float alpha) { if (c1.x <= c0.x || c1.y <= c0.y) return; dl->PushClipRect(c0, c1, true); draw(ImVec2(a.x + dx, a.y), ImVec2(b.x + dx, b.y), alpha); dl->PopClipRect(); };
        uint32_t ac = it.col.accent; int ar = (ac >> 16) & 255, ag = (ac >> 8) & 255, ab = ac & 255;
        if (it.inFx == 2) {   // glitch: in bands that jump sideways less and less, flickering
            float strength = 1 - p; int bands = 7;
            if (hs(fr * 3 + 11) < 0.3f * strength) return;   // (flickers off)
            for (int i = 0; i < bands; i++) {
                float y0 = a.y - pad + (h + 2 * pad) * i / bands, y1 = a.y - pad + (h + 2 * pad) * (i + 1) / bands;
                float dx = (hs(fr * 7 + i * 13) - 0.5f) * w * 0.14f * strength * (hs(fr + i * 5) < 0.5f ? 1.f : 0.12f);
                clipDraw(ImVec2(a.x - w, y0), ImVec2(b.x + w, y1), dx, al * (0.5f + 0.5f * p));
            }
            return;
        }
        // a scan line goes across (left to right); what it passed shows
        float e = 1 - (1 - p) * (1 - p), sx = a.x - w * 0.04f + w * 1.08f * e;
        clipDraw(ImVec2(a.x - w, a.y - pad), ImVec2(sx, b.y + pad), 0, al);
        if (it.inFx == 1) {   // with glitches: slices of what is coming, jumping about near the line; now and then a ghost of all of it
            float band = w * 0.16f; int n = 6;
            for (int i = 0; i < n; i++) {
                if (hs(fr * 5 + i * 31) < 0.35f) continue;
                float y0 = a.y - pad * 0.3f + (h + pad * 0.6f) * i / n, y1 = a.y - pad * 0.3f + (h + pad * 0.6f) * (i + 1) / n;
                float dx = (hs(fr * 9 + i * 17) - 0.5f) * band * 1.5f, x0 = sx - band * hs(fr * 3 + i * 7), x1 = sx + band * (0.3f + hs(fr * 11 + i * 3));
                clipDraw(ImVec2(x0, y0), ImVec2(x1, y1), dx, al * 0.8f);
            }
            if (hs(fr * 13 + 5) < 0.14f) clipDraw(ImVec2(a.x - w, a.y - pad), ImVec2(b.x + w, b.y + pad), (hs(fr * 17) - 0.5f) * w * 0.04f, al * 0.28f);
            for (int i = 0; i < 3; i++) if (hs(fr * 23 + i) < 0.5f) { float y = a.y + h * hs(fr * 19 + i * 7); dl->AddLine(ImVec2(a.x - w * 0.12f, y), ImVec2(sx, y), IM_COL32(ar, ag, ab, (int)(80 * al)), 1.f); }
        }
        float la = al * (p < 0.85f ? 1.f : (1 - p) / 0.15f);   // (the line fades as it reaches the end)
        for (int g = 3; g >= 1; g--) dl->AddRectFilled(ImVec2(sx - g * 3.f, a.y - pad * 0.5f), ImVec2(sx + g * 3.f, b.y + pad * 0.5f), IM_COL32(ar, ag, ab, (int)(34 * la)));
        dl->AddLine(ImVec2(sx, a.y - pad * 0.65f), ImVec2(sx, b.y + pad * 0.65f), IM_COL32(std::min(255, ar + 60), std::min(255, ag + 60), std::min(255, ab + 60), (int)(255 * la)), 2.f);
    }

void App::TextExtras(ImDrawList* dl, const ScreenItem& it, int ii, ImVec2 a, ImVec2 b, float al, ImVec2 typedEnd, float ts) {
        if (typedEnd.x < 0 || ts <= 0) return;
        auto C = [&](uint32_t c, float k) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(std::clamp(k, 0.f, 1.f) * 255)); };
        std::string s = menuFill(it.text, [&](const std::string& n) { return MenuValue(n); });
        size_t n = it.typeSpeed > 0 ? typedBytes(s, it, screenT) : s.size(); bool typing = n < s.size();
        float fr = s.empty() ? 1.f : (float)n / s.size();
        if (it.cursor && (typing || std::fmod(screenT * 1.6, 1.0) < 0.55)) dl->AddRectFilled(ImVec2(typedEnd.x + ts * 0.08f, typedEnd.y + ts * 0.04f), ImVec2(typedEnd.x + ts * 0.21f, typedEnd.y + ts * 1.02f), C(it.col.text, al));
        if (!it.code) return;
        ImFont* font = FontOf(it.font); CodeBits cb = codeBits(it.text);
        auto part = [&](const std::string& t) { return t.substr(0, (size_t)std::lround(t.size() * std::min(1.f, fr * 1.4f))); };
        float lw = font->CalcTextSizeA(ts, FLT_MAX, 0, s.c_str()).x, xs = it.align == 0 ? a.x : it.align == 2 ? b.x - lw : (a.x + b.x - lw) * 0.5f, y = typedEnd.y;
        std::string tag = part(cb.tag), top = part(cb.top), bot = part(cb.bottom);
        float tw = font->CalcTextSizeA(ts * 0.62f, FLT_MAX, 0, cb.tag.c_str()).x;
        dl->AddText(font, ts * 0.62f, ImVec2(xs - tw - ts * 0.4f, y + ts * 0.32f), C(it.col.dim, al * 0.9f), tag.c_str());
        dl->AddText(font, ts * 0.3f, ImVec2(xs + ts * 0.15f, y - ts * 0.36f), C(it.col.dim, al * 0.8f), top.c_str());
        dl->AddText(font, ts * 0.28f, ImVec2(xs - tw * 0.6f, y + ts * 1.06f), C(it.col.dim, al * 0.75f), bot.c_str());
        (void)ii;
    }

int App::ScreenHitAt(ImVec2 m, ImVec2* px) const {
        if (px) *px = m;
        for (int i = 0; i < (int)screenHits.size(); i++) { const MenuHit& h = screenHits[i]; if (!h.hidden && m.x >= h.r.x && m.x <= h.r.z && m.y >= h.r.y && m.y <= h.r.w) return i; }
        return -1;
    }

void App::PlaceScreenCamera(const mc::Screen& sc) {   // a world background: look through its camera object (or from the spawn point)
        const ScreenBg& bg = sc.bg;
        for (const WorldObject& o : objects) if (!bg.camera.empty() && o.name == bg.camera) {
            player.flying = true; player.ball = false; player.feet = o.pos + V3{ 0, bg.height - player.eyeH, 0 };
            player.yaw = o.yaw * 3.14159265358979 / 180; player.pitch = bg.tilt * 3.14159265358979 / 180; return;
        }
        player.flying = true; player.feet = (info.hasSpawn ? info.spawn : player.feet) + V3{ 0, bg.height, 0 }; player.yaw = info.hasSpawn ? info.spawnYaw : player.yaw; player.pitch = bg.tilt * 3.14159265358979 / 180;
    }

void App::ShowScreen(int idx, bool remember) {
        SlowTimer st{ this, "showing a screen (" + std::to_string(idx) + ")" };
        diveOn = false;
        if (idx < 0 || idx >= (int)screens.screens.size()) return;
        if (remember && curScreen >= 0 && curScreen != idx) screenBack.push_back(curScreen);
        curScreen = idx; screenT = 0; screenPrevT = -1; screenSel = -2; bindCapture = -1; RefreshSlots(); typed.clear(); appeared.clear(); galleryPick = 0;
        mc::Screen& sc = screens.screens[idx];
        if ((sc.role == ScreenRole::ItemGet || sc.role == ScreenRole::GameSaved || sc.role == ScreenRole::Coordinates) && sc.musicMode == 1 && !sc.music.empty()) { StopSounds(TAG_FANFARE); PlaySoundIn(SND_MUSIC, sc.music, 1.f, nullptr, TAG_FANFARE, false); }   // (the pop-up's "music" is a jingle: once, not looping; the game's music ducks meanwhile)
        else if (sc.musicMode == 1 && !sc.music.empty()) PlayMusic(sc.music, sc.musicFade); else if (sc.musicMode == 2) StopMusic(sc.musicFade);
        if (!playMode && sc.bg.kind == BgKind::World) {   // (only outside play: while playing, the game stays where it is)
            if (!sc.bg.world.empty() && sc.bg.world != CurrentWorld() && std::find(worldList.begin(), worldList.end(), sc.bg.world) != worldList.end()) {
                travelling = true; SaveWorld(); OpenWorld(sc.bg.world); travelling = false;
            }
            PlaceScreenCamera(sc);
        }
        if (playMode) { paused = true; Capture(false); }
    }

void App::PlayFromMenu() {   // F6: the game as a player starts it, from the main menu
        if (screen != Screen::Game || playMode) return;
        int first = screens.byRole(ScreenRole::Intro);   // a splash / intro first, if the game has one; else the main menu; else the save files
        if (first < 0) first = screens.byRole(ScreenRole::MainMenu);
        if (first < 0) first = screens.byRole(ScreenRole::Files);
        if (first < 0) { if (!gameOnly) Toast("There is no splash, main menu or Files screen yet (Screens editor): playing right away"); StartPlay(); return; }
        menuSession = true; menuEditorWorld = CurrentWorld(); menuEditorCam = player; plainView = true; editorOpen = false;
        Capture(false); ShowScreen(first, false);
    }

void App::LeaveMenuSession() {   // back to the editor, as it was
        if (gameOnly) { PostMessageA(hwnd, WM_CLOSE, 0, 0); return; }   // (a built game: Quit quits)
        if (playMode) StopPlay();
        CloseScreens(); menuSession = false; plainView = false; StopMusic(0.4f);
        if (!menuEditorWorld.empty() && menuEditorWorld != CurrentWorld()) { travelling = true; SaveWorld(); OpenWorld(menuEditorWorld); travelling = false; }
        player = menuEditorCam; player.ball = false; Capture(false);
        Toast("Back in the editor");
    }

void App::BackToMainMenu() {
        if (playMode) StopPlay();
        int mm = screens.byRole(ScreenRole::MainMenu);
        if (mm < 0) mm = screens.byRole(ScreenRole::Intro);   // (no main menu: back to the title)
        if (mm < 0) mm = screens.byRole(ScreenRole::Files);
        if (!menuSession || mm < 0) { CloseScreens(); if (menuSession) LeaveMenuSession(); return; }
        CloseScreens(); plainView = true; ShowScreen(mm, false);
    }

void App::ScreenAction(ScreenAct a, const std::string& target) {
        switch (a) {
        case ScreenAct::NewGame: case ScreenAct::Files: {   // the Files screen picks the file (an empty one: a new game); without one: File 1
            int f = screens.byRole(ScreenRole::Files);
            if (f >= 0) ShowScreen(f, true); else if (a == ScreenAct::NewGame) BeginStart(1, false);
            break; }
        case ScreenAct::Continue: {   // the newest file (on the death screen: this file's last save)
            RefreshSlots(); int k = playMode && curSlot >= 0 ? curSlot : NewestSlot();
            if (playMode && curSlot == 0) { SaveGame g; if (loadGame(SlotDir(0), g)) { BeginStart(0, true); break; } }
            if (k > 0 && slotInfo.count(k)) BeginStart(k, true); else Toast("No saved game yet");
            break; }
        case ScreenAct::Options: { int o = screens.byRole(ScreenRole::Options); if (o >= 0) ShowScreen(o, true); else showSettings = true; break; }
        case ScreenAct::Credits: { int c = screens.byRole(ScreenRole::Credits); if (c >= 0) ShowScreen(c, true); break; }
        case ScreenAct::GoTo: { int i = screens.find(target); if (i >= 0) ShowScreen(i, true); else Toast("No screen called " + target); break; }
        case ScreenAct::Back: ScreenBack(); break;
        case ScreenAct::Title: {   // the splash at its end: the title, waiting for start (pressing start goes on from there again)
            int t = screens.byRole(ScreenRole::Intro); if (t < 0) { Toast("There is no splash (title) screen"); break; }
            screenBack.clear(); ShowScreen(t, false);
            const mc::Screen& s = screens.screens[t]; if (s.duration > 0) screenT = screenPrevT = s.pressStart ? s.duration : std::max(0.f, s.duration - 0.01f);
            break; }
        case ScreenAct::PlayFile: if (fileMenuSlot > 0) BeginStart(fileMenuSlot, slotInfo.count(fileMenuSlot) > 0); else Toast("Pick a file first (the Files screen)"); break;
        case ScreenAct::Codex: { int c = screens.byRole(ScreenRole::Codex); if (c >= 0) { codexPick = 0; codexScroll = 0; ShowScreen(c, true); } else Toast("There is no Codex screen yet (Screens editor)"); break; }
        case ScreenAct::Retry:   // the death screen: back at the last checkpoint
            CloseScreens(); if (playMode) { play.start(player, playRules, playSpawn, playYaw); paused = false; Capture(true); } break;
        case ScreenAct::MainMenu: BackToMainMenu(); break;
        case ScreenAct::Quit: if (menuSession) LeaveMenuSession(); else if (playMode) StopPlay(); else CloseScreens(); break;
        default: break;
        }
    }

void App::ScreenBack() {
        PlayUi(2); StopSounds(TAG_FANFARE);
        if (!screenBack.empty()) { int p = screenBack.back(); screenBack.pop_back(); ShowScreen(p, false); return; }
        if (playMode) { CloseScreens(); paused = false; Capture(true); }   // (a screen opened while playing: back to the game)
    }

void App::ScreenInput() {   // keys and the mouse on the shown screen
        if (!CurScreen() || startOn || diveOn) return;   // (starting a file: nothing until the game is there; diving into the planet: wait for it)
        mc::Screen* sc = CurScreen(); bool timed = sc->duration > 0 || sc->untilVideoEnds;
        if (sc->role == ScreenRole::ItemGet || sc->role == ScreenRole::GameSaved || sc->role == ScreenRole::Coordinates) { ItemGetInput(); return; }   // the item pop-up: a button closes it (after its hold time)
        if (timed && (sc->skippable || (sc->pressStart && screenT >= sc->duration)) && screenT > 0.35 && bindCapture < 0) {   // a splash / intro: any key or click goes on (press start: at its end, always)
            for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; k++) if (k != ImGuiKey_F5 && ImGui::IsKeyPressed((ImGuiKey)k, false)) {
                if (sc->pressStart && screenT < sc->duration) { screenT = screenPrevT = sc->duration; return; }   // (press start: a key before the end skips to it - the title, waiting)
                if (sc->pressStart && sc->dive > 0 && sc->bg.kind == BgKind::Space) {   // (first the dive into the planet - toward its impact point, if it shows one)
                    diveOn = true; diveT = 0; diveAimX = diveAimY = -1; float ax, ay; if (ImpactOnScreen(*sc, screenT, (float)cw / std::max(1, ch), ax, ay)) { diveAimX = ax; diveAimY = ay; }
                    PlayUi(1); return;
                }
                ScreenNext(); return;
            }
        }
        int before = screenSel;
        {   // a gallery: left / right flip its pictures (unless an option or a file card is picked: those use them)
            bool gal = false; for (const ScreenItem& i : sc->items) gal |= i.kind == ScreenItemKind::Gallery;
            int k = screenSel >= 0 && screenSel < (int)screenHits.size() ? screenHits[screenSel].kind : -1;
            if (gal && (k < 5 || k > 7) && k != 10) {
                int d = (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_A)) ? -1 : (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_D)) ? 1 : 0;
                if (d) { galleryPick += d; PlayUi(0); }
            }
        }
        MenuControl(screenHits, screenSel, [&](ImVec2 m, int* pane, ImVec2* px) { if (pane) *pane = 0; return ScreenHitAt(m, px); },
                    [&](const MenuHit& h) {
                        if (h.kind == 9) { Toast("No saved game yet"); return; }
                        bool starts = (h.kind == 10 || (h.kind == 8 && ((ScreenAct)h.arg == ScreenAct::Continue || ((ScreenAct)h.arg == ScreenAct::NewGame && screens.byRole(ScreenRole::Files) < 0)))) && !screens.startSound.empty();
                        if (!starts) PlayUi(h.kind == 8 && (ScreenAct)h.arg == ScreenAct::Back ? 2 : 1);   // (starting a file has its own sound)
                        if (h.trans >= 0 && h.trans < (int)screenTrans.size()) { pendingTrans = screenTrans[h.trans]; pendingTransSet = true; }   // (the button's own transition)
                        if (h.kind == 8) ScreenAction((ScreenAct)h.arg, h.target); else if (h.kind == 10) SlotPicked(h.arg); else if (h.kind == 11) codexPick = h.arg; else if (h.kind == 12) galleryPick += h.arg; }, false);
        if (screenSel != before && before >= 0 && screenSel >= 0) PlayUi(0);
        if (screenSel >= 0 && screenSel < (int)screenHits.size() && screenHits[screenSel].kind == 10 && (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace))) SlotErase(screenHits[screenSel].arg);
    }

void App::ScreenNext() {   // a splash / intro is over: its next screen (or the main menu; after a new game's intro: the game)
        mc::Screen* sc = CurScreen(); if (!sc) return;
        if (inNewGameIntro && (sc->next.empty() || screens.find(sc->next) < 0)) { int sl = pendingSlot > 0 ? pendingSlot : 1; pendingSlot = 0; StartSlot(sl); blackIn = 1; return; }
        int idx = sc->next.empty() ? -1 : screens.find(sc->next);
        if (idx < 0 || idx == curScreen) idx = screens.byRole(ScreenRole::MainMenu);
        if (idx < 0 || idx == curScreen) idx = screens.byRole(ScreenRole::Files);   // (a game without a main menu: the save files)
        if (idx < 0) { if (menuSession) LeaveMenuSession(); else CloseScreens(); return; }
        screenBack.clear(); ShowScreen(idx, false);
    }

void App::UpdateScreens(double dt) {
        mc::Screen* sc = CurScreen(); if (!sc) return;
        screenT += dt;
        if (diveOn) { diveT += dt; if (diveT >= sc->dive) { diveOn = false; ScreenNext(); } return; }   // (diving into the planet: then the next screen)
        if (sc->duration > 0 && screenT >= sc->duration && !sc->pressStart) { ScreenNext(); return; }   // (press start: it waits there for a key)
        if (sc->untilVideoEnds && sc->bg.kind == BgKind::Video && screenT > 0.5) {
            auto it = vids.find(sc->bg.file); if (it == vids.end() || !it->second || it->second->failed || (it->second->v.done() && !sc->bg.loop)) { ScreenNext(); return; }
        }
        if (!playMode && sc->bg.kind == BgKind::World && sc->bg.turn != 0) player.yaw += sc->bg.turn * dt * 3.14159265358979 / 180;   // the view turns slowly
        // dying while playing: the death screen (if the game has one)
    }

App::DeathFx App::DeathNow() const {
        DeathFx f; const PlayerRules& r = game.player;
        if (!playMode || !play.dead() || !r.deathFx) return f;
        float t = (float)play.deadFor, h = std::max(0.f, r.deathHit), s = std::max(0.f, r.deathStatic), d = std::max(0.f, r.deathShutdown), o = std::max(0.f, r.deathOff);
        auto sm = [](float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); };
        float amt = std::clamp(r.deathStaticAmount, 0.f, 2.f);
        if (t < h) { f.slow = r.deathSlowMo ? 0.3f : 1.f; f.stat = 0.35f * amt * (t / std::max(h, 1e-3f)); f.hudGlitch = 0.3f; return f; }
        t -= h;
        if (t < s) { float k = t / std::max(s, 1e-3f); f.stat = amt * (0.35f + 0.65f * sm(k)); f.statPhase = k; f.hudGlitch = 1; return f; }
        t -= s; f.hud = 0;
        if (t < d) { float m = sm(t / std::max(d, 1e-3f)); f.stat = amt * (1 - m) * 0.7f; f.shut = m; if (r.deathDrop) { f.drop = m; f.roll = m; } return f; }
        t -= d; f.shut = 1; if (r.deathDrop) { f.drop = 1; f.roll = 1; }
        float q = std::clamp(t / std::max(o, 1e-3f), 0.f, 1.f);
        if (r.deathTvOff && o > 0) f.tv = q; else f.black = q;
        if (t >= o) { f.tv = r.deathTvOff ? 1.f : 0.f; f.black = 1; }
        return f;
    }

float App::DeathHudAlpha(const HudElement& e) const {   // the HUD dying: each element flickers and drops out at its own moment during the static
        DeathFx f = DeathNow(); if (f.hud <= 0) return 0; if (f.statPhase < 0) return f.hudGlitch > 0 && std::fmod(animTime * 23, 1.0) < 0.15 ? 0.4f : 1.f;
        uint32_t hsh = 2166136261u; for (char ch : e.name) hsh = (hsh ^ (uint8_t)ch) * 16777619u; hsh ^= (uint32_t)(e.x * 1000) * 2654435761u ^ (uint32_t)(e.y * 1000) * 40503u;
        float at = 0.15f + 0.8f * ((hsh >> 8) % 1000) / 1000.f;   // when it goes
        if (f.statPhase >= at) return 0;
        if (f.statPhase > at - 0.25f) return std::fmod(animTime * (17 + (hsh % 13)), 1.0) < 0.5 ? 1.f : 0.f;   // flickering before it goes
        return 1;
    }

void App::UpdateDeathSounds() {
        const PlayerRules& r = game.player; DeathFx f = DeathNow();
        int phase = !playMode || !play.dead() || !r.deathFx ? -1 : f.statPhase >= 0 ? 1 : f.hud > 0 ? 0 : f.tv > 0 || f.black > 0 ? 3 : 2;
        if (phase != deathPhaseWas) {
            if (phase == 1 && !playerSounds.deathStatic.empty()) { if (const SoundUse* u = playerSounds.deathStatic.pick(soundSeed)) { deathStaticUse = *u; deathStaticVoice = PlaySoundIn(SND_MENUS, deathStaticUse, 0.02f, nullptr, TAG_DEATHSTATIC, true); } }
            if (phase == 2 && !playerSounds.deathPowerDown.empty()) { if (const SoundUse* u = playerSounds.deathPowerDown.pick(soundSeed)) { powerUse = *u; powerVoice = PlaySoundIn(SND_MENUS, powerUse, 1, nullptr, TAG_POWERDOWN); } }
            if (phase == 3 && deathPhaseWas == 2) GameSnd(&PlayerSounds::deathOff);
            if (phase < 0 || phase == 3) { if (deathStaticVoice) StopSounds(TAG_DEATHSTATIC); deathStaticVoice = nullptr; }
            if (phase < 0) { if (powerVoice) StopSounds(TAG_POWERDOWN); powerVoice = nullptr; }
            deathPhaseWas = phase;
        }
        if (deathStaticVoice) deathStaticVoice->SetVolume(deathStaticUse.volume * std::clamp(f.stat, 0.f, 1.5f) * CatVolume(SND_MENUS));
        if (powerVoice && phase == 2) powerVoice->SetFrequencyRatio(std::clamp(powerUse.pitch * (1 - 0.5f * std::clamp(playerSounds.powerDownFall, 0.f, 1.f) * f.shut), 0.1f, 4.f));
    }

void App::DeathSkip() {   // any button after the first moment: straight to the end
        const PlayerRules& r = game.player;
        if (!playMode || !play.dead() || !r.deathFx || !r.deathSkip || paused) { deathSkipHeld = true; return; }
        if (play.deadFor < r.deathHit + 0.6) { deathSkipHeld = ActDown(Act::Jump) || ActDown(Act::Fire) || Down(VK_SPACE) || Down(VK_RETURN); return; }
        bool any = GetForegroundWindow() == hwnd && (ActDown(Act::Jump) || ActDown(Act::Fire) || Down(VK_SPACE) || Down(VK_RETURN));
        if (any && !deathSkipHeld) play.deadFor = std::max(play.deadFor, (double)r.deathLength());   // (a new press: not the trigger still held from before)
        deathSkipHeld = any;
    }

void App::CheckDeathScreen() {
        if (!playMode || curScreen >= 0 || !play.dead()) return;
        int d = screens.byRole(ScreenRole::Death); if (d < 0) return;
        if (play.deadFor < (game.player.deathFx ? game.player.deathLength() : std::min(0.6, game.player.respawnDelay * 0.5))) return;   // (after the death sequence, or a moment to see what happened)
        ShowScreen(d, false);
    }

int App::NewestSlot() const { int best = 0; int64_t at = -1; for (auto& kv : slotInfo) if (kv.first <= SlotCount() && kv.second.savedAt > at) { at = kv.second.savedAt; best = kv.first; } return best; }

float App::Completion(int* found, int* total) {
        takenByWorld[CurrentWorld()] = inv.taken;
        int f = 0, t = 0;
        for (const std::string& w : worldList) {
            std::vector<WorldObject> os; if (w == CurrentWorld()) os = objects; else loadObjects(WorldsDir() + "/" + w + "/objects.txt", os);
            auto tk = takenByWorld.find(w);
            for (const WorldObject& o : os) if (o.kind == ObjKind::Pickup && o.pickup.type != PickupType::Health) {
                t++; if (tk != takenByWorld.end()) { auto it = tk->second.find(o.id); if (it != tk->second.end() && it->second < 0) f++; }
            }
        }
        if (found) *found = f; if (total) *total = t;
        return t > 0 ? (float)f / t : 0.f;
    }

std::string App::SaveText(const WorldObject* st) {   // what it says under the title: the station's own, or what it filled up
        if (st && !st->save.text.empty()) return st->save.text;
        bool e = !st || st->save.energy, a = !st || st->save.ammo;
        return e && a ? "All energy and ammo have been restored." : e ? "All energy has been restored." : a ? "All ammo has been restored." : "";
    }

void App::RefillAmmo() {
        if (!weapons.missileCounter.empty() && !weapons.missileTypes.empty()) inv.counts[weapons.missileCounter] = MissileMax();
        for (const ItemDef& d : items.items) if (d.used && d.type == ItemType::PowerBomb && ItemHave(d.name) > 0) { inv.counts[items.powerBombCounter] = PowerBombMax(); break; }
    }

void App::ShowSaved(const WorldObject* st) {   // "Game Saved!": the pop-up screen made for it, else a banner over everything (a menu open too)
        int scr = screens.byRole(ScreenRole::GameSaved);
        if (scr >= 0) { itemGetKeyPrev = true; ShowScreen(scr, false); return; }
        savedBannerAt = animTime; savedBannerTitle = SaveTitle(st); savedBannerText = SaveText(st);
    }

void App::DrawSavedBanner(ImDrawList* dl) {
        double t = animTime - savedBannerAt; if (t < 0 || t > 3.2 || !playMode) return;
        float a = (float)std::clamp(std::min(t / 0.25, (3.2 - t) / 0.5), 0.0, 1.0), ui = settings.uiScale;
        ImFont* f = ImGui::GetFont(); float fsBig = ImGui::GetFontSize() * 1.6f, fsSmall = ImGui::GetFontSize();
        ImVec2 t1 = f->CalcTextSizeA(fsBig, FLT_MAX, 0, savedBannerTitle.c_str()), t2 = savedBannerText.empty() ? ImVec2(0, 0) : f->CalcTextSizeA(fsSmall, FLT_MAX, 0, savedBannerText.c_str());
        float w = std::max(t1.x, t2.x) + 48 * ui, h = t1.y + (t2.y > 0 ? t2.y + 8 * ui : 0) + 28 * ui, cx = (float)cw * 0.5f, y0 = (float)ch * 0.18f;
        ImVec2 a0(cx - w * 0.5f, y0), a1(cx + w * 0.5f, y0 + h);
        dl->AddRectFilled(a0, a1, IM_COL32(6, 20, 30, (int)(200 * a)), 6 * ui); dl->AddRect(a0, a1, IM_COL32(110, 220, 255, (int)(220 * a)), 6 * ui, 1.5f * ui, 0);
        dl->AddText(f, fsBig, ImVec2(cx - t1.x * 0.5f, y0 + 14 * ui), IM_COL32(150, 235, 255, (int)(255 * a)), savedBannerTitle.c_str());
        if (t2.y > 0) dl->AddText(f, fsSmall, ImVec2(cx - t2.x * 0.5f, y0 + 14 * ui + t1.y + 8 * ui), IM_COL32(220, 240, 250, (int)(235 * a)), savedBannerText.c_str());
    }

void App::UseSaveStation(const WorldObject& st) {   // fills you up; you stand in its middle, its animation plays, then the game saves ("Game Saved!")
        if (st.save.energy) play.health = playRules.maxHealth;
        if (st.save.ammo) RefillAmmo();
        saveStationId = st.id;
        if (st.save.ask) { savePrompt = true; paused = true; menuSel = -2; Capture(false); return; }   // the old way: a Yes / No question first
        player.feet.x = st.pos.x; player.feet.z = st.pos.z; player.vel = { 0, 0, 0 }; player.dashT = 0;   // into the middle of the station
        saveSeqId = st.id; saveSeqT = 0; StartSaveAnim(st);
    }

void App::UpdateSaveSequence(double dt) {
        if (!saveSeqId) return;
        if (!playMode || play.dead()) { saveSeqId = 0; return; }
        if (const WorldObject* st = ObjById(saveSeqId)) { player.feet.x = st->pos.x; player.feet.z = st->pos.z; }   // (stays in the middle)
        player.vel.x = player.vel.z = 0;
        saveSeqT += (float)dt;
        if (saveAnimId || saveSeqT < 0.5f) return;   // the animation (or a short moment without one)
        saveSeqId = 0;
        bool ok = WriteSave(true); if (ok) { GameSnd(&PlayerSounds::saved); ShowSaved(ObjById(saveStationId)); }
    }

int App::SaveClipOf(const WorldObject& st) {   // which of its model's animations: the one picked, or one called "save" (or its only one)
        if (st.save.anim == "-") return -1;
        auto mi = meshModels.find(st.model); if (mi == meshModels.end() || mi->second.clips.empty()) return -1;
        if (!st.save.anim.empty()) return mi->second.findClip(st.save.anim);
        for (int i = 0; i < (int)mi->second.clips.size(); i++) if (Lower(mi->second.clips[i].name).find("save") != std::string::npos) return i;
        return mi->second.clips.size() == 1 ? 0 : -1;
    }

void App::StartSaveAnim(const WorldObject& st) {
        int c = SaveClipOf(st); if (c < 0) return;
        const MeshModel& m = meshModels[st.model]; float len = m.clips[c].length / std::max(0.01f, ClipSpeed(st.model, c));
        if (len <= 0.01f) return;
        saveAnimId = st.id; saveAnimClip = c; saveAnimT = 0; saveAnimLen = len;
    }

void App::UpdateSaveAnim(double dt) {
        if (!saveAnimId) return;
        const WorldObject* st = ObjById(saveAnimId); auto mi = st ? meshModels.find(st->model) : meshModels.end();
        if (!st || mi == meshModels.end() || saveAnimClip < 0 || saveAnimClip >= (int)mi->second.clips.size() || !playMode) { if (saveAnimId) doorGpu.erase(saveAnimId); saveAnimId = 0; return; }
        saveAnimT += (float)dt;
        if (saveAnimT >= saveAnimLen) { doorGpu.erase(saveAnimId); saveAnimId = 0; return; }   // done: back as it was, you can move
        PartPose p = mi->second.pose(saveAnimClip, saveAnimT * ClipSpeed(st->model, saveAnimClip));
        ModelGpu& g = doorGpu[saveAnimId]; UploadMeshVerts(g, mi->second, mi->second.posedFrom(p)); g.mesh = true; g.tex = GpuModel(st->model).tex;
    }

MenuPane App::SavePromptPane() {
        MenuPane p; p.name = "Save"; p.pos = { 0, -0.04, 0.85 }; p.width = 0.82f; p.height = 0.4f; p.bendX = 0.3f; p.bendY = 0.12f; p.color = 0xFFC85A; p.backing = 0.7f;
        auto text = [&](const std::string& t, float y, float h, float size, float al) { MenuItem i; i.kind = MenuKind::Text; i.text = t; i.x = 0.06f; i.y = y; i.w = 0.88f; i.h = h; i.textSize = size; i.alpha = al; i.color = 0xFFE6B0; p.items.push_back(i); };
        text("SAVE STATION", 0.08f, 0.16f, 54, 1);
        std::string file = curSlot > 0 ? "File " + std::to_string(curSlot) : "the editor's test file";
        text("Energy restored. Save your progress to " + file + "?", 0.3f, 0.14f, 30, 0.8f);
        auto button = [&](const char* t, float x, const char* tg) { MenuItem i; i.kind = MenuKind::Button; i.text = t; i.x = x; i.y = 0.58f; i.w = 0.36f; i.h = 0.24f; i.textSize = 42; i.color = 0xFFC85A; i.target = tg; p.items.push_back(i); };
        button("Yes", 0.1f, "save:yes"); button("No", 0.54f, "save:no");
        return p;
    }

bool App::WriteSave(bool quiet) {   // quiet: no "Saved" note (the "Game Saved!" pop-up says it)
        const WorldObject* st = nullptr; for (const WorldObject& o : objects) if (o.id == saveStationId) st = &o;
        if (curSlot < 0) curSlot = 0;
        SaveGame g; int found = 0, total = 0;
        g.world = CurrentWorld(); g.place = st ? st->name : quickSaving ? "Quick save" : "Save Station"; g.playTime = playTime; g.completion = Completion(&found, &total);
        g.health = play.health; g.maxHealth = playRules.maxHealth; g.savedAt = (int64_t)std::time(nullptr);
        g.pos = player.feet; g.yaw = player.yaw;
        g.keys = inv.keys; g.counts = inv.counts;
        for (auto& w : takenByWorld) for (auto& t : w.second) if (t.second < 0) g.taken[w.first].insert(t.first);
        g.beam = weapState.current; g.missile = weapState.missile; g.visor = visor;
        g.scans = scanLog.entries; g.enemyGone = enemyGone; g.doorsOpened = doorsOpened; g.zonesCleared = zonesCleared; g.stationsUsed = stationsUsed; g.flags = evRun.flags;
        g.sitesOpen = sitesOpen; g.sitesClosed = sitesClosed; g.sitesVisited = sitesVisited;
        for (auto& m : seenMaps) g.maps.push_back(m.first);
        worldMem[CurrentWorld()] = CaptureMemory(); g.memory = worldMem;
        std::string dir = SlotDir(curSlot);
        if (!saveGame(dir, g)) { Toast("Could not save"); return false; }
        for (int i = 0; i < (int)g.maps.size(); i++) saveSeenMap(dir + "/map_" + std::to_string(i) + ".bin", seenMaps[g.maps[i]]);
        RefreshSlots();
        if (!quiet || curSlot <= 0) Toast(curSlot > 0 ? "Saved to File " + std::to_string(curSlot) : "Saved (the editor's test file: play from the main menu, F6, for real files)");
        return true;
    }

void App::GoToWorld(const std::string& w) {
        if (!w.empty() && w != CurrentWorld() && std::find(worldList.begin(), worldList.end(), w) != worldList.end()) { travelling = true; SaveWorld(); OpenWorld(w); travelling = false; }
    }

void App::StartSlot(int slot) {   // a new game in this file
        if (playMode) StopPlay();
        CloseScreens(); plainView = false;
        GoToWorld(!game.startWorld.empty() ? game.startWorld : menuEditorWorld);
        player.flying = false; StartPlay(true);
        curSlot = slot; playTime = 0;
        for (const Cutscene& c : cutscenes) if (c.onNewGame) { cutAfterLoad = c.name; break; }   // the new game's cutscene (once the world is loaded)
        Toast("A new game in File " + std::to_string(slot));
        SpawnFanfare();
    }

bool App::LoadSlot(int slot) {   // go on from where this file was saved
        SaveGame g; std::string dir = SlotDir(slot);
        if (!loadGame(dir, g)) { Toast("File " + std::to_string(slot) + " could not be read"); return false; }
        if (playMode) StopPlay();   // (from the death screen: start clean)
        CloseScreens(); plainView = false;
        GoToWorld(g.world);
        worldMem = g.memory;   // (StartPlay's events see it: this world as it was left)
        player.flying = false; StartPlay(true);
        curSlot = slot; playTime = g.playTime;
        inv.keys = g.keys; inv.counts = g.counts;
        takenByWorld.clear(); for (auto& w : g.taken) for (uint32_t id : w.second) takenByWorld[w.first][id] = -1;
        inv.taken = takenByWorld[CurrentWorld()];
        UpdateItemRules(); play.health = std::clamp(g.health > 0 ? g.health : playRules.maxHealth, 1.f, playRules.maxHealth);
        weapState.current = std::clamp(g.beam, 0, std::max(0, (int)weapons.beams.size() - 1)); weapState.missile = std::clamp(g.missile, 0, std::max(0, (int)weapons.missileTypes.size() - 1));
        visor = std::clamp(g.visor, 0, VISORS - 1);
        scanLog.entries = g.scans; enemyGone = g.enemyGone; doorsOpened = g.doorsOpened; zonesCleared = g.zonesCleared; stationsUsed = g.stationsUsed; evRun.flags.insert(g.flags.begin(), g.flags.end());
        sitesOpen = g.sitesOpen; sitesClosed = g.sitesClosed; sitesVisited = g.sitesVisited;
        seenMaps.clear(); mapGpu.clear(); mapGpuWorld.clear();
        for (int i = 0; i < (int)g.maps.size(); i++) { SeenMap m; if (loadSeenMap(dir + "/map_" + std::to_string(i) + ".bin", m)) seenMaps[g.maps[i]] = m; }
        player.feet = g.pos; player.yaw = g.yaw; player.pitch = 0; player.vel = { 0, 0, 0 }; playSpawn = g.pos; playYaw = g.yaw;
        enemyRt.clear();
        Toast("File " + std::to_string(slot) + ": " + g.place);
        SpawnFanfare();
        return true;
    }

void App::SlotPicked(int slot) {   // a file picked: its menu (if the game has one), else straight in
        int fm = screens.byRole(ScreenRole::FileMenu);
        if (fm >= 0) { fileMenuSlot = slot; codexPick = 0; codexScroll = 0; ShowScreen(fm, true); return; }
        BeginStart(slot, slotInfo.count(slot) > 0);
    }

void App::BeginStart(int slot, bool load) {
        if (startOn) return;
        startOn = true; startT = 0; startSlotN = slot; startLoad = load;
        const SoundUse& snd = screens.startSound; double len = screens.startFade;
        if (!snd.empty()) {
            PlaySoundIn(SND_MENUS, snd);
            if (screens.fadeWithSound) { float sec = SoundSeconds(snd.file); if (snd.length > 0) sec = std::min(sec, snd.length); if (sec > 0.05f) len = sec / std::max(0.1f, snd.pitch); }   // as long as the sound
        }
        startLen = std::clamp(len, 0.05, 20.0);
        StopMusic((float)startLen);
    }

void App::UpdateStart(double dt) {
        if (!startOn) { if (blackIn > 0) blackIn = std::max(0.f, blackIn - (float)dt / 0.9f); return; }   // (after: back from black)
        startT += dt; if (startT < startLen) return;
        startOn = false; blackIn = 1;
        int slot = startSlotN;
        if (startLoad) { LoadSlot(slot); return; }
        int intro = screens.byRole(ScreenRole::NewGameIntro);
        if (intro >= 0) { if (playMode) StopPlay(); pendingSlot = slot; screenBack.clear(); ShowScreen(intro, false); inNewGameIntro = true; blackIn = 0; return; }   // (the intro fades in itself)
        StartSlot(slot);
    }

void App::SlotErase(int slot) {   // Delete twice (within 3 s) on a used file
        if (!slotInfo.count(slot)) return;
        if (eraseArm == slot && uiClock - eraseArmT < 3) { eraseGame(SlotDir(slot)); RefreshSlots(); eraseArm = 0; Toast("File " + std::to_string(slot) + " erased"); }
        else { eraseArm = slot; eraseArmT = uiClock; Toast("Delete once more to erase File " + std::to_string(slot)); }
    }
