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

void App::StartBuiltGame() {   // straight into the game (its start world), the editor locked away
        OpenProject(projectDir);
        SetWindowTextW(hwnd, Wide(builtName).c_str());
        std::string ico; if (gamePak->read("engine/icon.png", ico) && !ico.empty()) {
            for (int sz : { 256, 32, 16 }) if (HICON h = CreateIconFromResourceEx((PBYTE)ico.data(), (DWORD)ico.size(), TRUE, 0x00030000, sz, sz, LR_DEFAULTCOLOR))
                SendMessageW(hwnd, WM_SETICON, sz >= 32 ? ICON_BIG : ICON_SMALL, (LPARAM)h);
        }
        plainView = true; editorOpen = false;
        if (game.titleScreen) OpenTitle(false); else StartPlay();   // (the title screen first; New Game starts it)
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
        SaveWorld(); if (!gamePath.empty()) game.save(gamePath);   // (what you see is what gets built)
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

























































