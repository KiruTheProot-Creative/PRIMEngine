// app_screens_editor.cpp : part of App (app.h)
#include "app.h"

std::vector<std::string> App::ScreenFiles(bool video) {
        std::vector<std::string> v;
        for (const VfsEntry& ve : vfsList(ScreensDir())) {
            if (ve.dir) continue; struct { fs::path p; const fs::path& path() const { return p; } } e{ fs::u8path(ve.name) };
            std::string ext = Lower(e.path().extension().string());
            bool isVid = ext == ".mp4" || ext == ".wmv" || ext == ".avi" || ext == ".mov" || ext == ".mkv" || ext == ".m4v" || ext == ".webm";
            bool isPic = ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".gif" || ext == ".bmp" || ext == ".tif" || ext == ".tiff";
            if (video ? isVid : isPic) v.push_back(e.path().filename().u8string());
        }
        std::sort(v.begin(), v.end()); return v;
    }

std::string App::ImportScreenFile(bool video) {   // Windows' "open file": copied into the game's screens folder
        std::vector<char> buf(1 << 12, 0);
        OPENFILENAMEA o{}; o.lStructSize = sizeof o; o.hwndOwner = hwnd; o.lpstrFile = buf.data(); o.nMaxFile = (DWORD)buf.size();
        o.lpstrFilter = video ? "Videos\0*.mp4;*.wmv;*.avi;*.mov;*.mkv;*.m4v;*.webm\0All files\0*.*\0" : "Pictures and GIFs\0*.png;*.jpg;*.jpeg;*.gif;*.bmp;*.tif;*.tiff\0All files\0*.*\0";
        o.lpstrTitle = video ? "A video for the screen" : "A picture or GIF for the screen"; o.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameA(&o)) return "";
        fs::path from = fs::u8path(buf.data()); std::string name = from.filename().u8string(); std::error_code ec;
        fs::copy_file(from, fs::u8path(ScreensDir() + "/" + name), fs::copy_options::overwrite_existing, ec);
        if (ec) { Toast("Could not copy " + name); return ""; }
        pics.erase(name); vids.erase(name); return name;
    }

bool App::FileCombo(const char* id, std::string& file, bool video) {
        bool ch = false;
        if (ImGui::BeginCombo(id, file.empty() ? "(none)" : file.c_str())) {
            if (ImGui::Selectable("(none)", file.empty())) { file.clear(); ch = true; }
            for (const std::string& f : ScreenFiles(video)) if (ImGui::Selectable(f.c_str(), f == file)) { file = f; ch = true; }
            ImGui::Separator();
            if (ImGui::Selectable(video ? "Import a video..." : "Import a picture or GIF...")) { std::string n = ImportScreenFile(video); if (!n.empty()) { file = n; ch = true; } }
            ImGui::EndCombo();
        }
        { std::string f; if (AcceptAsset(video ? AssetType::Video : AssetType::Picture, f)) { file = f; ch = true; } }
        return ch;
    }

float App::ScrAspect(const mc::Screen* sc) { return sc && sc->role == ScreenRole::DsBottom ? 4.f / 3.f : (float)std::max(1, cw) / std::max(1, ch_()); }   // (the editor's canvas: the DS bottom screen is 4:3)

const mc::Screen& App::DsScreen() {
        int i = screens.byRole(ScreenRole::DsBottom); if (i >= 0) return screens.screens[i];
        if (!dsDefaultMade) { dsDefault = presetDsBottom(); dsDefaultMade = true; }
        return dsDefault;
    }

bool App::DsTakes(ScreenItemKind k, const std::string& name) {   // the DS bottom screen shows this (so the top screen doesn't)
        if (!dsFrame) return false;
        for (const ScreenItem& it : DsScreen().items) if (it.kind == k && (name.empty() || it.text == name)) return true;
        return false;
    }

void App::DsLayout() {   // the two screens, 4:3, the bottom one smaller, together in the middle of the window (whole pixels)
        float W = (float)std::max(64, cw), H = (float)std::max(64, ch), k = std::clamp(settings.dsBottom, 0.3f, 1.f), gap = std::round(H * 0.02f), m = std::round(H * 0.02f);
        float th = std::floor(std::min((H - 2 * m - gap) / (1 + k), (W - 2 * m) * 0.75f)); th = std::max(48.f, th);
        float tw = std::floor(th * 4 / 3), bh = std::floor(th * k), bw = std::floor(bh * 4 / 3), y0 = std::floor((H - th - gap - bh) * 0.5f);
        dsTop[0] = std::floor((W - tw) * 0.5f); dsTop[1] = y0; dsTop[2] = tw; dsTop[3] = th;
        dsBot[0] = std::floor((W - bw) * 0.5f); dsBot[1] = y0 + th + gap; dsBot[2] = bw; dsBot[3] = bh;
    }

void App::BuildDsBottom(double dt) {   // its items, with their own clock (the game's own screens keep theirs)
        dsBotReady = false; int W = (int)dsBot[2], H = (int)dsBot[3]; if (W < 16 || H < 16) return;
        const mc::Screen& sc = DsScreen();
        if (!paused) dsT += dt;
        double keepT = screenT, keepP = screenPrevT; bool keepA = screenAudible; auto keepTyped = std::move(typed); auto keepApp = std::move(appeared); auto keepHits = std::move(screenHits);
        std::swap(screenList, dsList);
        screenT = dsT; screenPrevT = dsPrevT; screenAudible = false; typed = std::move(dsTyped); appeared = std::move(dsAppeared); screenHits.clear();
        BuildScreenList(sc, W, H, false);
        dsPrevT = screenT; dsTyped = std::move(typed); dsAppeared = std::move(appeared);
        std::swap(screenList, dsList);
        screenT = keepT; screenPrevT = keepP; screenAudible = keepA; typed = std::move(keepTyped); appeared = std::move(keepApp); screenHits = std::move(keepHits);
        dsBotReady = true;
    }

void App::RenderDsBottom() {
        if (!dsBotReady || !dsList) return; int W = (int)dsBot[2], H = (int)dsBot[3];
        MakeCompRT(dsBotRT, W, H, DXGI_FORMAT_R8G8B8A8_UNORM);
        double keepT = screenT; screenT = dsT;
        RenderScreenPicture(DsScreen(), dsBotRT.rtv.Get(), W, H, dsList.get(), 1.f, false);
        screenT = keepT;
    }

void App::DsShow(ImDrawList* dl) {   // black around, the top screen (the world), the bottom screen
        dl->AddRectFilled(ImVec2(0, 0), ImVec2((float)cw, (float)ch), IM_COL32(0, 0, 0, 255));
        ImVec2 a(dsTop[0], dsTop[1]), b(dsTop[0] + dsTop[2], dsTop[1] + dsTop[3]);
        if (sceneSRV) dl->AddImage((ImTextureID)(intptr_t)sceneSRV.Get(), a, b);
        ImVec2 c(dsBot[0], dsBot[1]), d(dsBot[0] + dsBot[2], dsBot[1] + dsBot[3]);
        if (dsBotRT.srv && dsBotRT.w == (int)dsBot[2] && dsBotRT.h == (int)dsBot[3]) dl->AddImage((ImTextureID)(intptr_t)dsBotRT.srv.Get(), c, d);
        else dl->AddRectFilled(c, d, IM_COL32(4, 16, 26, 255));
    }

void App::ScrPlaceholder(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al, const std::string& label) {   // (the editor: where a live part will be)
        dl->AddRect(a, b, ScrCol(it.col.accent, 0.5f * al), 4.f, 1.5f, ImDrawFlags_None);
        ImVec2 ts = ImGui::CalcTextSize(label.c_str()); dl->AddText(ImVec2((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f), ScrCol(it.col.accent, 0.8f * al), label.c_str());
    }

void App::DrawScreenMinimap(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {
        if (!world || b.x - a.x < 4 || b.y - a.y < 4) { ScrPlaceholder(dl, it, a, b, al, "Minimap"); return; }
        HudElement e; e.kind = HudKind::Minimap; e.mapRange = it.mapRange; e.mapTilt = it.mapTilt; e.mapTurns = it.mapTurns;
        DrawMinimapElement(dl, e, a, b, al);
    }

void App::DrawScreenMessages(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, ImFont* font, float ts, float al) {   // the newest text pop-up, in its box
        std::string title, text; float k = 0;
        if (!playMode) { title = "Missile Expansion"; text = "Missile capacity increased by 5"; k = 1; }   // (the editor: a sample)
        else {
            if (itemBanner.t >= 0) {   // (the item banner's clock runs here while the bottom screen shows it)
                itemBanner.t += ImGui::GetIO().DeltaTime; const double life = 3.5;
                if (itemBanner.t > life) itemBanner.t = -1;
                else { k = (float)std::clamp(std::min({ 1.0, itemBanner.t / 0.25, (life - itemBanner.t) / 0.4 }), 0.0, 1.0); title = itemBanner.title; text = itemBanner.text; }
            }
            if (k <= 0 && bigMsgT > 0 && !bigMsg.empty()) { k = std::min(1.f, (float)bigMsgT / 0.6f); text = bigMsg; }
        }
        if (k <= 0.001f) return;
        float A = al * k, rnd = std::min(8.f, (b.y - a.y) * 0.1f);
        if (it.filled) dl->AddRectFilled(a, b, ScrCol(it.col.fill, it.col.fillAlpha * A), rnd);
        if (it.frame) dl->AddRect(a, b, ScrCol(it.col.accent, 0.8f * A), rnd, 1.5f, ImDrawFlags_None);
        float pad = std::max(4.f, ts * 0.5f), tts = ts * 1.2f, width = b.x - a.x - 2 * pad;
        auto measureAt = [&](float size) { return [font, size](const char* p0, const char* p1) { return font->CalcTextSizeA(size, FLT_MAX, 0, p0, p1).x; }; };
        std::vector<TextLine> tl = title.empty() ? std::vector<TextLine>{} : wrapText(title, width, measureAt(tts)), bl = text.empty() ? std::vector<TextLine>{} : wrapText(text, width, measureAt(ts));
        float total = tl.size() * tts * 1.15f + bl.size() * ts * 1.2f + (!tl.empty() && !bl.empty() ? ts * 0.3f : 0);
        float y = it.valign == 0 ? a.y + pad : it.valign == 2 ? b.y - pad - total : (a.y + b.y - total) * 0.5f;
        auto line = [&](const std::string& s, const TextLine& ln, float size, uint32_t col) {
            float lw = font->CalcTextSizeA(size, FLT_MAX, 0, s.data() + ln.start, s.data() + ln.end).x;
            float x = it.align == 0 ? a.x + pad : it.align == 2 ? b.x - pad - lw : (a.x + b.x - lw) * 0.5f;
            dl->AddText(font, size, ImVec2(x, y), ScrCol(col, A), s.data() + ln.start, s.data() + ln.end);
        };
        for (const TextLine& ln : tl) { line(title, ln, tts, it.col.accent); y += tts * 1.15f; }
        if (!tl.empty() && !bl.empty()) y += ts * 0.3f;
        for (const TextLine& ln : bl) { line(text, ln, ts, it.col.text); y += ts * 1.2f; }
    }

void App::DrawScreenHudPart(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al) {   // one of the HUD's elements, fitted into the box
        const HudElement* f = nullptr;
        for (const HudPlane& p : hud.planes) { for (const HudElement& e : p.elements) if (e.name == it.text) { f = &e; break; } if (f) break; }
        if (!f) { if (!playMode) ScrPlaceholder(dl, it, a, b, al, it.text.empty() ? "HUD element (pick one)" : "No HUD element \"" + it.text + "\""); return; }
        float W = b.x - a.x, H = b.y - a.y; if (W < 2 || H < 2) return;
        HudElement g = *f; g.x = 0; g.y = 0; g.w = 1; g.h = 1; g.alpha *= al;
        float keepPx = hudPx; hudPx = W / (std::max(0.01f, f->w) * 1024.f);   // (its lines as thick as on the visor, for its size)
        int v0 = dl->VtxBuffer.Size; DrawHudElement(dl, g, W, H, hudVals);
        for (int i = v0; i < dl->VtxBuffer.Size; i++) { dl->VtxBuffer[i].pos.x += a.x; dl->VtxBuffer[i].pos.y += a.y; }
        hudPx = keepPx;
    }

void App::BuildScreenPreview() {   // (editor) the picked screen's items, at the preview's size
        mc::Screen* sc = EdScreen(); if (!sc || scrPrevW < 16 || scrPrevH < 16) return;
        double keepT = screenT, keepP = screenPrevT; bool keepA = screenAudible; auto keepTyped = typed; auto keepApp = appeared;   // (the game's own screen keeps its time)
        double now = uiClock, dt = scrClock < 0 ? 0 : std::clamp(now - scrClock, 0.0, 0.1); scrClock = now;
        float len = screenLength(*sc);
        if (scrPlaying) { scrPlayT += dt; if (scrPlayT > len + 0.6) { scrPlayT = 0; scrPrevT = -1; scrTyped.clear(); scrAppeared.clear(); } }   // (plays over and over)
        screenT = scrPlayT; screenPrevT = scrPrevT; screenAudible = scrPlaying && scrAudible; typed = scrTyped; appeared = scrAppeared;
        BuildScreenList(*sc, (int)scrPrevW, (int)scrPrevH, false);
        scrPrevT = screenT; scrTyped = typed; scrAppeared = appeared;
        screenT = keepT; screenPrevT = keepP; screenAudible = keepA; typed = keepTyped; appeared = keepApp;
    }

void App::RenderScreenPreview() {
        mc::Screen* sc = EdScreen(); if (!screensEdOpen || !sc || scrPrevW < 16 || scrPrevH < 16) return;
        MakeCompRT(screenPreview, (int)scrPrevW, (int)scrPrevH, DXGI_FORMAT_R8G8B8A8_UNORM);
        RenderScreenPicture(*sc, screenPreview.rtv.Get(), (int)scrPrevW, (int)scrPrevH, screenList.get(), 1.f, true);
    }

bool App::TransEdit(const char* label, Transition& t) {   // a transition's kind, direction, time, how it moves, colour
        bool c = false;
        Prop(label); if (ImGui::BeginCombo("##trk", transKindName(t.kind))) { for (int k = 0; k < (int)TransKind::COUNT; k++) if (ImGui::Selectable(transKindName((TransKind)k), (int)t.kind == k)) { t.kind = (TransKind)k; c = true; } ImGui::EndCombo(); }
        if (t.kind == TransKind::None) return c;
        if (transUsesDir(t.kind)) { const char* dn[] = { "From the left", "From the right", "From the top", "From the bottom" }; Prop("Direction"); c |= ImGui::Combo("##trd", &t.dir, dn, 4); }
        Prop("Takes"); c |= ImGui::SliderFloat("##trt", &t.time, 0.05f, 3, "%.2f s");
        Prop("Moves"); { int e = t.ease; if (ImGui::BeginCombo("##tre", transEaseName(e))) { for (int k = 0; k < 4; k++) if (ImGui::Selectable(transEaseName(k), e == k)) { t.ease = k; c = true; } ImGui::EndCombo(); } }
        if (transUsesColor(t.kind)) { Prop(t.kind == TransKind::Fade ? "Through" : "Light"); c |= ColorU32("##trc", t.color); }
        return c;
    }

void App::ApplyLayoutNow(ScreenLayout l) {   // a whole layout in: the screens file backed up first (screens.before-<layout>.txt, numbered if there is one)
        std::error_code ec; std::string tag = l == ScreenLayout::Corruption ? "corruption" : l == ScreenLayout::Terminal ? "terminal" : "visor", bk = projectDir + "/screens.before-" + tag + ".txt";
        for (int k = 2; fs::exists(fs::u8path(bk), ec) && k < 100; k++) bk = projectDir + "/screens.before-" + tag + "-" + std::to_string(k) + ".txt";
        if (!screensPath.empty() && fs::exists(fs::u8path(screensPath), ec)) fs::copy_file(fs::u8path(screensPath), fs::u8path(bk), ec);
        int n = applyLayout(screens, l);
        if (l == ScreenLayout::Corruption) {
            if (planets.find("Corrupted world") < 0) { planets.planets.push_back(planetPreset("Corrupted world")); planetsDirty = true; }   // (the scan's planet)
            fs::create_directories(fs::u8path(ScreensDir() + "/gallery"), ec);   // (the Concept Gallery's pictures go here)
        }
        if (l == ScreenLayout::Terminal) {   // the title's planet: green under a blue sky, streaked with glowing Phazon (edit it in the Planets editor: "Veyra")
            if (planets.find("Veyra") < 0) {
                Planet p = planetPreset("Corrupted world"); p.name = "Veyra"; p.seed = 11; p.corruptAmount = 0.38f; p.veins = 0.95f; p.veinPulse = 0.45f; p.veinColor = 0x4AA8FF;
                p.tendrils = 0.25f; p.tendrilLength = 0.6f; p.tendrilCount = 7; p.atmoGlow = 1.4f; planets.planets.push_back(p); planetsDirty = true;
            }
            fs::create_directories(fs::u8path(ScreensDir() + "/gallery"), ec);
        }
        SaveScreens(); scrItem = -1;
        Toast(std::string(screenLayoutName(l)) + ": " + std::to_string(n) + " screens (your old ones: " + fs::u8path(bk).filename().u8string() + ")");
    }

void App::ApplyReadyLook(mc::Screen& sc) {   // a built-in screen back to the ready-made look
        mc::Screen p = sc.role == ScreenRole::NewGameIntro ? presetStory() : presetScreen(sc.role);
        if (sc.useStack) { sc.comp = p.comp; sc.in = p.in; sc.out = p.out; return; }   // (a splash / story: its own steps stay)
        bool ownBg = sc.bg.kind == BgKind::World || sc.bg.kind == BgKind::Image || sc.bg.kind == BgKind::Video || sc.bg.kind == BgKind::Space;
        sc.items = p.items; sc.comp = p.comp; if (!ownBg) sc.bg = p.bg; sc.fadeIn = p.fadeIn; sc.in = p.in; sc.out = p.out;
    }

void App::ScreensEditor() {
        if (!screensEdOpen) return;
        float ui = settings.uiScale; const ImGuiViewport* mv = ImGui::GetMainViewport();
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.92f, mv->WorkSize.y * 0.9f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (focusScreensEd) { ImGui::SetNextWindowFocus(); focusScreensEd = false; }
        scrPrevW = scrPrevH = 0;
        if (!ImGui::Begin("Screens", &screensEdOpen)) { ImGui::End(); return; }
        bool ch = false;
        // ---- left: the screens
        ImGui::BeginChild("scrlist", ImVec2(220 * ui, 0), ImGuiChildFlags_Borders);
        ImGui::TextDisabled("SCREENS");
        for (int i = 0; i < (int)screens.screens.size(); i++) {
            mc::Screen& s = screens.screens[i]; ImGui::PushID(i);
            std::string l = s.name + (s.role != ScreenRole::Custom ? "   (" + std::string(screenRoleName(s.role)) + ")" : "");
            if (ImGui::Selectable(l.c_str(), scrEd == i)) { scrEd = i; scrItem = -1; scrNode = 0; stackSel = -1; scrPlayT = 0; scrPrevT = -1; }
            ImGui::PopID();
        }
        ImGui::Spacing();
        if (ImGui::Button("+ Screen")) ImGui::OpenPopup("addscr");
        ImGui::SameLine(); if (ImGui::Button("Ready-made look...")) ImGui::OpenPopup("newlook");
        if (ImGui::BeginPopup("newlook")) {   // the built-in screens' look (the visor style): one screen or all, keeping their names, music, sounds and own backgrounds
            ImGui::TextDisabled("Puts the ready-made look back (items, colours, effects).\nKept: names, music, sounds, and a world / picture / video background.\nIntros keep their text (only the effects change).");
            bool one = scrEd >= 0 && scrEd < (int)screens.screens.size() && screens.screens[scrEd].role != ScreenRole::Custom;
            if (one && ImGui::Selectable(("This screen: " + screens.screens[scrEd].name).c_str())) { ApplyReadyLook(screens.screens[scrEd]); ch = true; }
            if (ImGui::Selectable("All the built-in screens")) { for (mc::Screen& sc : screens.screens) if (sc.role != ScreenRole::Custom) ApplyReadyLook(sc); ch = true; }
            ImGui::Separator(); ImGui::TextDisabled("A whole layout - the menu screens in one look:");
            for (int l = 0; l < (int)ScreenLayout::COUNT; l++) {
                if (ImGui::Selectable(screenLayoutName((ScreenLayout)l))) { ApplyLayoutNow((ScreenLayout)l); ch = true; }
                if (ImGui::IsItemHovered() && l == (int)ScreenLayout::Terminal) ImGui::SetTooltip("MP4R's menus: the intro types its lines over black (glitching, letters jittering, scrambling away), then the planet Veyra\nappears with its Phazon glow through a faint old-screen look, the title, PRESS START. Start dives into the glow;\na burst of static and the terminal boots: a drifting grid with technical drawings, mono letters, blue Phazon accents,\npanels drawn in line by line. Main menu (files on the right), files, a file's menu, codex, options, credits, Extras, gallery.\nYour intro screen is replaced - a backup of your screens file is kept first. The planet: Planets editor, \"Veyra\".");
                else if (ImGui::IsItemHovered()) ImGui::SetTooltip(l == (int)ScreenLayout::Corruption
                    ? "Like Metroid Prime 3's menus: the main menu, files, a file's menu and the codex as a scan (your planet as a negative, cyan to white)\nseen through a visor frame, choices in [ brackets ]; options, credits, Extras and a Concept Gallery on metal plates\nover turning rings; a glowing blue pointer. The splash goes on to the main menu; its Back goes to the title.\nKept: each screen's name, music and sounds. Your screens file is backed up first (screens.before-corruption.txt)."
                    : "PRIMEngine's own visor look for the menu screens (a backup of your screens file is kept first).");
            }
            ImGui::EndPopup();
        }
        if (ImGui::BeginPopup("addscr")) {
            if (ImGui::Selectable("DS bottom screen (the DS render mode's second screen: the minimap, the text pop-ups)")) {
                mc::Screen s = presetDsBottom(); std::string base = s.name; int k = 2; while (screens.find(s.name) >= 0) s.name = base + " " + std::to_string(k++);
                for (mc::Screen& o : screens.screens) if (o.role == ScreenRole::DsBottom) o.role = ScreenRole::Custom;   // (one bottom screen: the old one stays, as your own screen)
                screens.screens.push_back(s); scrEd = (int)screens.screens.size() - 1; scrItem = -1; ch = true;
                Toast("The DS bottom screen: shown under the game in the DS render mode (Settings > Display > Render mode). Add a \"HUD element\" item to move a HUD part onto it.");
            }
            if (ImGui::Selectable("Story (typed text, like Super Metroid's intro)")) { mc::Screen s = presetStory(); std::string base = s.name; int k = 2; while (screens.find(s.name) >= 0) s.name = base + " " + std::to_string(k++); screens.screens.push_back(s); scrEd = (int)screens.screens.size() - 1; scrItem = -1; ch = true; }
            if (ImGui::Selectable("Eclipse intro (the splash timed to the menu theme: a planet rising black against its sun, something vast passing in front, the sun bursting out on the choir, the logo)")) {
                auto has = [&](const char* f) { return vfsIsFile(projectDir + "/screens/" + f); };
                mc::Screen s = presetEclipseIntro(planets.find("Ossyra") >= 0 ? "Ossyra" : "", has("MPL_logo_metroid_prime.png") ? "MPL_logo_metroid_prime.png" : "",
                                                  has("MPL_logo_4.png") ? "MPL_logo_4.png" : "", has("MPL_logo_leviathan.png") ? "MPL_logo_leviathan.png" : "");
                std::string base = s.name; int k = 2; while (screens.find(s.name) >= 0) s.name = base + " " + std::to_string(k++);
                for (mc::Screen& o : screens.screens) if (o.role == ScreenRole::Intro) o.role = ScreenRole::Custom;   // (it becomes the splash: the old one stays, as your own screen)
                screens.screens.push_back(s); scrEd = (int)screens.screens.size() - 1; scrItem = -1; ch = true;
                Toast("The Eclipse intro is your splash now (the old one is kept as your own screen). Its music: sounds/music/MP4L-S-M-0-menu.wav");
            }
            if (ImGui::Selectable("Signal intro (the splash timed to the menu theme: a signal, code words, veins, the planet rising, the burst, the title)")) {
                mc::Screen s = presetSignalIntro(); std::string base = s.name; int k = 2; while (screens.find(s.name) >= 0) s.name = base + " " + std::to_string(k++);
                for (mc::Screen& o : screens.screens) if (o.role == ScreenRole::Intro) o.role = ScreenRole::Custom;   // (it becomes the splash: the old one stays, as your own screen)
                if (planets.find("Corrupted world") < 0) { planets.planets.push_back(planetPreset("Corrupted world")); planetsDirty = true; }
                screens.screens.push_back(s); scrEd = (int)screens.screens.size() - 1; scrItem = -1; ch = true;
                Toast("The signal intro is your splash now (the old one is kept as your own screen). Its music: sounds/music/MP4L-S-M-0-menu.wav");
            }
            if (ImGui::Selectable("Phazon intro (the splash: code typing in, ink, a corrupted planet burning in, the title)")) {
                mc::Screen s = presetPhazonIntro(); std::string base = s.name; int k = 2; while (screens.find(s.name) >= 0) s.name = base + " " + std::to_string(k++);
                for (mc::Screen& o : screens.screens) if (o.role == ScreenRole::Intro) o.role = ScreenRole::Custom;   // (it becomes the splash: the old one stays, as your own screen)
                if (planets.find("Corrupted world") < 0) { planets.planets.push_back(planetPreset("Corrupted world")); planetsDirty = true; }   // (its planet)
                screens.screens.push_back(s); scrEd = (int)screens.screens.size() - 1; scrItem = -1; ch = true;
                Toast("The Phazon intro is your splash now (the old one is kept as your own screen)");
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Made for your own title: the texts are placeholders (swap the title for your logo pictures),\nthe times are seconds into the screen (match them to your music).");
            for (ScreenRole r : { ScreenRole::MainMenu, ScreenRole::Files, ScreenRole::FileMenu, ScreenRole::Codex, ScreenRole::Intro, ScreenRole::Options, ScreenRole::Death, ScreenRole::Credits, ScreenRole::ItemGet, ScreenRole::GameSaved, ScreenRole::Coordinates, ScreenRole::Custom })
                if (ImGui::Selectable(r == ScreenRole::Custom ? "Empty (your own)" : screenRoleName(r))) {
                    mc::Screen s = presetScreen(r); std::string base = s.name; int k = 2; while (screens.find(s.name) >= 0) s.name = base + " " + std::to_string(k++);
                    if (screens.byRole(r) >= 0 && r != ScreenRole::Custom) s.role = ScreenRole::Custom;   // (one of each role: this one is a copy to play with)
                    screens.screens.push_back(s); scrEd = (int)screens.screens.size() - 1; scrItem = -1; ch = true;
                }
            ImGui::EndPopup();
        }
        if (mc::Screen* s = EdScreen()) {
            ImGui::SameLine(); if (ImGui::Button("Copy")) { mc::Screen c = *s; c.name += " copy"; c.role = ScreenRole::Custom; screens.screens.push_back(c); scrEd = (int)screens.screens.size() - 1; ch = true; }
            ImGui::SameLine(); if (ImGui::Button("Delete")) { screens.screens.erase(screens.screens.begin() + scrEd); scrEd = std::max(0, scrEd - 1); scrItem = -1; ch = true; }
        }
        ImGui::Spacing(); Hint("F6 (or \"From the menu\" in the toolbar) plays the game from its main menu. Options buttons lead to the Options screen; Esc goes back.");
        ImGui::EndChild();
        ImGui::SameLine();
        mc::Screen* sc = EdScreen();
        if (!sc) { ImGui::TextDisabled("Make a screen on the left."); ImGui::End(); if (ch) SaveScreens(); return; }
        ImGui::BeginChild("scrmain", ImVec2(0, 0));
        {   // the screen itself
            ImGui::SetNextItemWidth(200 * ui); { std::string was = sc->name; if (ImGui::InputText("Name##scn", &sc->name)) { ch = true; assetTree.renameAsset({ AssetType::Screen, was }, sc->name); SaveAssetTree(); } }
            ImGui::SameLine(); ImGui::SetNextItemWidth(160 * ui);
            if (ImGui::BeginCombo("Is the##role", screenRoleName(sc->role))) {
                for (int r = 0; r < (int)ScreenRole::COUNT; r++) if (ImGui::Selectable(screenRoleName((ScreenRole)r), (int)sc->role == r)) {
                    if (r != (int)ScreenRole::Custom) for (mc::Screen& o : screens.screens) if (o.role == (ScreenRole)r) o.role = ScreenRole::Custom;   // one of each
                    sc->role = (ScreenRole)r; ch = true;
                }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Main menu: where \"From the menu\" starts. Options: where Options buttons lead.\nDeath screen: shows when you die. Credits: where Credits buttons lead.");
            ImGui::SameLine(); ImGui::SetNextItemWidth(120 * ui); ch |= ImGui::SliderFloat("Fades in##fd", &sc->fadeIn, 0, 3, "%.1f s");
        }
        if (ImGui::BeginTabBar("scrtabs")) {
            if (ImGui::BeginTabItem("Layout")) { ScreenLayoutTab(*sc, ch); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Background")) { ScreenBgTab(*sc, ch); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Compositor")) { NodeEditor(*sc, ch); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Sound & timing")) { ScreenSoundTab(*sc, ch); ImGui::EndTabItem(); }
            ImGui::EndTabBar();
        }
        ImGui::EndChild();
        ImGui::End();
        if (ch) SaveScreens();
    }

void App::ScreenPreviewImage(float w, float h) {   // the rendered preview (made at this size next frame)
        scrPrevW = std::floor(w); scrPrevH = std::floor(h);
        if (screenPreview.srv && screenPreview.w == (int)scrPrevW && screenPreview.h == (int)scrPrevH) ImGui::Image((ImTextureID)(intptr_t)screenPreview.srv.Get(), ImVec2(w, h));
        else ImGui::Dummy(ImVec2(w, h));
    }

ImU32 App::TlKindColor(ScreenItemKind k, int a) {
        uint32_t c = k == ScreenItemKind::Text ? 0x4C8DFF : k == ScreenItemKind::Image ? 0x45B884 : k == ScreenItemKind::Sound ? 0xA875F0 : k == ScreenItemKind::Button ? 0xD99A3A : k == ScreenItemKind::Panel ? 0x7D8C9C : 0x6A7A8A;
        return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, a);
    }

void App::ScreenTimeline(mc::Screen& sc, bool& ch, float height) {
        float ui = settings.uiScale; ImGuiIO& io = ImGui::GetIO(); float len = screenLength(sc);
        // ---- the bar above: play, back to the start, the time, adding things at the playhead, snapping, zoom
        if (ImGui::Button(scrPlaying ? "Pause" : "Play", ImVec2(64 * ui, 0))) {
            scrPlaying = !scrPlaying; scrAudible = scrPlaying;
            if (scrPlaying) { if (scrPlayT >= len) scrPlayT = 0; scrPrevT = scrPlayT - 0.001; scrTyped.clear(); }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Play from the playhead, with its sounds (typing, sound cues).");
        ImGui::SameLine(); if (ImGui::Button("|<")) { scrPlayT = 0; scrPrevT = -1; scrTyped.clear(); }
        ImGui::SameLine(); ImGui::AlignTextToFramePadding(); ImGui::Text("%5.2f s", scrPlayT); ImGui::SameLine(); ImGui::TextDisabled(sc.duration > 0 ? "of %.1f s" : "(stays: no end)", sc.duration);
        auto addHere = [&](ScreenItemKind k) {
            ScreenItem it; it.kind = k; float t = (float)scrPlayT; it.showAt = t; it.fade = 0.5f;
            int n = 1; for (const ScreenItem& e : sc.items) if (e.kind == k) n++;
            if (k == ScreenItemKind::Text) { it.name = "Text " + std::to_string(n); it.text = "New text"; it.x = 0.15f; it.y = 0.38f; it.w = 0.7f; it.h = 0.2f; it.textSize = 0.04f; it.hideAt = t + 4; }
            if (k == ScreenItemKind::Image) { it.name = "Picture " + std::to_string(n); it.x = 0.3f; it.y = 0.25f; it.w = 0.4f; it.h = 0.45f; it.hideAt = t + 4; }
            if (k == ScreenItemKind::Sound) { it.name = "Sound " + std::to_string(n); it.fade = 0; }
            sc.items.push_back(it); scrItem = (int)sc.items.size() - 1; tlKeySel = -1; ch = true;
        };
        ImGui::SameLine(); if (ImGui::Button("+ Text")) addHere(ScreenItemKind::Text);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A text from the playhead on (4 s; drag its ends to change).");
        ImGui::SameLine(); if (ImGui::Button("+ Picture")) addHere(ScreenItemKind::Image);
        ImGui::SameLine(); if (ImGui::Button("+ Sound")) addHere(ScreenItemKind::Sound);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A sound that plays at the playhead (a boom, a voice, a sting).");
        ImGui::SameLine(); ImGui::Checkbox("Snap", &tlSnap);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Bars, ends and keys snap to the playhead, to other bars' ends and to 0.05 s.\nHold Shift while dragging: no snapping.");
        ImGui::SameLine(); ImGui::SetNextItemWidth(std::max(60.f, ImGui::GetContentRegionAvail().x)); { float z = tlPps; if (ImGui::SliderFloat("##tlz", &z, 10, 400, "zoom %.0f", ImGuiSliderFlags_Logarithmic)) tlPps = z; }

        // ---- the timeline itself
        float h = std::max(80.f, height - ImGui::GetFrameHeightWithSpacing() - 2);
        ImGui::BeginChild("timeline", ImVec2(0, h), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImVec2 o = ImGui::GetCursorScreenPos(), sz = ImGui::GetContentRegionAvail();
        float nameW = 150 * ui, rulerH = 22 * ui, rowH = 24 * ui, x0 = o.x + nameW, x1 = o.x + sz.x;
        ImGui::InvisibleButton("##tl", ImVec2(std::max(1.f, sz.x), std::max(1.f, sz.y)), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        bool hov = ImGui::IsItemHovered(); ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 mp = io.MousePos;
        int n = (int)sc.items.size(); float rowsH = sz.y - rulerH;
        tlRowScroll = std::clamp(tlRowScroll, 0.f, std::max(0.f, n * rowH - rowsH));
        auto X = [&](float t) { return x0 + (t - tlScroll) * tlPps; };
        auto T = [&](float x) { return tlScroll + (x - x0) / tlPps; };
        auto rowY = [&](int i) { return o.y + rulerH + i * rowH - tlRowScroll; };
        // the wheel: Ctrl zooms (around the mouse), Shift (or a sideways wheel) moves along, else up / down through the rows
        if (hov && (io.MouseWheel != 0 || io.MouseWheelH != 0)) {
            if (io.KeyCtrl) { float tm = T(mp.x); tlPps = std::clamp(tlPps * std::pow(1.2f, io.MouseWheel), 10.f, 400.f); tlScroll = tm - (mp.x - x0) / tlPps; }
            else if (io.KeyShift || io.MouseWheelH != 0 || n * rowH <= rowsH) tlScroll -= (io.MouseWheel + io.MouseWheelH) * 60 / tlPps;
            else tlRowScroll -= io.MouseWheel * rowH * 2;
        }
        if (scrPlaying && stDrag == 0) {   // keeps the playhead in view
            if (X((float)scrPlayT) > x1 - 30) tlScroll = (float)scrPlayT - (x1 - x0) * 0.15f / tlPps;
            if (X((float)scrPlayT) < x0) tlScroll = std::max(0.f, (float)scrPlayT - 0.5f);
        }
        tlScroll = std::max(0.f, tlScroll);
        // snapping: to 0.05 s, and (Snap on) to the playhead, the start, the screen's end and the other bars' ends near the mouse
        auto snap = [&](float v, int self) {
            if (io.KeyShift) return std::max(0.f, v);
            float best = std::round(v / 0.05f) * 0.05f;
            if (tlSnap) {
                float bestPx = 7; auto tryC = [&](float c) { float d = std::fabs(X(c) - X(v)); if (d < bestPx) { bestPx = d; best = c; } };
                tryC((float)scrPlayT); tryC(0); if (sc.duration > 0) tryC(sc.duration);
                for (int i = 0; i < n; i++) if (i != self) { tryC(sc.items[i].showAt); if (sc.items[i].hideAt > 0) tryC(sc.items[i].hideAt); }
            }
            return std::max(0.f, best);
        };

        // ---- drawing
        dl->PushClipRect(o, ImVec2(x1, o.y + sz.y), true);
        dl->AddRectFilled(ImVec2(x0, o.y), ImVec2(x1, o.y + sz.y), IM_COL32(22, 25, 30, 255));
        dl->AddRectFilled(ImVec2(x0, o.y), ImVec2(x1, o.y + rulerH), IM_COL32(34, 38, 46, 255));
        if (sc.duration > 0 && X(sc.duration) < x1) dl->AddRectFilled(ImVec2(std::max(x0, X(sc.duration)), o.y + rulerH), ImVec2(x1, o.y + sz.y), IM_COL32(0, 0, 0, 90));   // past the end
        {   // the ruler: seconds
            float major = tlPps >= 90 ? 1 : tlPps >= 35 ? 2 : tlPps >= 15 ? 5 : 10, minor = tlPps >= 160 ? 0.1f : tlPps >= 60 ? 0.25f : major / 2;
            for (float t = std::floor(T(x0) / minor) * minor; X(t) < x1; t += minor) {
                if (t < -1e-4f) continue; float x = X(t); bool big = std::fabs(std::remainder(t, major)) < 1e-3f;
                dl->AddLine(ImVec2(x, o.y + rulerH * (big ? 0.35f : 0.7f)), ImVec2(x, o.y + rulerH), IM_COL32(150, 160, 175, big ? 200 : 90));
                if (big) { char b[16]; snprintf(b, sizeof b, "%gs", std::round(t * 100) / 100); dl->AddText(ImVec2(x + 3, o.y + 1), IM_COL32(170, 180, 195, 220), b); dl->AddLine(ImVec2(x, o.y + rulerH), ImVec2(x, o.y + sz.y), IM_COL32(255, 255, 255, 12)); }
            }
        }
        for (int i = 0; i < n; i++) {   // the rows
            float y = rowY(i); if (y + rowH < o.y + rulerH || y > o.y + sz.y) continue;
            const ScreenItem& it = sc.items[i]; bool sel = i == scrItem;
            dl->PushClipRect(ImVec2(o.x, o.y + rulerH), ImVec2(x1, o.y + sz.y), true);
            if (sel) dl->AddRectFilled(ImVec2(o.x, y), ImVec2(x1, y + rowH), IM_COL32(255, 200, 60, 22));
            if (i % 2) dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + rowH), IM_COL32(255, 255, 255, 6));
            dl->AddRectFilled(ImVec2(o.x + 4, y + rowH * 0.3f), ImVec2(o.x + 8, y + rowH * 0.7f), TlKindColor(it.kind, 255), 1.f);
            dl->PushClipRect(ImVec2(o.x, y), ImVec2(x0 - 4, y + rowH), true);
            dl->AddText(ImVec2(o.x + 13, y + (rowH - ImGui::GetTextLineHeight()) * 0.5f), sel ? IM_COL32(255, 220, 120, 255) : IM_COL32(210, 215, 225, 255), it.name.c_str());
            dl->PopClipRect();
            dl->PushClipRect(ImVec2(x0, y), ImVec2(x1, y + rowH), true);
            float a = X(it.showAt), b = X(itemEnd(it, len)), top = y + 3, bot = y + rowH - 3;
            bool stays = it.hideAt <= 0 && it.kind != ScreenItemKind::Sound;
            dl->AddRectFilled(ImVec2(a, top), ImVec2(b, bot), TlKindColor(it.kind, sel ? 230 : 160), 3.f);
            if (stays) dl->AddRectFilledMultiColor(ImVec2(std::max(a, b - 40), top), ImVec2(b, bot), IM_COL32(0, 0, 0, 0), IM_COL32(22, 25, 30, 220), IM_COL32(22, 25, 30, 220), IM_COL32(0, 0, 0, 0));   // (goes on)
            if (it.kind != ScreenItemKind::Sound) {   // fading: slopes at both ends
                float fi = std::min(b - a, it.fade * tlPps); if (fi > 1 && it.showAt > 0) dl->AddTriangleFilled(ImVec2(a, top), ImVec2(a + fi, top), ImVec2(a, bot), IM_COL32(0, 0, 0, 110));
                float fo = std::min(b - a, it.fadeOutTime() * tlPps); if (fo > 1 && !stays) dl->AddTriangleFilled(ImVec2(b - fo, top), ImVec2(b, top), ImVec2(b, bot), IM_COL32(0, 0, 0, 110));
            }
            if (it.kind == ScreenItemKind::Text && it.typeSpeed > 0) {   // how long the typing takes
                size_t letters = 0; for (unsigned char c : it.text) if ((c & 0xC0) != 0x80) letters++;
                float te = X(it.showAt + letters / it.typeSpeed); dl->AddLine(ImVec2(a + 1, bot - 2), ImVec2(std::min(te, b), bot - 2), IM_COL32(255, 255, 255, 170), 2.f);
            }
            {   // what it is, on its bar
                std::string lab = it.kind == ScreenItemKind::Text ? it.text.substr(0, it.text.find('\n')) : it.kind == ScreenItemKind::Image ? it.image : it.kind == ScreenItemKind::Sound ? it.sound.file : it.name;
                if (lab.empty()) lab = it.name;
                dl->PushClipRect(ImVec2(std::max(a, x0) + 4, top), ImVec2(b - 2, bot), true);
                dl->AddText(ImVec2(std::max(a, x0) + 5, y + (rowH - ImGui::GetTextLineHeight()) * 0.5f), IM_COL32(255, 255, 255, 235), lab.c_str());
                dl->PopClipRect();
            }
            for (int k = 0; k < (int)it.keys.size(); k++) {   // keyframes
                float kx = X(it.keys[k].t), cy = y + rowH * 0.5f, r = rowH * 0.28f; bool ks = sel && k == tlKeySel;
                ImVec2 pts[4] = { ImVec2(kx, cy - r), ImVec2(kx + r, cy), ImVec2(kx, cy + r), ImVec2(kx - r, cy) };
                dl->AddConvexPolyFilled(pts, 4, ks ? IM_COL32(255, 210, 80, 255) : IM_COL32(245, 245, 250, 255)); dl->AddPolyline(pts, 4, IM_COL32(0, 0, 0, 200), ImDrawFlags_Closed, 1.f);
            }
            dl->PopClipRect(); dl->PopClipRect();
        }
        if (n == 0) dl->AddText(ImVec2(o.x + 10, o.y + rulerH + 8), IM_COL32(150, 155, 165, 255), "Nothing yet: add a text, a picture or a sound at the playhead (above), or an item (right).");
        dl->AddLine(ImVec2(x0, o.y), ImVec2(x0, o.y + sz.y), IM_COL32(255, 255, 255, 30));
        if (sc.duration > 0 && X(sc.duration) >= x0 && X(sc.duration) <= x1) {   // the screen's end
            float ex = X(sc.duration); dl->AddLine(ImVec2(ex, o.y), ImVec2(ex, o.y + sz.y), IM_COL32(255, 90, 80, 220), 2.f);
            dl->AddTriangleFilled(ImVec2(ex - 6, o.y), ImVec2(ex + 6, o.y), ImVec2(ex, o.y + 9), IM_COL32(255, 90, 80, 255));
        }
        {   // the playhead
            float px = X((float)scrPlayT);
            if (px >= x0 && px <= x1) { dl->AddLine(ImVec2(px, o.y), ImVec2(px, o.y + sz.y), IM_COL32(255, 210, 70, 255), 1.5f); dl->AddRectFilled(ImVec2(px - 5, o.y), ImVec2(px + 5, o.y + rulerH * 0.55f), IM_COL32(255, 210, 70, 255), 2.f); }
        }
        dl->PopClipRect();

        // ---- the mouse: what is under it
        auto rowAt = [&](float my) { if (my < o.y + rulerH) return -2; int r = (int)std::floor((my - o.y - rulerH + tlRowScroll) / rowH); return r >= 0 && r < n ? r : -1; };
        int hr = hov ? rowAt(mp.y) : -1; int hzone = 0, hkey = -1;   // 1 the bar, 2 its start, 3 its end, 4 a key
        if (hr >= 0 && mp.x >= x0) {
            const ScreenItem& it = sc.items[hr]; float a = X(it.showAt), b = X(itemEnd(it, len));
            for (int k = 0; k < (int)it.keys.size(); k++) if (std::fabs(mp.x - X(it.keys[k].t)) < rowH * 0.3f) { hzone = 4; hkey = k; }
            if (!hzone) { if (std::fabs(mp.x - a) < 5) hzone = 2; else if (std::fabs(mp.x - b) < 5 && it.kind != ScreenItemKind::Sound) hzone = 3; else if (mp.x > a && mp.x < b) hzone = 1; }
            if (hzone == 2 || hzone == 3) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            if (hzone && stDrag == 0) {
                char tip[200]; float e = itemEnd(it, len);
                if (hzone == 4) snprintf(tip, sizeof tip, "Keyframe at %.2f s\nDrag: move it   Right-click: delete", it.keys[hkey].t);
                else snprintf(tip, sizeof tip, "%s\n%.2f s - %s\nDrag to move it, its ends to change them. Right-click: more", it.name.c_str(), it.showAt, it.hideAt > 0 || it.kind == ScreenItemKind::Sound ? (std::to_string(e).substr(0, std::to_string(e).find('.') + 3) + " s").c_str() : "stays");
                ImGui::SetTooltip("%s", tip);
            }
        }
        bool nearEnd = hov && sc.duration > 0 && std::fabs(mp.x - X(sc.duration)) < 6 && (hr == -2 || hzone == 0);
        if (nearEnd) { ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW); if (stDrag == 0) ImGui::SetTooltip("The screen's end (%.2f s): it goes on to the next. Drag to change.", sc.duration); }
        if (hov && ImGui::IsMouseClicked(0)) {
            stDrag = 0; tlDragItem = hr; tlGrabT = T(mp.x);
            if (nearEnd) stDrag = 6;
            else if (hr == -2) { if (mp.x >= x0) { stDrag = 5; scrPlaying = false; } }
            else if (hr >= 0 && mp.x < x0) { scrItem = hr; tlKeySel = -1; }
            else if (hr >= 0) {
                ScreenItem& it = sc.items[hr]; scrItem = hr;
                if (hzone == 0) { stDrag = 5; scrPlaying = false; tlKeySel = -1; }
                else {
                    stDrag = hzone; tlDragKey = hkey; tlKeySel = hzone == 4 ? hkey : -1; tlOrigA = it.showAt; tlOrigB = it.hideAt;
                    tlOrigKeys.clear(); for (const ItemKey& k : it.keys) tlOrigKeys.push_back(k.t);
                }
            } else if (mp.x >= x0) { stDrag = 5; scrPlaying = false; }
        }
        if (stDrag && ImGui::IsMouseDown(0)) {
            float t = T(mp.x), d = t - tlGrabT; ScreenItem* it = tlDragItem >= 0 && tlDragItem < n ? &sc.items[tlDragItem] : nullptr;
            if (stDrag == 5) { scrPlayT = std::max(0.f, snap(t, -1)); scrPrevT = scrPlayT; }
            else if (stDrag == 6) { float v = std::max(0.1f, snap(t, -1)); if (v != sc.duration) { sc.duration = v; ch = true; } }
            else if (it && stDrag == 1) {   // the whole bar (its keys go along)
                float na = snap(tlOrigA + d, tlDragItem);
                if (it->hideAt > 0 && tlSnap && !io.KeyShift) { float nb = snap(tlOrigB + d, tlDragItem); if (std::fabs(X(nb) - X(tlOrigB + d)) < std::fabs(X(na) - X(tlOrigA + d))) na = nb - (tlOrigB - tlOrigA); }   // (its end can snap too)
                na = std::max(0.f, na); float dd = na - tlOrigA;
                it->showAt = na; if (tlOrigB > 0) it->hideAt = tlOrigB + dd;
                for (size_t k = 0; k < it->keys.size() && k < tlOrigKeys.size(); k++) it->keys[k].t = std::max(0.f, tlOrigKeys[k] + dd);
                ch = true;
            }
            else if (it && stDrag == 2) { float v = snap(t, tlDragItem); if (it->hideAt > 0) v = std::min(v, it->hideAt - 0.05f); it->showAt = std::max(0.f, v); ch = true; }
            else if (it && stDrag == 3) { it->hideAt = std::max(it->showAt + 0.05f, snap(t, tlDragItem)); ch = true; }
            else if (it && stDrag == 4 && tlDragKey >= 0 && tlDragKey < (int)it->keys.size()) {   // a key: between its neighbours
                float v = snap(t, tlDragItem);
                if (tlDragKey > 0) v = std::max(v, it->keys[tlDragKey - 1].t + 0.02f);
                if (tlDragKey + 1 < (int)it->keys.size()) v = std::min(v, it->keys[tlDragKey + 1].t - 0.02f);
                it->keys[tlDragKey].t = std::max(0.f, v); scrPlayT = it->keys[tlDragKey].t; scrPrevT = scrPlayT; ch = true;
            }
        }
        if (!ImGui::IsMouseDown(0)) stDrag = 0;
        // ---- right-click: more
        if (hov && ImGui::IsMouseClicked(1)) {
            tlDragItem = hr; tlDragKey = hkey;
            if (hr == -2 || (hr == -1 && mp.x >= x0)) { tlGrabT = T(mp.x); ImGui::OpenPopup("tlruler"); }
            else if (hr >= 0) { scrItem = hr; tlKeySel = hkey; ImGui::OpenPopup("tlitem"); }
        }
        if (ImGui::BeginPopup("tlruler")) {
            float t = snap(tlGrabT, -1);
            if (ImGui::Selectable(("The screen ends here (" + std::to_string(t).substr(0, std::to_string(t).find('.') + 3) + " s)").c_str())) { sc.duration = std::max(0.1f, t); ch = true; }
            if (ImGui::Selectable("It never ends by itself", sc.duration <= 0)) { sc.duration = 0; ch = true; }
            if (ImGui::Selectable("Playhead here")) { scrPlayT = t; scrPrevT = t; scrPlaying = false; }
            ImGui::EndPopup();
        }
        if (ImGui::BeginPopup("tlitem")) {
            if (tlDragItem >= 0 && tlDragItem < (int)sc.items.size()) {
                ScreenItem& it = sc.items[tlDragItem]; float t = (float)scrPlayT;
                if (tlDragKey >= 0 && tlDragKey < (int)it.keys.size()) {
                    ItemKey& k = it.keys[tlDragKey];
                    if (ImGui::MenuItem("Smooth (eases in and out)", nullptr, k.smooth)) { k.smooth = !k.smooth; ch = true; }
                    if (ImGui::MenuItem("Delete this keyframe")) { it.keys.erase(it.keys.begin() + tlDragKey); tlKeySel = -1; ch = true; }
                    ImGui::Separator();
                }
                if (ImGui::MenuItem("Starts at the playhead")) { if (it.hideAt > 0 && t >= it.hideAt) it.hideAt = t + std::max(0.5f, it.hideAt - it.showAt); it.showAt = t; ch = true; }
                if (it.kind != ScreenItemKind::Sound) {
                    if (ImGui::MenuItem("Ends at the playhead", nullptr, false, t > it.showAt)) { it.hideAt = t; ch = true; }
                    if (ImGui::MenuItem("Stays (no end)", nullptr, it.hideAt <= 0)) { it.hideAt = 0; ch = true; }
                    ImGui::Separator();
                    if (ImGui::MenuItem("Keyframe here (where it is now)")) { ItemPose p = itemPose(it, t); ItemKey k; k.t = t; k.x = p.x; k.y = p.y; k.scale = p.scale; k.alpha = p.alpha; setKey(it, k); ch = true; }
                    if (!it.keys.empty() && ImGui::MenuItem("Remove all its keyframes")) { ItemPose p = itemPose(it, t); it.x = p.x; it.y = p.y; it.keys.clear(); tlKeySel = -1; ch = true; }
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Copy")) { ScreenItem c = it; c.name += " copy"; sc.items.push_back(c); scrItem = (int)sc.items.size() - 1; ch = true; }
                if (ImGui::MenuItem("Delete")) { sc.items.erase(sc.items.begin() + tlDragItem); scrItem = -1; tlKeySel = -1; ch = true; }
            }
            ImGui::EndPopup();
        }
        ImGui::EndChild();
    }

ImU32 App::StepColor(StepKind k) { return k == StepKind::Picture ? IM_COL32(69, 184, 132, 255) : k == StepKind::Text ? IM_COL32(76, 141, 255, 255) : k == StepKind::Sound ? IM_COL32(168, 117, 240, 255) : k == StepKind::Clear ? IM_COL32(140, 140, 150, 255) : IM_COL32(200, 160, 70, 255); }

std::string App::StepSummary(const StackStep& s) {
        switch (s.kind) {
        case StepKind::Picture: return (s.file.empty() ? std::string("(pick a picture)") : s.file) + (s.zoom ? "  -  zooms in" : "  -  stays");
        case StepKind::Text: { std::string t = s.text.substr(0, s.text.find('\n')); if (t.size() < s.text.size()) t += " ..."; return (t.empty() ? "(no text yet)" : t) + (s.keep ? "   (with the text before)" : ""); }
        case StepKind::Wait: { char b[32]; snprintf(b, sizeof b, "%.1f s", s.hold); return b; }
        case StepKind::Sound: return s.sound.empty() ? "(pick a sound)" : s.sound.file;
        case StepKind::Clear: return "everything fades away";
        default: return "";
        }
    }

StackStep App::NewStep(const mc::Screen& sc, StepKind k, int after) {   // a new step: a text looks like the text before it
        StackStep s; s.kind = k;
        if (k == StepKind::Text) {
            s.text = "New text";
            for (int i = std::min(after, (int)sc.stack.size() - 1); i >= 0; i--) if (sc.stack[i].kind == StepKind::Text) { const StackStep& p = sc.stack[i]; s.place = p.place; s.typeSpeed = p.typeSpeed; s.sound = p.sound; s.hold = p.hold; s.textSize = p.textSize; s.color = p.color; s.align = p.align; break; }
        }
        if (k == StepKind::Wait) s.hold = 1.5f;
        if (k == StepKind::Sound) s.hold = 0;
        if (k == StepKind::Clear) s.fade = 1;
        return s;
    }

void App::ScreenStack(mc::Screen& sc, bool& ch, float height) {
        float ui = settings.uiScale; StackBuild bd = buildStack(sc.stack);
        if (sc.duration != bd.length) { sc.duration = bd.length; ch = true; }
        stackSel = std::min(stackSel, (int)sc.stack.size() - 1);
        // ---- above: play, back to the start, the time, adding steps
        if (ImGui::Button(scrPlaying ? "Pause" : "Play", ImVec2(64 * ui, 0))) {
            scrPlaying = !scrPlaying; scrAudible = scrPlaying;
            if (scrPlaying) { if (scrPlayT >= bd.length) scrPlayT = 0; scrPrevT = scrPlayT - 0.001; scrTyped.clear(); }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Play it from where it is, with its sounds.");
        ImGui::SameLine(); if (ImGui::Button("|<")) { scrPlayT = 0; scrPrevT = -1; scrTyped.clear(); }
        ImGui::SameLine(); ImGui::AlignTextToFramePadding(); ImGui::Text("%5.1f s", scrPlayT); ImGui::SameLine(); ImGui::TextDisabled("of %.1f s", bd.length);
        int at = stackSel >= 0 ? stackSel + 1 : (int)sc.stack.size();   // new steps go after the picked one
        for (StepKind k : { StepKind::Picture, StepKind::Text, StepKind::Wait, StepKind::Sound, StepKind::Clear }) {
            ImGui::SameLine(); std::string l = std::string("+ ") + stepKindName(k);
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4((StepColor(k) & 0x00FFFFFF) | 0x80000000));
            if (ImGui::Button(l.c_str())) { sc.stack.insert(sc.stack.begin() + at, NewStep(sc, k, at - 1)); stackSel = at; scrItem = -1; StackChanged(sc, ch); bd = buildStack(sc.stack); scrPlayT = bd.starts[at]; scrPlaying = false; }
            ImGui::PopStyleColor();
        }
        ImGui::SameLine(); ImGui::TextDisabled("(after the picked step)");
        // ---- the list
        float h = std::max(80.f, height - ImGui::GetFrameHeightWithSpacing() - 2);
        ImGui::BeginChild("stack", ImVec2(0, h), ImGuiChildFlags_Borders);
        ImDrawList* dl = ImGui::GetWindowDrawList(); float rowH = 42 * ui, w = ImGui::GetContentRegionAvail().x;
        int drop = -1, moveFrom = -1, moveTo = -1, dup = -1;
        int playing = -1; for (int i = 0; i < (int)bd.starts.size(); i++) if (scrPlayT >= bd.starts[i]) playing = i;
        for (int i = 0; i < (int)sc.stack.size(); i++) {
            StackStep& st = sc.stack[i]; ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos(); bool picked = i == stackSel;
            ImGui::InvisibleButton("##step", ImVec2(w - 3 * ImGui::GetFrameHeight() - 20 * ui, rowH));
            bool hov = ImGui::IsItemHovered();
            if (ImGui::IsItemClicked()) {   // picked: the preview shows it (whole: faded in, typed)
                stackSel = i; scrItem = -1; scrPlaying = false;
                float show = bd.starts[i] + (st.kind == StepKind::Picture ? st.fade + (st.zoom ? st.zoomTime : 0) : st.kind == StepKind::Text ? (st.typeSpeed > 0 ? (float)st.text.size() / st.typeSpeed : 0) + 0.6f : 0.05f);
                scrPlayT = std::min(show, (i + 1 < (int)bd.starts.size() ? bd.starts[i + 1] : bd.length) - 0.05f); scrPrevT = scrPlayT;
            }
            if (ImGui::BeginDragDropSource()) { ImGui::SetDragDropPayload("PRIM_STEP", &i, sizeof i); ImGui::Text("%d. %s", i + 1, stepKindName(st.kind)); ImGui::EndDragDropSource(); }
            if (ImGui::BeginDragDropTarget()) { if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("PRIM_STEP")) { moveFrom = *(const int*)pl->Data; moveTo = i; } ImGui::EndDragDropTarget(); }
            if (ImGui::BeginPopupContextItem("##sctx")) {
                if (ImGui::MenuItem("Duplicate")) dup = i;
                if (ImGui::MenuItem("Delete")) drop = i;
                ImGui::EndPopup();
            }
            ImVec2 b(p.x + w - 3 * ImGui::GetFrameHeight() - 20 * ui, p.y + rowH);
            dl->AddRectFilled(p, b, picked ? IM_COL32(60, 85, 135, 230) : hov ? IM_COL32(52, 56, 66, 255) : IM_COL32(40, 43, 50, 255), 5.f);
            if (i == playing && scrPlaying) dl->AddRect(p, b, IM_COL32(255, 210, 70, 220), 5.f, 2.f, 0);
            dl->AddRectFilled(p, ImVec2(p.x + 5 * ui, b.y), StepColor(st.kind), 5.f, ImDrawFlags_RoundCornersLeft);
            float th = rowH - 8; ImVec2 tp(p.x + 12 * ui, p.y + 4);   // a little picture of the step
            dl->AddRectFilled(tp, ImVec2(tp.x + th * 1.5f, tp.y + th), IM_COL32(18, 20, 26, 255), 3.f);
            if (st.kind == StepKind::Picture && !st.file.empty()) { int iw = 0, ih = 0; ID3D11ShaderResourceView* im = PictureAt(st.file, uiClock, true, &iw, &ih); if (im && iw > 0 && ih > 0) { float k = std::min(th * 1.5f / iw, th / (float)ih), ww = iw * k, hh = ih * k; ImVec2 a(tp.x + (th * 1.5f - ww) * 0.5f, tp.y + (th - hh) * 0.5f); dl->AddImage((ImTextureID)(intptr_t)im, a, ImVec2(a.x + ww, a.y + hh)); } }
            else {
                const char* glyph = st.kind == StepKind::Text ? "Aa" : st.kind == StepKind::Wait ? "..." : st.kind == StepKind::Sound ? "~))" : st.kind == StepKind::Clear ? "fade" : "?";
                ImVec2 gs = ImGui::CalcTextSize(glyph); dl->AddText(ImVec2(tp.x + (th * 1.5f - gs.x) * 0.5f, tp.y + (th - gs.y) * 0.5f), StepColor(st.kind), glyph);
            }
            float tx = tp.x + th * 1.5f + 10 * ui;
            char head[64]; snprintf(head, sizeof head, "%d.  %s", i + 1, stepKindName(st.kind));
            dl->AddText(ImVec2(tx, p.y + 4), IM_COL32(235, 238, 245, 255), head);
            char when[48]; snprintf(when, sizeof when, "at %.1f s", i < (int)bd.starts.size() ? bd.starts[i] : 0.f);
            ImVec2 ws = ImGui::CalcTextSize(when); dl->AddText(ImVec2(b.x - ws.x - 8, p.y + 4), IM_COL32(150, 155, 168, 255), when);
            dl->PushClipRect(ImVec2(tx, p.y), ImVec2(b.x - 8, b.y), true);
            dl->AddText(ImVec2(tx, p.y + 4 + ImGui::GetTextLineHeight() + 2), IM_COL32(170, 178, 192, 255), StepSummary(st).c_str());
            dl->PopClipRect();
            ImGui::SameLine(); ImGui::BeginGroup();
            ImGui::BeginDisabled(i == 0); if (ImGui::ArrowButton("##u", ImGuiDir_Up)) { moveFrom = i; moveTo = i - 1; } ImGui::EndDisabled();
            ImGui::SameLine(); ImGui::BeginDisabled(i + 1 >= (int)sc.stack.size()); if (ImGui::ArrowButton("##d", ImGuiDir_Down)) { moveFrom = i; moveTo = i + 1; } ImGui::EndDisabled();
            ImGui::SameLine(); if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0))) drop = i;
            ImGui::EndGroup();
            ImGui::PopID();
        }
        if (sc.stack.empty()) Hint("An empty stack. Add steps above: a picture (it stays, or zooms in slowly), a text typed under it, a wait, a sound, or clear (all fades away). They play one after another, top to bottom; a new picture starts a new page.");
        ImGui::EndChild();
        if (moveFrom >= 0 && moveTo >= 0 && moveFrom != moveTo && moveFrom < (int)sc.stack.size() && moveTo < (int)sc.stack.size()) {
            StackStep s = sc.stack[moveFrom]; sc.stack.erase(sc.stack.begin() + moveFrom); sc.stack.insert(sc.stack.begin() + moveTo, s);
            if (stackSel == moveFrom) stackSel = moveTo; StackChanged(sc, ch);
        }
        if (dup >= 0) { sc.stack.insert(sc.stack.begin() + dup + 1, sc.stack[dup]); stackSel = dup + 1; StackChanged(sc, ch); }
        if (drop >= 0) { sc.stack.erase(sc.stack.begin() + drop); if (stackSel >= drop) stackSel--; StackChanged(sc, ch); }
    }

bool App::TextLookUI(float& weight, float& outline, uint32_t& outlineColor, int* font) {   // the font, thickness and outline (texts, buttons, credits, stack texts)
        bool c = false;
        if (font) { const char* fn[] = { "The engine's", "Display (Chakra Petch)", "Text (Barlow)", "Mono (Liberation Mono)" }; Prop("Font"); c |= ImGui::Combo("##tlf", font, fn, 4);
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Display: titles, buttons, labels. Text: sentences. Mono: every letter as wide - terminals, typed intros. (assets\\fonts next to the program)"); }
        Prop("Thickness"); c |= ImGui::SliderFloat("##tlw", &weight, 0, 1, weight <= 0 ? "normal" : "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Thicker letters (0: as the font is).");
        Prop("Outline"); c |= ImGui::SliderFloat("##tlo", &outline, 0, 1, outline <= 0 ? "none" : "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A line all around the outside of the letters (the letters stay whole, it is not drawn over them).");
        if (outline > 0) { Prop("Outline colour"); c |= ColorU32("##tloc", outlineColor); }
        return c;
    }

void App::StepProps(mc::Screen& sc, StackStep& s, bool& ch) {
        bool c = false; float ui = settings.uiScale;
        Prop("Step"); int k = (int)s.kind;
        if (ImGui::BeginCombo("##stk", stepKindName(s.kind))) { for (int i = 0; i < (int)StepKind::COUNT; i++) if (ImGui::Selectable(stepKindName((StepKind)i), i == k)) { s.kind = (StepKind)i; c = true; } ImGui::EndCombo(); }
        switch (s.kind) {
        case StepKind::Picture: {
            Prop("Picture"); c |= FileCombo("##stf", s.file, false);
            Prop("It"); int z = s.zoom ? 1 : 0; const char* zz[] = { "Stays", "Zooms in slowly" }; if (ImGui::Combo("##stz", &z, zz, 2)) { s.zoom = z == 1; c = true; }
            if (s.zoom) { Prop("  closer, to"); c |= ImGui::SliderFloat("##stzt", &s.zoomTo, 1.02f, 3, "x %.2f"); Prop("  over"); c |= ImGui::SliderFloat("##stzs", &s.zoomTime, 0.5f, 20, "%.1f s"); }
            Prop("Fades in over"); c |= ImGui::SliderFloat("##stfd", &s.fade, 0.05f, 4, "%.1f s");
            Prop("Where"); const char* pl[] = { "The whole screen", "The top part (text under it)", "The middle (a logo)" }; c |= ImGui::Combo("##stpl", &s.place, pl, 3);
            Hint(s.zoom ? "It fades in and slowly zooms in; the next step starts when the zoom is done." : "It fades in and stays; the next step (a text, say) starts right after it faded in.");
            Hint("A picture starts a new page: the picture and text before it fade away as it comes.");
            break; }
        case StepKind::Text: {
            ImGui::TextDisabled("Says"); c |= ImGui::InputTextMultiline("##stt", &s.text, ImVec2(-1, 90 * ui));
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("{game} {world} are filled in. New lines stay; long lines wrap.");
            Prop("Typed"); c |= ImGui::SliderFloat("##stts", &s.typeSpeed, 0, 80, s.typeSpeed <= 0 ? "all at once" : "%.0f letters/s");
            if (s.typeSpeed > 0) { Prop("Letter sound"); c |= SoundEdit("##stsn", s.sound, false); }
            Prop("Fades in over"); c |= ImGui::SliderFloat("##sttf", &s.textFade, 0.02f, 4, "%.2f s");
            Prop("Stays for"); c |= ImGui::SliderFloat("##sth", &s.hold, 0, 15, s.typeSpeed > 0 ? "%.1f s once typed" : "%.1f s once there");
            Prop("Where"); const char* pl[] = { "Bottom", "Middle", "Top", "Under the middle (a line under a title)" }; c |= ImGui::Combo("##stpl", &s.place, pl, 4);
            Prop("Comes with the text before"); c |= ImGui::Checkbox("##stk2", &s.keep);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: the text before stays (a title and a line under it: put them in different places).\nOff: it replaces the text before.");
            Prop("Size"); c |= ImGui::SliderFloat("##stsz", &s.textSize, 0.015f, 0.12f, "%.3f");
            Prop("Colour"); c |= ColorU32("##stc", s.color);
            Prop("Lined up"); const char* al[] = { "Left", "Middle", "Right" }; c |= ImGui::Combo("##sta", &s.align, al, 3);
            c |= TextLookUI(s.weight, s.outline, s.outlineColor, &s.font);
            Hint(s.typeSpeed > 0 ? "It is typed letter by letter, stays a while, then the next step. A new text replaces this one (it fades first), unless the new one comes with it." : "It fades in, stays a while, then the next step. A new text replaces this one, unless the new one comes with it.");
            break; }
        case StepKind::Wait: Prop("Waits"); c |= ImGui::SliderFloat("##stw", &s.hold, 0, 20, "%.1f s"); Hint("Nothing new for a while: what is there stays."); break;
        case StepKind::Sound: Prop("Sound"); c |= SoundEdit("##sts", s.sound, false); Prop("Then waits"); c |= ImGui::SliderFloat("##stw", &s.hold, 0, 20, "%.1f s"); Hint("It plays, and the next step starts after the wait (0: right away, while it plays)."); break;
        case StepKind::Clear: Prop("Fades away over"); c |= ImGui::SliderFloat("##stcf", &s.fade, 0.05f, 5, "%.1f s"); Hint("The picture and text that are there fade away (to the background)."); break;
        default: break;
        }
        if (c) StackChanged(sc, ch);
    }

void App::ScreenLayoutTab(mc::Screen& sc, bool& ch) {
        float ui = settings.uiScale, propW = 340 * ui, sp = ImGui::GetStyle().ItemSpacing.x;
        float aw = std::max(200.f, ImGui::GetContentRegionAvail().x - propW - sp), ah = ImGui::GetContentRegionAvail().y;
        ImGui::BeginChild("scrcanvas", ImVec2(aw, ah), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        {   // the canvas: the screen as it will look at the playhead; click an item to pick it, drag to move, the corner to resize
            float aspect = ScrAspect(&sc);
            float w = aw, h = w / aspect; if (h > ah * 0.58f) { h = ah * 0.58f; w = h * aspect; }
            ImVec2 o = ImGui::GetCursorScreenPos(); ScreenPreviewImage(w, h);
            ImDrawList* dl = ImGui::GetWindowDrawList(); ImGuiIO& io = ImGui::GetIO();
            ImGui::SetCursorScreenPos(o); ImGui::InvisibleButton("##scrcv", ImVec2(w, h));
            bool hov = ImGui::IsItemHovered(); ImVec2 m((io.MousePos.x - o.x) / w, (io.MousePos.y - o.y) / h);
            float t = (float)scrPlayT;
            auto rectOf = [&](const ScreenItem& it, ImVec2& a, ImVec2& b) {   // where it shows at the playhead (0..1)
                ItemPose p = itemPose(it, t); float age = std::max(0.f, t - it.showAt), k = (1 + it.grow * age) * std::max(0.01f, p.scale);
                float cx = p.x + it.w * 0.5f + it.driftX * age, cy = p.y + it.h * 0.5f + it.driftY * age;
                a = ImVec2(cx - it.w * 0.5f * k, cy - it.h * 0.5f * k); b = ImVec2(cx + it.w * 0.5f * k, cy + it.h * 0.5f * k);
            };
            auto there = [&](int i) { const ScreenItem& it = sc.items[i]; return it.kind != ScreenItemKind::Sound && (i == scrItem || itemShown(it, t) > 0.002f); };
            for (int i = 0; i < (int)sc.items.size(); i++) {
                if (!there(i)) continue;
                const ScreenItem& it = sc.items[i]; ImVec2 ra, rb; rectOf(it, ra, rb); ImVec2 a(o.x + ra.x * w, o.y + ra.y * h), b(o.x + rb.x * w, o.y + rb.y * h);
                bool picked = i == scrItem, gone = itemShown(it, t) <= 0.002f;
                dl->AddRect(a, b, picked ? IM_COL32(255, 200, 60, gone ? 110 : 255) : IM_COL32(255, 255, 255, 50), 0.f, picked ? 2.f : 1.f, ImDrawFlags_None);
                if (picked) dl->AddRectFilled(ImVec2(b.x - 7, b.y - 7), ImVec2(b.x + 1, b.y + 1), IM_COL32(255, 200, 60, 255));
                if (picked && !it.keys.empty()) dl->AddText(ImVec2(a.x + 3, a.y + 2), IM_COL32(255, 200, 60, 230), "keyframes");
            }
            if (hov && ImGui::IsMouseClicked(0)) {
                scrDragMode = 0;
                if (scrItem >= 0 && scrItem < (int)sc.items.size() && there(scrItem)) {   // the picked one's corner: resize
                    ImVec2 ra, rb; rectOf(sc.items[scrItem], ra, rb);
                    if (std::fabs(m.x - rb.x) * w < 9 && std::fabs(m.y - rb.y) * h < 9) scrDragMode = 2;
                }
                if (!scrDragMode) {
                    scrItem = -1;
                    for (int i = (int)sc.items.size() - 1; i >= 0; i--) { if (!there(i) || itemShown(sc.items[i], t) <= 0.002f) continue; ImVec2 ra, rb; rectOf(sc.items[i], ra, rb); if (m.x >= ra.x && m.x <= rb.x && m.y >= ra.y && m.y <= rb.y) { scrItem = i; break; } }
                    if (scrItem >= 0) scrDragMode = 1;
                }
                if (scrItem >= 0) {
                    const ScreenItem& it = sc.items[scrItem]; ItemPose p = itemPose(it, t);
                    scrDragX = m.x; scrDragY = m.y; scrOrig[0] = p.x; scrOrig[1] = p.y; scrOrig[2] = it.w; scrOrig[3] = it.h; scrOrig[4] = p.scale; scrOrig[5] = p.alpha;
                    if (!it.keys.empty()) scrPlaying = false;   // (moving it makes a keyframe here: hold still)
                }
            }
            if (scrDragMode && ImGui::IsMouseDown(0) && scrItem >= 0 && scrItem < (int)sc.items.size()) {
                ScreenItem& it = sc.items[scrItem]; float dx = m.x - scrDragX, dy = m.y - scrDragY;
                if (dx != 0 || dy != 0) {
                    bool keyed = !it.keys.empty();
                    if (scrDragMode == 1) {
                        float nx = scrOrig[0] + dx, ny = scrOrig[1] + dy;
                        if (io.KeyCtrl) { nx = std::round(nx * 40) / 40; ny = std::round(ny * 40) / 40; }   // Ctrl: on a grid
                        if (keyed) { ItemKey k; k.t = t; k.x = nx; k.y = ny; k.scale = scrOrig[4]; k.alpha = scrOrig[5]; for (const ItemKey& e : it.keys) if (std::fabs(e.t - t) < 0.02f) k.smooth = e.smooth; setKey(it, k); }
                        else { it.x = nx; it.y = ny; }
                    } else if (keyed) {   // resizing an animated one: its size at the playhead
                        ItemKey k; k.t = t; k.x = scrOrig[0]; k.y = scrOrig[1]; k.scale = std::max(0.05f, scrOrig[4] + dx / std::max(0.01f, it.w)); k.alpha = scrOrig[5];
                        for (const ItemKey& e : it.keys) if (std::fabs(e.t - t) < 0.02f) k.smooth = e.smooth; setKey(it, k);
                    } else {
                        float nw = scrOrig[2] + dx, nh = scrOrig[3] + dy;
                        if (io.KeyCtrl) { nw = std::round(nw * 40) / 40; nh = std::round(nh * 40) / 40; }
                        it.w = std::max(0.01f, nw); it.h = std::max(0.01f, nh);
                    }
                    ch = true;
                }
            }
            if (!ImGui::IsMouseDown(0)) scrDragMode = 0;
            ImGui::SetCursorScreenPos(ImVec2(o.x, o.y + h + 4));
            ImGui::TextDisabled("The screen at the playhead. Click to pick, drag to move, the corner resizes (Ctrl: on a grid). An item with keyframes gets a keyframe where you drag it.");
        }
        {   // made as a stack (steps one after another) or on a timeline (every item where you put it)
            int m = sc.useStack ? 0 : 1; ImGui::AlignTextToFramePadding(); ImGui::TextDisabled("Made as"); ImGui::SameLine();
            bool chm = ImGui::RadioButton("a stack", &m, 0); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Steps one after another (pictures, texts, waits, sounds): the timing works itself out. For intros.");
            ImGui::SameLine(); chm |= ImGui::RadioButton("a timeline", &m, 1); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Every item on a timeline, where you put it, with keyframes. For splash screens and anything free.");
            if (chm && sc.useStack != (m == 0)) {
                sc.useStack = m == 0;
                if (sc.useStack && sc.stack.empty()) {   // its texts, pictures and sounds become steps (at about the same times)
                    size_t before = sc.items.size(); sc.stack = stepsFromItems(sc.items); scrItem = -1;
                    if (!sc.stack.empty()) Toast("Its " + std::to_string(before - sc.items.size()) + " texts, pictures and sounds became steps" + (sc.items.empty() ? "" : " (the rest stays as items)"));
                }
                if (sc.useStack) sc.duration = buildStack(sc.stack).length;
                stackSel = -1; scrPlayT = 0; scrPrevT = -1; ch = true;
            }
        }
        if (sc.useStack) ScreenStack(sc, ch, ImGui::GetContentRegionAvail().y); else ScreenTimeline(sc, ch, ImGui::GetContentRegionAvail().y);
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("scrprops", ImVec2(propW, ah), ImGuiChildFlags_Borders);
        if (ImGui::Button("+ Item")) ImGui::OpenPopup("additem");
        if (ImGui::BeginPopup("additem")) {
            for (int k = 0; k < (int)ScreenItemKind::COUNT; k++) if (ImGui::Selectable(screenItemKindName((ScreenItemKind)k))) {
                ScreenItem it; it.kind = (ScreenItemKind)k; it.name = screenItemKindName(it.kind); it.x = 0.35f; it.y = 0.4f;
                if (it.kind == ScreenItemKind::Text) it.text = "Text";
                if (it.kind == ScreenItemKind::Button) { it.text = "Button"; it.h = 0.07f; it.textSize = 0.036f; }
                if (it.kind == ScreenItemKind::Options) { it.x = 0.1f; it.y = 0.15f; it.w = 0.8f; it.h = 0.7f; it.textSize = 0.032f; }
                if (it.kind == ScreenItemKind::SaveSlots) { it.x = 0.1f; it.y = 0.18f; it.w = 0.8f; it.h = 0.6f; it.textSize = 0.034f; }
                if (it.kind == ScreenItemKind::Credits) { it.text = "# Thanks\nfor playing"; it.y = 0.1f; it.w = 0.5f; it.h = 0.8f; it.x = 0.25f; }
                if (it.kind == ScreenItemKind::Panel || it.kind == ScreenItemKind::Image) { it.w = 0.3f; it.h = 0.3f; }
                if (it.kind == ScreenItemKind::Frame) { it.x = it.y = 0; it.w = it.h = 1; it.text = "Title"; it.textSize = 0.036f; it.font = 1; it.col.fill = 0x0B1E26; it.col.fillAlpha = 0.9f; it.col.accent = 0xD2F0F6; it.col.dim = 0x8CB4C0; it.col.picked = 0x0C1418; }
                if (it.kind == ScreenItemKind::TargetLines) { it.x = 0.3f; it.y = 0.3f; it.w = 0.2f; it.h = 0.4f; it.slots = 7; it.col.accent = 0x0E2630; }
                if (it.kind == ScreenItemKind::Rings) { it.x = -0.1f; it.y = -0.32f; it.w = 1.2f; it.h = 1.56f; it.speed = 0.035f; it.col.fill = 0x161E23; it.col.accent = 0x7E8E98; it.col.picked = 0xE6FAFF; it.col.dim = 0x2E3A42; }
                if (it.kind == ScreenItemKind::Veins) { it.x = 0; it.y = 0; it.w = 1; it.h = 1; it.col.accent = 0x2E78FF; it.col.picked = 0xBFE8FF; }
                if (it.kind == ScreenItemKind::CodeCloud) { it.x = 0.02f; it.y = 0.03f; it.w = 0.96f; it.h = 0.94f; it.col.accent = 0x6FD8FF; it.col.text = 0xE6F6FF; it.col.picked = 0x2E78FF; it.col.dim = 0xFFB050; it.col.fill = 0x8E7BFF; it.codeRates = "0:2"; }
                if (it.kind == ScreenItemKind::Signal) { it.x = 0; it.y = 0.4f; it.w = 1; it.h = 0.2f; it.col.accent = 0x6FD8FF; }
                if (it.kind == ScreenItemKind::Flare) { it.x = 0.45f; it.y = 0.45f; it.w = 0.1f; it.h = 0.1f; it.col.accent = 0xBFE4FF; it.flareKeys = "0:1"; }
                if (it.kind == ScreenItemKind::Shadow) { it.x = -0.1f; it.y = 0.05f; it.w = 1.2f; it.h = 0.5f; it.col.fill = 0x020306; it.col.accent = 0x6FA8D8; it.shadowFrom = 0; it.shadowTime = 12; }
                if (it.kind == ScreenItemKind::Dust) { it.x = 0; it.y = 0; it.w = 1; it.h = 1; it.col.accent = 0xBFD8EA; }
                if (it.kind == ScreenItemKind::Grid) { it.x = 0; it.y = 0; it.w = 1; it.h = 1; it.col.accent = 0x3A8CFF; it.col.dim = 0x5A86B0; }
                if (it.kind == ScreenItemKind::Minimap) { it.x = 0.06f; it.y = 0.3f; it.w = 0.88f; it.h = 0.62f; }
                if (it.kind == ScreenItemKind::Messages) { it.x = 0.06f; it.y = 0.07f; it.w = 0.88f; it.h = 0.2f; it.textSize = 0.07f; it.font = 2; it.col.fillAlpha = 0.75f; }
                if (it.kind == ScreenItemKind::HudPart) { it.x = 0.06f; it.y = 0.06f; it.w = 0.5f; it.h = 0.12f; for (const HudPlane& p : hud.planes) if (!p.elements.empty()) { it.text = p.elements[0].name; break; } }
                if (it.kind == ScreenItemKind::Gallery) { it.x = 0.05f; it.y = 0.15f; it.w = 0.9f; it.h = 0.67f; it.image = "gallery"; it.textSize = 0.026f; it.font = 1; it.col.fill = 0x0A1216; it.col.fillAlpha = 0.7f; }
                sc.items.push_back(it); scrItem = (int)sc.items.size() - 1; ch = true;
            }
            ImGui::EndPopup();
        }
        if (scrItem >= 0 && scrItem < (int)sc.items.size()) {
            ImGui::SameLine(); if (ImGui::ArrowButton("##up", ImGuiDir_Up) && scrItem > 0) { std::swap(sc.items[scrItem], sc.items[scrItem - 1]); scrItem--; ch = true; }
            ImGui::SameLine(); if (ImGui::ArrowButton("##dn", ImGuiDir_Down) && scrItem + 1 < (int)sc.items.size()) { std::swap(sc.items[scrItem], sc.items[scrItem + 1]); scrItem++; ch = true; }
            ImGui::SameLine(); if (ImGui::Button("Copy##it")) { ScreenItem c = sc.items[scrItem]; c.name += " copy"; c.x += 0.02f; c.y += 0.02f; sc.items.push_back(c); scrItem = (int)sc.items.size() - 1; ch = true; }
            ImGui::SameLine(); if (ImGui::Button("Delete##it")) { sc.items.erase(sc.items.begin() + scrItem); scrItem = -1; ch = true; }
        }
        ImGui::Separator();
        if (scrItem >= 0 && scrItem < (int)sc.items.size()) ScreenItemProps(sc.items[scrItem], ch);
        else if (sc.useStack && stackSel >= 0 && stackSel < (int)sc.stack.size()) { ImGui::SeparatorText(("Step " + std::to_string(stackSel + 1)).c_str()); StepProps(sc, sc.stack[stackSel], ch); }
        else ImGui::TextDisabled(sc.useStack ? "Pick a step in the stack (or an item on the canvas)." : "Pick an item (on the canvas or in the list).");
        ImGui::EndChild();
    }

void App::ScreenItemProps(ScreenItem& it, bool& ch) {
        float ui = settings.uiScale;
        Prop("Name"); ch |= ImGui::InputText("##sin", &it.name);
        Prop("Kind"); if (ImGui::BeginCombo("##sik", screenItemKindName(it.kind))) { for (int k = 0; k < (int)ScreenItemKind::COUNT; k++) if (ImGui::Selectable(screenItemKindName((ScreenItemKind)k), (int)it.kind == k)) { it.kind = (ScreenItemKind)k; ch = true; } ImGui::EndCombo(); }
        if (it.kind == ScreenItemKind::Sound) {   // a sound cue: what, and when
            Prop("Sound"); ch |= SoundEdit("##sisnd", it.sound, false);
            Prop("Plays at"); ch |= ImGui::DragFloat("##sisat", &it.showAt, 0.01f, 0, 600, "%.2f s");
            Hint("It plays once when its time comes (drag its bar on the timeline). Press Play below the canvas to hear it with the rest.");
            return;
        }
        if (!it.keys.empty()) Hint("Its place, size and see-through come from its keyframes (below). Place / Size here: its size without them.");
        Prop("Place"); { float v[2] = { it.x, it.y }; if (ImGui::DragFloat2("##sip", v, 0.002f, -0.5f, 1.5f, "%.3f")) { it.x = v[0]; it.y = v[1]; ch = true; } }
        Prop("Size"); { float v[2] = { it.w, it.h }; if (ImGui::DragFloat2("##sis", v, 0.002f, 0.01f, 2, "%.3f")) { it.w = v[0]; it.h = v[1]; ch = true; } }
        if (it.kind == ScreenItemKind::Frame) {
            Prop("Title"); ch |= ImGui::InputText("##sift", &it.text); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Shown in the frame, top left ({file} and the rest are filled in). Empty: none.");
            const char* st[] = { "Scan visor (lines, notches, ticks)", "Metal plate (bolts, a title tab)" }; Prop("Look"); ch |= ImGui::Combo("##sifs", &it.style, st, 2);
            Hint("Usually the whole screen (place 0 0, size 1 1). Outside it is black; the scan visor's middle (or the plate's) shows what is behind.");
        }
        if (it.kind == ScreenItemKind::TargetLines) { Prop("Lines"); ch |= ImGui::SliderInt("##sitl", &it.slots, 1, 12); Hint("They fan out from its top right corner (put that on what is being scanned) to its left and bottom edges, growing out one after another when it appears; a dot at each end."); }
        if (it.kind == ScreenItemKind::Rings) { Prop("Turns"); ch |= ImGui::SliderFloat("##siri", &it.speed, 0, 0.3f, "%.3f turns/s"); Hint("Rings around its middle, every other one turning the other way; a glow in the middle (Picked colour). Make it bigger than the screen for a tunnel."); }
        if (it.kind == ScreenItemKind::CodeCloud) {
            auto text = [&](const char* label, const char* id, std::string& v, const char* hint, const char* tip) {
                Prop(label); char bb[1024]; snprintf(bb, sizeof bb, "%s", v.c_str()); ImGui::SetNextItemWidth(-1); if (ImGui::InputTextWithHint(id, hint, bb, sizeof bb)) { v = bb; ch = true; }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip); };
            text("How fast", "##scr", it.codeRates, "4.4:3 13:2 15:16", "\"seconds:words a second\" pairs; the speed changes smoothly between them (before the first: none come)");
            text("Beats", "##scbt", it.codeBeats, "1.05 2.9 4.0", "Seconds, apart by spaces: one word comes on each");
            if (ImGui::SmallButton("+ a beat here (the playhead)")) { char bb[32]; snprintf(bb, sizeof bb, "%s%.2f", it.codeBeats.empty() ? "" : " ", (float)screenT); it.codeBeats += bb; ch = true; }
            Prop("Words start corrupting"); ch |= ImGui::DragFloat("##scc", &it.codeCorrupt, 0.01f, 0, 600, it.codeCorrupt > 0 ? "%.2f s" : "never");
            Prop("Burst outward at"); ch |= ImGui::DragFloat("##scb", &it.codeBurst, 0.01f, 0, 600, it.codeBurst > 0 ? "%.2f s" : "never");
            Prop("Size"); ch |= ImGui::SliderFloat("##scz", &it.codeSize, 0.3f, 3, "x %.2f");
            Prop("Pattern"); ch |= ImGui::SliderInt("##scs", &it.codeSeed, 1, 200);
            text("Words", "##scw", it.codeWords, "(the ready-made code words)", "Your own words, apart by spaces (empty: the ready-made made-up code). Each comes once before any comes again.");
            Hint("Made-up code popping up one word at a time, each in a free spot, in a random order: mostly small, some bigger, some standing up. Colours: Accent, Text, Picked, Dim (the four mixed); corrupted words: Fill.");
        }
        if (it.kind == ScreenItemKind::Flare) {
            Prop("Brightness"); { char bb[512]; snprintf(bb, sizeof bb, "%s", it.flareKeys.c_str()); ImGui::SetNextItemWidth(-1); if (ImGui::InputTextWithHint("##sfk", "0:0 30:0.6 52.5:3 55:1", bb, sizeof bb)) { it.flareKeys = bb; ch = true; } }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("\"seconds:brightness\" pairs, changing smoothly between them. 1: bright; above 1: blinding (the whole screen washes white)");
            if (ImGui::SmallButton("+ the brightness now, here (the playhead)")) { char bb[48]; snprintf(bb, sizeof bb, "%s%.2f:%.2f", it.flareKeys.empty() ? "" : " ", (float)screenT, flareAt(it, screenT)); it.flareKeys += bb; ch = true; }
            Prop("Flickers on beats"); { char bb[512]; snprintf(bb, sizeof bb, "%s", it.flareBeats.c_str()); ImGui::SetNextItemWidth(-1); if (ImGui::InputTextWithHint("##sfb", "21.85 26.2", bb, sizeof bb)) { it.flareBeats = bb; ch = true; } }
            Prop("Streak"); ch |= ImGui::SliderFloat("##sfs", &it.flareStreak, 0, 1.5f, "%.2f of the width");
            Hint("A light in the middle of its box: a white core, a glow and a long flat streak in the Accent colour.");
        }
        if (it.kind == ScreenItemKind::Shadow) {
            Prop("Comes in at"); ch |= ImGui::DragFloat("##shf", &it.shadowFrom, 0.01f, 0, 600, "%.2f s");
            Prop("Takes to pass"); ch |= ImGui::DragFloat("##sht", &it.shadowTime, 0.01f, 0.5f, 120, "%.2f s");
            Prop("Shape"); ch |= ImGui::SliderInt("##shs", &it.shadowSeed, 1, 100);
            Hint("Something vast and dark passing across its box from right to left: a long body, a ridge along its back, a faint lit edge (Accent). Its body: the Fill colour. Put it over a light to hide it.");
        }
        if (it.kind == ScreenItemKind::Minimap) {
            Prop("Shows around you"); ch |= ImGui::SliderFloat("##smr", &it.mapRange, 6, 120, "%.0f blocks");
            Prop("Looks down"); ch |= ImGui::SliderFloat("##smt", &it.mapTilt, 10, 90, "%.0f degrees");
            Prop("Turns with you"); ch |= ImGui::Checkbox("##smturn", &it.mapTurns);
            Hint("The minimap of the rooms around you (the map cameras' rooms), as on the HUD. On the DS bottom screen it takes the minimap off the visor.");
        }
        if (it.kind == ScreenItemKind::Messages) {
            Prop("Backing"); ch |= ImGui::Checkbox("##smf", &it.filled); ImGui::SameLine(); ImGui::TextUnformatted("Frame"); ImGui::SameLine(); ch |= ImGui::Checkbox("##smfr", &it.frame);
            { const char* al[] = { "Left", "Middle", "Right" }; Prop("Lined up"); ch |= ImGui::Combo("##smal", &it.align, al, 3); }
            { const char* va[] = { "Top", "Middle", "Bottom" }; Prop("Up / down"); ch |= ImGui::Combo("##smva", &it.valign, va, 3); }
            Hint("The game's text pop-ups (item banners, trigger zones' messages) show here instead of over the game - the title in the Accent colour, the text below it. The editor shows a sample.");
        }
        if (it.kind == ScreenItemKind::HudPart) {
            Prop("HUD element"); if (ImGui::BeginCombo("##shp", it.text.empty() ? "(pick one)" : it.text.c_str())) {
                for (const HudPlane& p : hud.planes) for (const HudElement& e : p.elements) { ImGui::PushID(&e); if (ImGui::Selectable((e.name + "   (" + hudKindName(e.kind) + ", on " + p.name + ")").c_str(), it.text == e.name)) { it.text = e.name; ch = true; } ImGui::PopID(); }
                ImGui::EndCombo();
            }
            Hint("This HUD element is drawn here, fitted to the box, and leaves the visor while the DS render mode is on.");
        }
        if (it.kind == ScreenItemKind::Grid) {
            Prop("Lines across"); ch |= ImGui::SliderInt("##sgc", &it.gridCells, 4, 80);
            Prop("Drawings"); ch |= ImGui::SliderFloat("##sgs", &it.gridSchem, 0, 1, it.gridSchem <= 0.01f ? "none" : "%.2f");
            Prop("Drift"); ch |= ImGui::SliderFloat("##sgd", &it.gridDrift, 0, 0.5f, it.gridDrift <= 0.001f ? "still" : "%.2f cells a second");
            Prop("Pattern"); ch |= ImGui::SliderInt("##sgp", &it.gridSeed, 1, 999);
            Hint("A terminal's backdrop: faint grid lines drifting slowly, every 4th a little brighter, with technical drawings in them\n(outlines, circles, measuring lines, crosshairs, little code labels). Accent colour: the lines and drawings; Dim: the labels.");
        }
        if (it.kind == ScreenItemKind::Dust) {
            Prop("How many"); ch |= ImGui::SliderInt("##sdc", &it.dustCount, 0, 300);
            Prop("Drift"); ch |= ImGui::SliderFloat("##sds", &it.dustSpeed, 0, 0.05f, "%.3f");
            Hint("Specks drifting slowly up through its box, twinkling (Accent colour).");
        }
        if (it.kind == ScreenItemKind::Signal) {
            Prop("Beats"); { char bb[512]; snprintf(bb, sizeof bb, "%s", it.sigBeats.c_str()); ImGui::SetNextItemWidth(-1); if (ImGui::InputTextWithHint("##ssb", "1.05 2.9 4.0", bb, sizeof bb)) { it.sigBeats = bb; ch = true; } }
            if (ImGui::SmallButton("+ a beat here (the playhead)##sg")) { char bb[32]; snprintf(bb, sizeof bb, "%s%.2f", it.sigBeats.empty() ? "" : " ", (float)screenT); it.sigBeats += bb; ch = true; }
            Prop("Clips hard from"); ch |= ImGui::DragFloat("##ssc", &it.sigClip, 0.01f, 0, 600, it.sigClip > 0 ? "%.2f s" : "never");
            Prop("Spike height"); ch |= ImGui::SliderFloat("##ssa", &it.sigAmp, 0.02f, 0.5f, "%.2f");
            Hint("A signal line across the middle of its box (Accent colour): flat, a spike on each beat, clipping into hard square spikes from the set time.");
        }
        if (it.kind == ScreenItemKind::Veins) {
            Prop("Creep in from"); ch |= ImGui::DragFloat("##svf", &it.veinFrom, 0.01f, 0, 600, "%.2f s");
            Prop("All the way in at"); ch |= ImGui::DragFloat("##svu", &it.veinFull, 0.01f, 0, 600, "%.2f s");
            Prop("Burst outward at"); ch |= ImGui::DragFloat("##svb", &it.veinBurst, 0.01f, 0, 600, "%.2f s"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("0: they never burst (they stay)");
            Prop("Beats (pulses)"); { char bb[256]; snprintf(bb, sizeof bb, "%s", it.veinPulses.c_str()); ImGui::SetNextItemWidth(-1); if (ImGui::InputTextWithHint("##svp", "8.75 13.05", bb, sizeof bb)) { it.veinPulses = bb; ch = true; } }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Seconds, apart by spaces. A light runs through the veins on each (and they jump closer); before they creep in, the glow in the middle throbs.");
            if (ImGui::SmallButton("+ a beat here (the playhead)")) { char bb[32]; snprintf(bb, sizeof bb, "%s%.2f", it.veinPulses.empty() ? "" : " ", (float)screenT); it.veinPulses += bb; ch = true; }
            Prop("How many"); ch |= ImGui::SliderInt("##svc", &it.veinCount, 1, 30);
            Prop("Thickness"); ch |= ImGui::SliderFloat("##svt", &it.veinThick, 0.5f, 12, "%.1f px");
            Prop("How far in"); ch |= ImGui::SliderFloat("##svr", &it.veinReach, 0.1f, 1, "%.2f");
            Prop("Pattern"); ch |= ImGui::SliderInt("##svs", &it.veinSeed, 1, 200);
            Hint("Glowing veins creeping in from the edges of its box toward its middle (make it the whole screen). Veins: the Accent colour; the light in them and the glow in the middle: the Picked colour.");
        }
        if (it.kind == ScreenItemKind::Gallery) {
            Prop("Folder"); ch |= ImGui::InputText("##sigf", &it.image);
            Hint(("Its pictures: PNG, JPG or GIF files in " + ScreensDir() + "/" + (it.image.empty() ? std::string("gallery") : it.image) + " (by name; the name is the caption, _ and - become spaces). Left / right or the arrows flip them.").c_str());
        }
        bool hasText = it.kind == ScreenItemKind::Text || it.kind == ScreenItemKind::Button || it.kind == ScreenItemKind::Credits;
        if (hasText) {
            Prop(it.kind == ScreenItemKind::Credits ? "The roll" : "Says");
            if (it.kind == ScreenItemKind::Button) ch |= ImGui::InputText("##sit", &it.text); else ch |= ImGui::InputTextMultiline("##sit", &it.text, ImVec2(-1, (it.kind == ScreenItemKind::Credits ? 160 : 60) * ui));
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("{game} {world} are filled in.%s", it.kind == ScreenItemKind::Credits ? "\nA line starting with \"# \" is a heading." : "");
        }
        if (it.kind != ScreenItemKind::Panel && it.kind != ScreenItemKind::Image && it.kind != ScreenItemKind::TargetLines && it.kind != ScreenItemKind::Rings && it.kind != ScreenItemKind::Veins && it.kind != ScreenItemKind::CodeCloud && it.kind != ScreenItemKind::Signal && it.kind != ScreenItemKind::Flare && it.kind != ScreenItemKind::Shadow && it.kind != ScreenItemKind::Dust && it.kind != ScreenItemKind::Minimap && it.kind != ScreenItemKind::HudPart) { Prop("Text size"); ch |= ImGui::SliderFloat("##sitz", &it.textSize, 0.01f, 0.2f, "%.3f of the height"); }
        if (hasText) { const char* al[] = { "Left", "Middle", "Right" }; Prop("Lined up"); ch |= ImGui::Combo("##sia", &it.align, al, 3); }
        if (it.kind == ScreenItemKind::Text) { const char* va[] = { "Top", "Middle", "Bottom" }; Prop("Up / down"); ch |= ImGui::Combo("##siva", &it.valign, va, 3); }
        if (hasText || it.kind == ScreenItemKind::SaveSlots || it.kind == ScreenItemKind::Frame || it.kind == ScreenItemKind::Gallery) ch |= TextLookUI(it.weight, it.outline, it.outlineColor, &it.font);
        if (it.kind == ScreenItemKind::Image) {
            Prop("Picture"); ch |= FileCombo("##sii", it.image, false);
            Prop("Sharp pixels"); ch |= ImGui::Checkbox("##siish", &it.sharp);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pixel art: drawn bigger, each pixel stays a crisp square (not smoothed).");
            char tb[256]; std::snprintf(tb, sizeof tb, "%s", it.text.c_str()); Prop("Until it's there"); ImGui::SetNextItemWidth(-1);
            if (ImGui::InputTextWithHint("##siis", "(nothing)", tb, sizeof tb)) { it.text = tb; ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("A text shown in its place while the picture isn't in the screens folder yet (a logo you are still making).");
        }
        if (it.kind == ScreenItemKind::Button) {
            Prop("Does"); if (ImGui::BeginCombo("##siact", screenActName(it.act))) { for (int k = 0; k < (int)ScreenAct::COUNT; k++) if (ImGui::Selectable(screenActName((ScreenAct)k), (int)it.act == k)) { it.act = (ScreenAct)k; ch = true; } ImGui::EndCombo(); }
            if (it.act == ScreenAct::GoTo) { Prop("Screen"); if (ImGui::BeginCombo("##sitg", it.target.empty() ? "(pick one)" : it.target.c_str())) { for (const mc::Screen& s : screens.screens) if (ImGui::Selectable(s.name.c_str(), s.name == it.target)) { it.target = s.name; ch = true; } ImGui::EndCombo(); } }
            if (it.act == ScreenAct::Continue) Hint("Goes on from the newest save file (on the death screen: this file's last save). Greyed out while there is none.");
            if (it.act == ScreenAct::Title) Hint("Back to the splash, at its end: the title waiting for start (pressing start goes on to the screen after it again).");
            if (it.act == ScreenAct::NewGame) Hint("Opens the Files screen (pick a file: an empty one starts a new game). Without a Files screen: a new game in File 1.");
        }
        if (it.kind == ScreenItemKind::Options) {
            const auto& gs = optionGroups(); int cur = 0; for (int k = 0; k < (int)gs.size(); k++) if (gs[k] == it.group) cur = k + 1;
            Prop("Shows"); if (ImGui::BeginCombo("##sio", cur ? gs[cur - 1].c_str() : "All three (as tabs)")) {
                if (ImGui::Selectable("All three (as tabs)", cur == 0)) { it.group.clear(); ch = true; }
                for (int k = 0; k < (int)gs.size(); k++) if (ImGui::Selectable(gs[k].c_str(), cur == k + 1)) { it.group = gs[k]; ch = true; }
                ImGui::EndCombo();
            }
        }
        if (it.kind == ScreenItemKind::Credits) { Prop("Speed"); ch |= ImGui::SliderFloat("##sisp", &it.speed, 0.005f, 0.3f, "%.3f screens/s"); }
        if (it.kind == ScreenItemKind::SaveSlots) { const char* ly[] = { "Rows (top to bottom)", "Cards side by side" }; Prop("Layout"); ch |= ImGui::Combo("##sicd", &it.cards, ly, 2); }
        if (it.kind == ScreenItemKind::Button || (it.kind == ScreenItemKind::SaveSlots && it.cards == 0)) {
            const char* bs[] = { "Visor bar", "Corruption box" }; Prop("Look"); ch |= ImGui::Combo("##sibs", &it.style, bs, 2);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Visor bar: a lit bar with a little arrow when picked.\nCorruption box: a framed box (like Metroid Prime 3's [ Play Game ]), the picked one lit in the Picked colour with a shimmer passing over it.");
        }
        if (it.kind == ScreenItemKind::Panel || it.kind == ScreenItemKind::Button || (it.kind == ScreenItemKind::SaveSlots && it.style == 1)) {
            Prop("Fill fades right"); ch |= ImGui::SliderFloat("##siff", &it.fillFade, 0, 1, it.fillFade <= 0.001f ? "no (even)" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The fill is strongest on the left and fades toward the right (1: gone at the right) - what is behind shows through.");
        }
        if (it.kind == ScreenItemKind::Button) {
            Prop("Own transition"); ch |= ImGui::Checkbox("##siot", &it.ownTrans);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Where it leads, it goes with this transition (instead of the screens' own).");
            if (it.ownTrans) { ImGui::PushID("sitr"); ch |= TransEdit("Transition", it.trans); ImGui::PopID(); }
            char tb[256]; std::snprintf(tb, sizeof tb, "%s", it.tip.c_str()); Prop("Tip"); ImGui::SetNextItemWidth(-1);
            if (ImGui::InputTextWithHint("##sitip", "(none)", tb, sizeof tb)) { it.tip = tb; ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("What it does, in a line. A text with {tip} in it shows the picked button's tip.");
        }
        if (it.kind == ScreenItemKind::SaveSlots) { Prop("Files"); ch |= ImGui::SliderInt("##sisl", &it.slots, 1, 12); Hint("Picking an empty file starts a new game in it; a used one goes on from its last save. Delete twice erases one. Games save only at Save Stations."); }
        ImGui::SeparatorText("Colours");
        ScreenColors& c = it.col;
        if (it.kind == ScreenItemKind::TargetLines) { Prop("Lines"); ch |= ColorU32("##sca", c.accent); }
        else if (it.kind == ScreenItemKind::Rings) { Prop("Dark rings"); ch |= ColorU32("##scf", c.fill); Prop("Bright rings"); ch |= ColorU32("##sca", c.accent); Prop("Edges"); ch |= ColorU32("##scd", c.dim); Prop("Glow"); ch |= ColorU32("##scp", c.picked); }
        else if (it.kind == ScreenItemKind::Veins) { Prop("Veins"); ch |= ColorU32("##scva", c.accent); Prop("Light, glow"); ch |= ColorU32("##scvp", c.picked); }
        else if (it.kind == ScreenItemKind::CodeCloud) { Prop("Words 1"); ch |= ColorU32("##sccA", c.accent); Prop("Words 2"); ch |= ColorU32("##sccT", c.text); Prop("Words 3"); ch |= ColorU32("##sccP", c.picked); Prop("Words 4 (few)"); ch |= ColorU32("##sccD", c.dim); Prop("Corrupted"); ch |= ColorU32("##sccF", c.fill); }
        else if (it.kind == ScreenItemKind::Signal) { Prop("Line"); ch |= ColorU32("##sgA", c.accent); }
        else if (it.kind == ScreenItemKind::Flare) { Prop("Glow, streak"); ch |= ColorU32("##sfA", c.accent); }
        else if (it.kind == ScreenItemKind::Shadow) { Prop("Body"); ch |= ColorU32("##shF", c.fill); Prop("Lit edge"); ch |= ColorU32("##shA", c.accent); }
        else if (it.kind == ScreenItemKind::Dust) { Prop("Specks"); ch |= ColorU32("##sdA", c.accent); }
        else if (it.kind == ScreenItemKind::Grid) { Prop("Lines, drawings"); ch |= ColorU32("##sgA", c.accent); Prop("Labels"); ch |= ColorU32("##sgD", c.dim); }
        else if (it.kind == ScreenItemKind::Minimap || it.kind == ScreenItemKind::HudPart) { ImGui::TextDisabled("(its own, from the map / the HUD)"); }
        else if (it.kind == ScreenItemKind::Messages) { Prop("Text"); ch |= ColorU32("##smct", c.text); Prop("Title, frame"); ch |= ColorU32("##smca", c.accent); Prop("Backing"); ch |= ColorU32("##smcf", c.fill); Prop("Backing strength"); ch |= ImGui::SliderFloat("##smcfa", &c.fillAlpha, 0, 1, "%.2f"); }
        else if (it.kind == ScreenItemKind::Frame || it.kind == ScreenItemKind::Gallery) {
            Prop("Text"); ch |= ColorU32("##sct", c.text); Prop("Lines"); ch |= ColorU32("##sca", c.accent); Prop(it.kind == ScreenItemKind::Frame ? "Readouts" : "Dim"); ch |= ColorU32("##scd", c.dim);
            Prop(it.kind == ScreenItemKind::Frame ? (it.style ? "Metal" : "Bezel") : "Backing"); ch |= ColorU32("##scf", c.fill); Prop("Fill strength"); ch |= ImGui::SliderFloat("##scfa", &c.fillAlpha, 0, 1, "%.2f");
            if (it.kind == ScreenItemKind::Gallery || it.style == 1) { Prop(it.kind == ScreenItemKind::Frame ? "Title tab" : "Picked arrow"); ch |= ColorU32("##scp", c.picked); }
        }
        bool ownColours = it.kind == ScreenItemKind::TargetLines || it.kind == ScreenItemKind::Rings || it.kind == ScreenItemKind::Frame || it.kind == ScreenItemKind::Gallery || it.kind == ScreenItemKind::Veins || it.kind == ScreenItemKind::CodeCloud || it.kind == ScreenItemKind::Signal || it.kind == ScreenItemKind::Flare || it.kind == ScreenItemKind::Shadow || it.kind == ScreenItemKind::Dust;
        if (!ownColours) {   // (the rest: text, accent, and what each has)
        if (it.kind != ScreenItemKind::Panel && (it.kind != ScreenItemKind::Image || !it.text.empty())) { Prop("Text"); ch |= ColorU32("##sct", c.text); }
        Prop("Accent"); ch |= ColorU32("##sca", c.accent);
        if (it.kind == ScreenItemKind::Button || it.kind == ScreenItemKind::Options || (it.kind == ScreenItemKind::Text && it.code)) { if (it.kind != ScreenItemKind::Text) { Prop("Picked"); ch |= ColorU32("##scp", c.picked); } Prop("Dim"); ch |= ColorU32("##scd", c.dim); }
        if (it.kind == ScreenItemKind::Panel || it.kind == ScreenItemKind::Button) {
            Prop("Fill"); ch |= ColorU32("##scf", c.fill); Prop("Fill strength"); ch |= ImGui::SliderFloat("##scfa", &c.fillAlpha, 0, 1, "%.2f");
            Prop("Filled"); ch |= ImGui::Checkbox("##sfl", &it.filled); ImGui::SameLine(); ImGui::TextUnformatted("Frame"); ImGui::SameLine(); ch |= ImGui::Checkbox("##sfr", &it.frame);
            Prop("Round corners"); ch |= ImGui::SliderFloat("##sro", &it.rounding, 0, 1, "%.2f"); Prop("Frame width"); ch |= ImGui::SliderFloat("##sbw", &it.border, 0.5f, 8, "%.1f px");
        }
        if (it.kind == ScreenItemKind::Panel || it.kind == ScreenItemKind::Button || it.kind == ScreenItemKind::SaveSlots) { Prop("Bracket corners"); ch |= ImGui::Checkbox("##sbc", &it.corners); }
        if (it.kind == ScreenItemKind::Button || it.kind == ScreenItemKind::SaveSlots) {
            Prop("Picked: filled"); ch |= ImGui::SliderFloat("##spf", &it.pickFill, 0, 1, it.pickFill >= 0.99f ? "a solid bar" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("How strongly the picked one fills with the accent colour. A solid bar: set Picked (the text colour) dark.\nCorruption box: with the Picked colour (its text stays the Text colour).");
        }
        if (it.kind == ScreenItemKind::SaveSlots && it.style == 1) { Prop("Picked"); ch |= ColorU32("##scp2", c.picked); Prop("Fill"); ch |= ColorU32("##scf2", c.fill); Prop("Fill strength"); ch |= ImGui::SliderFloat("##scfa2", &c.fillAlpha, 0, 1, "%.2f"); Prop("Dim"); ch |= ColorU32("##scd2", c.dim); }
        }
        Prop("See-through"); { float op = 1 - it.alpha; if (ImGui::SliderFloat("##sial", &op, 0, 1, "%.2f")) { it.alpha = 1 - op; ch = true; } }
        ImGui::SeparatorText("Timing");
        Prop("Appears at"); ch |= ImGui::SliderFloat("##tsa", &it.showAt, 0, 60, it.showAt <= 0 ? "right away" : "%.1f s");
        Prop("Goes at"); ch |= ImGui::SliderFloat("##tha", &it.hideAt, 0, 60, it.hideAt <= 0 ? "stays" : "%.1f s");
        Prop("Fades in over"); ch |= ImGui::SliderFloat("##tfd", &it.fade, 0, 5, "%.2f s");
        Prop("Fades out over"); { float fo = it.fadeOutTime(); if (ImGui::SliderFloat("##tfo", &fo, 0, 5, "%.2f s")) { it.fadeOut = fo; ch = true; } }
        if (it.kind == ScreenItemKind::Text) {
            Prop("Typed"); ch |= ImGui::SliderFloat("##tty", &it.typeSpeed, 0, 80, it.typeSpeed <= 0 ? "all at once" : "%.0f letters/s");
            if (it.typeSpeed > 0) { Prop("Letter sound"); ch |= SoundEdit("##ttsnd", it.typeSound, false); }
            Prop("Cursor"); ch |= ImGui::Checkbox("##tcur", &it.cursor); if (ImGui::IsItemHovered()) ImGui::SetTooltip("A bar after the typed letters (it blinks once they are all there).");
            ImGui::SameLine(); ImGui::TextUnformatted("Scanner code"); ImGui::SameLine(); ch |= ImGui::Checkbox("##tcode", &it.code);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Made-up code around it, typed with it: a tag before it, a little line above and one under it (in the Dim colour).\nThe same text always gets the same code.");
        }
        if (it.kind == ScreenItemKind::Text || it.kind == ScreenItemKind::Image || it.kind == ScreenItemKind::Panel) {
            Prop("Comes in with"); if (ImGui::BeginCombo("##tifx", inFxName(it.inFx))) { for (int f = 0; f < IN_FX_COUNT; f++) if ((f != 5 || it.kind == ScreenItemKind::Text) && ImGui::Selectable(inFxName(f), it.inFx == f)) { if (f == 5 && it.inFx != 5) { it.inFxTime = 0.5f; if (it.typeSpeed <= 0) it.typeSpeed = 10.5f; } it.inFx = f; ch = true; } ImGui::EndCombo(); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Fade: fades in (above). Scan: a bright line sweeps across, what it passed shows (the line uses the Accent colour).\nGlitch: it jumps about in slices, settling. Scan + glitch: both.\nGlitch typing (texts): typed with a junk letter as the cursor, letters jittering with a blue / cyan split, \"_\" at the end,\nscrambling away as it goes (set when it goes and its fade out). Its typing speed: Typing, above.");
            if (it.inFx == 5) { Prop("Roughness"); ch |= ImGui::SliderFloat("##tifxr", &it.inFxTime, 0, 1, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("How often letters jitter (0.5: about 1 in 8) and how far."); }
            else if (it.inFx) { Prop("Over"); ch |= ImGui::SliderFloat("##tifxt", &it.inFxTime, 0.1f, 5, "%.2f s"); }
        }
        Prop("Breathes"); ch |= ImGui::SliderFloat("##tpul", &it.pulse, 0, 6, it.pulse <= 0.01f ? "no (steady)" : "every %.1f s");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Slowly brighter and dimmer - a \"press start\" line. ({START} in a text: the key that starts, ENTER.)");
        Prop("Moves"); { float v[2] = { it.driftX, it.driftY }; if (ImGui::DragFloat2("##tdr", v, 0.0005f, -0.5f, 0.5f, "%.4f/s")) { it.driftX = v[0]; it.driftY = v[1]; ch = true; } }
        Prop("Grows"); ch |= ImGui::SliderFloat("##tgr", &it.grow, -0.2f, 0.5f, "%.3f/s");
        Hint("Seconds after the screen appears (the timeline under the canvas shows it all). For splash screens and intros (like Super Metroid's): fade text and pictures in and out, type a story letter by letter, let a picture slowly drift and grow.");
        ImGui::SeparatorText("Keyframes (moving over time)");
        {   float t = (float)scrPlayT; char kb[64]; snprintf(kb, sizeof kb, "+ Keyframe at the playhead (%.2f s)", t);
            if (ImGui::Button(kb)) { ItemPose p = itemPose(it, t); ItemKey k; k.t = t; k.x = p.x; k.y = p.y; k.scale = p.scale; k.alpha = p.alpha; setKey(it, k); ch = true; }
            int drop = -1;
            for (int k = 0; k < (int)it.keys.size(); k++) {
                ItemKey& key = it.keys[k]; ImGui::PushID(7000 + k);
                bool sel = k == tlKeySel; std::string hdr = (sel ? "> " : "") + std::to_string(key.t).substr(0, std::to_string(key.t).find('.') + 3) + " s###key";
                bool open = ImGui::TreeNodeEx(hdr.c_str(), sel ? ImGuiTreeNodeFlags_DefaultOpen : 0);
                ImGui::SameLine(); if (ImGui::SmallButton("go")) { scrPlayT = key.t; scrPrevT = key.t; scrPlaying = false; tlKeySel = k; }
                ImGui::SameLine(); if (ImGui::SmallButton("x")) drop = k;
                if (open) {
                    Prop("At"); if (ImGui::DragFloat("##kt", &key.t, 0.01f, 0, 600, "%.2f s")) { float v = key.t; ItemKey c = key; it.keys.erase(it.keys.begin() + k); c.t = v; setKey(it, c); ch = true; ImGui::TreePop(); ImGui::PopID(); break; }
                    Prop("Place"); { float v[2] = { key.x, key.y }; if (ImGui::DragFloat2("##kp", v, 0.002f, -1, 2, "%.3f")) { key.x = v[0]; key.y = v[1]; ch = true; } }
                    Prop("Size"); ch |= ImGui::SliderFloat("##ks", &key.scale, 0.05f, 5, "x %.2f");
                    Prop("Shows"); ch |= ImGui::SliderFloat("##ka", &key.alpha, 0, 1, "%.2f");
                    Prop("Smooth"); ch |= ImGui::Checkbox("##ksm", &key.smooth);
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: it eases into this keyframe (slows down to arrive). Off: a steady move.");
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            if (drop >= 0) { it.keys.erase(it.keys.begin() + drop); tlKeySel = -1; ch = true; }
            Hint(it.keys.empty() ? "Make a picture glide across, zoom in slowly, or fade half away: put a keyframe at one time, move the playhead, put another, and drag it on the canvas to where it should be then. In between it moves on its own."
                                 : "Dragging it on the canvas changes (or makes) the keyframe at the playhead. Diamonds on its timeline bar: drag to move one, right-click to delete it.");
        }
    }

void App::ScreenSoundTab(mc::Screen& sc, bool& ch) {
        ImGui::BeginChild("sndtab", ImVec2(0, 0));
        ImGui::SeparatorText("Transitions");
        ImGui::PushID("trin"); ch |= TransEdit("Comes in with", sc.in); ImGui::PopID();
        ImGui::PushID("trout"); ch |= TransEdit("Goes out with", sc.out); ImGui::PopID();
        Hint("Coming in: from the screen (or the game) before. Going out: used when the next screen has none of its own (going out, a slide or a wipe moves the old one away). A button can have its own. Try them with F6 (from the menu).");
        ImGui::SeparatorText("Pointer");
        Prop("Visor pointer"); ch |= ImGui::Checkbox("##spointer", &sc.pointer);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Instead of the mouse's own arrow: a glowing blue arrowhead (like pointing at Metroid Prime 3's menus).\nIt fades away when the mouse rests a few seconds.");
        ImGui::SeparatorText("Music");
        { const char* mm[] = { "Keep what is playing", "Play this (it loops)", "Silence" }; Prop("When it shows"); ch |= ImGui::Combo("##mmode", &sc.musicMode, mm, 3); }
        if (sc.musicMode == 1) { Prop("Music"); ch |= MusicEdit("##music", sc.music); }
        if (sc.musicMode != 0) { Prop("Fades over"); ch |= ImGui::SliderFloat("##mfade", &sc.musicFade, 0, 6, "%.1f s"); }
        Hint("WAV, MP3, M4A, WMA or FLAC from the game's sounds (import them in the sound pickers). \"Keep\" lets the music of the screen before go on (the Options screen keeps the main menu's). Playing a game fades it out.");
        if (sc.role == ScreenRole::Coordinates) {
            ImGui::SeparatorText("Coordinates pop-up");
            Prop("A button closes it after"); ch |= ImGui::SliderFloat("##holdc", &sc.holdMin, 0, 5, "%.1f s");
            Hint("Shows when coordinates to a landing site come in. {coordsite}: the site's name, {coordarea}: its kind of area (lava, ice ...), {coordhow}: where they came from (\"Decoded from a terminal\" ...).");
        }
        if (sc.role == ScreenRole::GameSaved) {
            ImGui::SeparatorText("Game saved pop-up");
            Prop("A button closes it after"); ch |= ImGui::SliderFloat("##holdg", &sc.holdMin, 0, 5, "%.1f s");
            Hint("Shows after a Save Station has saved the game. {savetitle} and {savetext} are what the station says (set on each Save Station; empty there: \"Game Saved!\" and what it filled up).");
        }
        if (sc.role == ScreenRole::ItemGet) {
            ImGui::SeparatorText("Item pop-up");
            Prop("A button closes it after"); ch |= ImGui::SliderFloat("##hold", &sc.holdMin, 0, 5, "%.1f s");
            Hint("Jump, fire, Enter or a click closes it, but not before this (so a jump you were holding doesn't skip it). The fanfare and the music: Player > Items > Item pop-up. What it says: each item's Pop-up button there.");
        }
        ImGui::SeparatorText("Goes on by itself (splash screens, intros)");
        if (sc.useStack) { Prop("After"); ImGui::Text("%.1f s (as long as its stack)", sc.duration); }
        else { Prop("After"); ch |= ImGui::SliderFloat("##sqdur", &sc.duration, 0, 120, sc.duration <= 0 ? "never (stays)" : "%.1f s"); }
        Prop("Or when the video ends"); ch |= ImGui::Checkbox("##sqvid", &sc.untilVideoEnds);
        Prop("Then"); if (ImGui::BeginCombo("##sqnext", sc.next.empty() ? "(the main menu)" : sc.next.c_str())) {
            if (ImGui::Selectable("(the main menu)", sc.next.empty())) { sc.next.clear(); ch = true; }
            for (const mc::Screen& o : screens.screens) if (&o != &sc && ImGui::Selectable(o.name.c_str(), o.name == sc.next)) { sc.next = o.name; ch = true; }
            ImGui::EndCombo();
        }
        Prop("A key or click skips"); ch |= ImGui::Checkbox("##sqskip", &sc.skippable);
        Prop("Then waits: press start"); ch |= ImGui::Checkbox("##sqps", &sc.pressStart);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("At its end it stays (it doesn't go on by itself) until a key: \"press start\".\nA key before that skips to the end first.");
        if (sc.pressStart && sc.bg.kind == BgKind::Space) {
            Prop("On start: dive in"); ch |= ImGui::SliderFloat("##sqdv", &sc.dive, 0, 4, sc.dive <= 0.01f ? "no" : "over %.1f s");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pressing start dives into the planet first: it grows toward the spot below, rushing in at the end, while the title and the rest fade away.\nThen the next screen (give it a Static or Flash transition in, for the burst). Keep it short for VR (about 1 s).");
            if (sc.dive > 0.01f) {
                Prop("Toward"); { float v[2] = { sc.diveX, sc.diveY }; if (ImGui::SliderFloat2("##sqdt", v, 0, 1, "%.2f")) { sc.diveX = v[0]; sc.diveY = v[1]; ch = true; } }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Where on the screen the spot is (0..1 across, down): a glowing patch of Phazon on the planet, say.");
                Prop("How close"); ch |= ImGui::SliderFloat("##sqdz", &sc.diveZoom, 2, 60, "%.0f times");
            }
        }
        ImGui::SeparatorText("Shake");
        Prop("Shakes from"); ch |= ImGui::SliderFloat("##shka", &sc.shakeAt, 0, 120, "%.1f s");
        Prop("For"); ch |= ImGui::SliderFloat("##shkt", &sc.shakeTime, 0, 20, sc.shakeTime <= 0 ? "never" : "%.1f s");
        if (sc.shakeTime > 0) { Prop("How strong"); ch |= ImGui::SliderFloat("##shks", &sc.shakeAmount, 0.001f, 0.06f, "%.3f"); }
        Hint("The whole picture shakes - swelling, strongest near the end, then settling (like something huge waking up).");
        Hint("The role \"Splash (shown first)\": playing from the menu (F6) starts there and goes screen to screen to the main menu. The role \"Intro of a new game\": shown after picking an empty file, screen to screen, then the game starts. A video background with \"or when the video ends\" makes an intro movie.");
        ImGui::SeparatorText("This screen's interface sounds");
        Prop("Picking"); ch |= SoundEdit("##shov", sc.sounds.hover, false);
        Prop("Using"); ch |= SoundEdit("##sclk", sc.sounds.click, false);
        Prop("Going back"); ch |= SoundEdit("##sbak", sc.sounds.back, false);
        Prop("A text appears"); ch |= SoundEdit("##stxt", sc.sounds.text, false);
        Prop("Letters typing in"); ch |= SoundEdit("##slet", sc.sounds.letter, false);
        ImGui::TextDisabled("(empty: the game's, below)");
        ImGui::SeparatorText("Starting a file (picking it on the Files screen, Continue)");
        Prop("Game-start sound"); ch |= SoundEdit("##gstart", screens.startSound, true);
        Prop("Fade as long as the sound"); ch |= ImGui::Checkbox("##gsfw", &screens.fadeWithSound);
        if (!screens.fadeWithSound || screens.startSound.empty()) { Prop("Fade to black"); ch |= ImGui::SliderFloat("##gsfd", &screens.startFade, 0.1f, 8, "%.1f s"); }
        ImGui::SeparatorText("Getting into the game (after the loading screen)");
        Prop("Boot-up"); ch |= ImGui::Checkbox("##bton", &screens.bootOn);
        if (screens.bootOn) {
            Prop("1. The helmet fades in"); ch |= ImGui::SliderFloat("##bth", &screens.bootHelmet, 0, 4, "%.1f s");
            Prop("2. Cyan outlines sweep out"); ch |= ImGui::SliderFloat("##btw", &screens.bootWire, 0, 6, "%.1f s");
            Prop("3. Colour fades in"); ch |= ImGui::SliderFloat("##btc", &screens.bootColor, 0, 4, "%.1f s");
            Prop("4. The HUD glitches in"); ch |= ImGui::SliderFloat("##btu", &screens.bootHud, 0, 4, "%.1f s");
        }
        Hint("Every start (a new game, a loaded file, F5) shows the loading screen first: the world, its rooms, the ambient lights and every lamp's shadow get ready. Then the visor boots: black, the helmet, the world as cyan block outlines sweeping out from Samus, its colour, and the HUD glitching in. You can move once it is done. Samus' fanfare (Player > Soundtrack) plays with it.");
        Hint("The sound plays, the screen (and the music) fade to black, then the game fades in. An empty file goes to the screen with the role \"Intro of a new game\" first (the story), then into the game.");
        ImGui::SeparatorText("The game's interface sounds (every screen and the pause menu)");
        Prop("Picking"); ch |= SoundEdit("##ghov", screens.sounds.hover, false);
        Prop("Using"); ch |= SoundEdit("##gclk", screens.sounds.click, false);
        Prop("Going back"); ch |= SoundEdit("##gbak", screens.sounds.back, false);
        Prop("A text appears"); ch |= SoundEdit("##gtxt", screens.sounds.text, false);
        Prop("Letters typing in"); ch |= SoundEdit("##glet", screens.sounds.letter, false);
        Hint("Picking: the mouse or W / S moves to another button or row. Using: a click / Enter (and changing an option). Going back: Back, Esc.\n"
             "A text appears: a text on a screen showing up all at once (once each). Letters typing in: each letter of a typed text (one with its own letter sound uses that).\n"
             "Every screen uses these unless it has its own (the screen's Sound & timing tab).");
        ImGui::EndChild();
    }

void App::ScreenBgTab(mc::Screen& sc, bool& ch) {
        float ui = settings.uiScale, propW = 380 * ui, sp = ImGui::GetStyle().ItemSpacing.x;
        float aw = std::max(200.f, ImGui::GetContentRegionAvail().x - propW - sp), ah = ImGui::GetContentRegionAvail().y;
        ImGui::BeginChild("bgprev", ImVec2(aw, ah), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        { float aspect = ScrAspect(EdScreen()); float w = aw, h = w / aspect; if (h > ah * 0.85f) { h = ah * 0.85f; w = h * aspect; } ScreenPreviewImage(w, h); }
        if (sc.bg.kind == BgKind::World || sc.bg.kind == BgKind::Game) Hint("Here the preview shows the editor's own view in its place; playing, it is the world through the camera (or the game itself).");
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("bgprops", ImVec2(propW, ah), ImGuiChildFlags_Borders);
        ScreenBg& b = sc.bg;
        Prop("Background"); if (ImGui::BeginCombo("##bgk", bgKindName(b.kind))) { for (int k = 0; k < (int)BgKind::COUNT; k++) if (ImGui::Selectable(bgKindName((BgKind)k), (int)b.kind == k)) { b.kind = (BgKind)k; ch = true; } ImGui::EndCombo(); }
        switch (b.kind) {
        case BgKind::Color: Prop("Top"); ch |= ColorU32("##bgc1", b.color); Prop("Bottom"); ch |= ColorU32("##bgc2", b.color2); break;
        case BgKind::Space: {
            Prop("Planet"); if (ImGui::BeginCombo("##bgpl", b.planet.empty() ? "(the first / ready-made)" : b.planet.c_str())) {
                if (ImGui::Selectable("(the first / ready-made)", b.planet.empty())) { b.planet.clear(); ch = true; }
                for (const Planet& q : planets.planets) if (ImGui::Selectable(q.name.c_str(), b.planet == q.name)) { b.planet = q.name; ch = true; }
                ImGui::EndCombo();
            }
            ImGui::SameLine(); if (ImGui::SmallButton("Edit planets")) { planetsEdOpen = true; focusPlanetsEd = true; int i = planets.find(b.planet); if (i >= 0) planetSel = i; if (planets.planets.empty()) { planets.planets.push_back(defaultPlanet()); planetsDirty = true; } }
            Prop("Size"); ch |= ImGui::SliderFloat("##bgps", &b.planetSize, 0.05f, 1.5f, "%.2f");
            Prop("Where"); { float v[2] = { b.planetX, b.planetY }; if (ImGui::SliderFloat2("##bgpw", v, -0.5f, 1.5f, "%.2f")) { b.planetX = v[0]; b.planetY = v[1]; ch = true; } }
            Prop("Rises into place"); { bool r = b.riseTime > 0; if (ImGui::Checkbox("##bgrs", &r)) { b.riseTime = r ? 4 : 0; ch = true; } }
            if (b.riseTime > 0) {
                Prop("Rising from"); ch |= ImGui::DragFloat("##bgrf", &b.riseFrom, 0.01f, 0, 600, "%.2f s");
                Prop("Taking"); ch |= ImGui::DragFloat("##bgrt", &b.riseTime, 0.01f, 0.1f, 120, "%.2f s");
                Prop("Starting at (height)"); ch |= ImGui::SliderFloat("##bgry", &b.riseStartY, -1, 3, "%.2f");
                Hint("The planet's middle moves from this height (0 top .. 1 bottom; below 1: under the screen) up to where it sits, slowing as it arrives.");
            }
            Prop("The light moves"); { bool r = b.sunTime > 0; if (ImGui::Checkbox("##bgsm", &r)) { b.sunTime = r ? 10 : 0; b.sunYaw2 = b.sunYaw; b.sunPitch2 = b.sunPitch; ch = true; } }
            if (b.sunTime > 0) {
                Prop("To (left/right, up/down)"); { float v2[2] = { b.sunYaw2, b.sunPitch2 }; if (ImGui::SliderFloat2("##bgs2", v2, -180, 180, "%.0f deg")) { b.sunYaw2 = v2[0]; b.sunPitch2 = v2[1]; ch = true; } }
                Prop("Moving from"); ch |= ImGui::DragFloat("##bgsf", &b.sunFrom, 0.01f, 0, 600, "%.2f s");
                Prop("Taking"); ch |= ImGui::DragFloat("##bgst", &b.sunTime, 0.01f, 0.1f, 120, "%.2f s");
                Hint("Behind the planet (left/right near 180): only a thin bright rim; turning it round to the side lights it up as a growing crescent.");
            }
            Prop("Spin"); ch |= ImGui::SliderFloat("##bgsp", &b.spin, -60, 60, "%.1f deg/s");
            Prop("Axis leaning"); ch |= ImGui::SliderFloat("##bgat", &b.axisTilt, -90, 90, "%.0f deg");
            Prop("Sun"); { float v[2] = { b.sunYaw, b.sunPitch }; if (ImGui::SliderFloat2("##bgsun", v, -180, 180, "%.0f deg")) { b.sunYaw = v[0]; b.sunPitch = std::clamp(v[1], -89.f, 89.f); ch = true; } }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Left / right, up / down. 0, 0: from behind you.");
            Prop("Stars"); ch |= ImGui::SliderFloat("##bgst", &b.stars, 0, 1, "%.2f");
            Prop("Haze"); ch |= ImGui::SliderFloat("##bgnb", &b.nebula, 0, 1, "%.2f"); if (b.nebula > 0) { Prop("Haze colour"); ch |= ColorU32("##bgnc", b.nebulaColor); }
            break; }
        case BgKind::Image: case BgKind::Video: {
            bool vid = b.kind == BgKind::Video;
            Prop(vid ? "Video" : "Picture / GIF"); ch |= FileCombo("##bgf", b.file, vid);
            const char* fits[] = { "Fill (cut what sticks out)", "All of it (bars)", "Stretch" }; Prop("Fit"); ch |= ImGui::Combo("##bgfit", &b.fit, fits, 3);
            Prop("Speed"); ch |= ImGui::SliderFloat("##bgsp", &b.speed, 0.1f, 3, "%.2fx"); Prop("Loops"); ch |= ImGui::Checkbox("##bglp", &b.loop);
            Hint(vid ? "MP4, WMV, AVI, MOV... anything Windows itself can play. Kept in the game's \"screens\" folder." : "PNG, JPG, BMP or an animated GIF. Kept in the game's \"screens\" folder.");
            break; }
        case BgKind::World: {
            Prop("World"); if (ImGui::BeginCombo("##bgw", b.world.empty() ? "(this one)" : b.world.c_str())) { for (const std::string& w : worldList) if (ImGui::Selectable(w.c_str(), w == b.world)) { b.world = w; ch = true; } ImGui::EndCombo(); }
            Prop("Camera object");
            if (b.world.empty() || b.world == CurrentWorld()) {
                if (ImGui::BeginCombo("##bgcam", b.camera.empty() ? "(the spawn point)" : b.camera.c_str())) {
                    if (ImGui::Selectable("(the spawn point)", b.camera.empty())) { b.camera.clear(); ch = true; }
                    for (const WorldObject& o : objects) if (ImGui::Selectable(o.name.c_str(), o.name == b.camera)) { b.camera = o.name; ch = true; }
                    ImGui::EndCombo();
                }
            } else ch |= ImGui::InputText("##bgcam", &b.camera);
            Hint("Place any object (a Map camera works nicely) where the view should be, turned the way it should look, and pick it here.");
            Prop("Looks up / down"); ch |= ImGui::SliderFloat("##bgtl", &b.tilt, -80, 80, "%.0f deg");
            Prop("Eye above it"); ch |= ImGui::SliderFloat("##bght", &b.height, -2, 6, "%.1f blocks");
            Prop("Turns slowly"); ch |= ImGui::SliderFloat("##bgtn", &b.turn, -20, 20, b.turn == 0 ? "no" : "%.1f deg/s");
            break; }
        case BgKind::Game: Hint("The game as it is when the screen opens (paused): good for the death screen, with a blur or grey in the compositor."); break;
        default: break;
        }
        Prop("Darker"); ch |= ImGui::SliderFloat("##bgdim", &b.dim, 0, 1, "%.2f");
        ImGui::EndChild();
    }

void App::NodeEditor(mc::Screen& sc, bool& ch) {
        Compositor& g = sc.comp; float ui = settings.uiScale, z = nodeZoom * ui;
        ImGuiIO& io = ImGui::GetIO();
        float propW = 300 * ui, sp = ImGui::GetStyle().ItemSpacing.x;
        float aw = std::max(200.f, ImGui::GetContentRegionAvail().x - propW - sp), ah = ImGui::GetContentRegionAvail().y;
        ImGui::BeginChild("nodes", ImVec2(aw, ah), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 o = ImGui::GetCursorScreenPos(), csz = ImGui::GetContentRegionAvail();
        ImVec2 origin(o.x + nodePan.x, o.y + nodePan.y);
        // the background grid
        dl->AddRectFilled(o, ImVec2(o.x + csz.x, o.y + csz.y), IM_COL32(28, 30, 34, 255));
        float gs = 32 * z;
        for (float x = std::fmod(nodePan.x, gs); x < csz.x; x += gs) dl->AddLine(ImVec2(o.x + x, o.y), ImVec2(o.x + x, o.y + csz.y), IM_COL32(255, 255, 255, 12));
        for (float y = std::fmod(nodePan.y, gs); y < csz.y; y += gs) dl->AddLine(ImVec2(o.x, o.y + y), ImVec2(o.x + csz.x, o.y + y), IM_COL32(255, 255, 255, 12));
        // the canvas itself: pan with the middle / right mouse, zoom with the wheel, right click: add
        ImGui::SetCursorScreenPos(o); ImGui::SetNextItemAllowOverlap();   // (the nodes on it still get the mouse)
        ImGui::InvisibleButton("##ncanvas", csz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
        bool canvasHov = ImGui::IsItemHovered();
        if (ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) || ImGui::IsMouseDragging(ImGuiMouseButton_Right))) { nodePan.x += io.MouseDelta.x; nodePan.y += io.MouseDelta.y; }
        if (canvasHov && io.MouseWheel != 0) {
            float nz = std::clamp(nodeZoom * (io.MouseWheel > 0 ? 1.1f : 0.9f), 0.4f, 1.8f), k = nz / nodeZoom;
            nodePan.x = io.MousePos.x - o.x - (io.MousePos.x - o.x - nodePan.x) * k; nodePan.y = io.MousePos.y - o.y - (io.MousePos.y - o.y - nodePan.y) * k; nodeZoom = nz;
        }
        if (canvasHov && ImGui::IsMouseClicked(0)) scrNode = 0;
        static ImVec2 addAt; if (canvasHov && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < 25) {   // a right click (not a drag)
            addAt = ImVec2((io.MousePos.x - origin.x) / z, (io.MousePos.y - origin.y) / z); ImGui::OpenPopup("addnode"); }
        // where each socket is (filled while drawing the nodes)
        std::map<int, ImVec2> outPos; std::map<std::pair<int, int>, ImVec2> inPos;
        float nodeW = 190 * z, head = 24 * z, row = 22 * z;
        auto colOf = [](const char* grp) -> ImU32 { std::string g = grp; return g == "Input" ? IM_COL32(150, 60, 60, 255) : g == "Output" ? IM_COL32(70, 70, 80, 255) : g == "Color" ? IM_COL32(150, 130, 50, 255)
                                                   : g == "Filter" ? IM_COL32(90, 70, 150, 255) : g == "Distort" ? IM_COL32(50, 110, 140, 255) : IM_COL32(60, 120, 80, 255); };
        dl->ChannelsSplit(2);
        int dragNode = 0; static int movingNode = 0;
        for (CompNode& n : g.nodes) {
            const NodeInfo& in = nodeInfo(n.type); ImGui::PushID(n.id);
            ImVec2 p(origin.x + n.x * z, origin.y + n.y * z);
            int rows = in.inputs + in.params + in.colors + (in.modes ? 1 : 0) + (n.type != NodeType::Output ? 1 : 0);
            float hgt = head + rows * row + 8 * z;
            ImVec2 q(p.x + nodeW, p.y + hgt);
            dl->ChannelsSetCurrent(1);
            // the title: drag to move, click to pick
            ImGui::SetCursorScreenPos(p); ImGui::InvisibleButton("##title", ImVec2(nodeW, head));
            if (ImGui::IsItemActivated()) { scrNode = n.id; movingNode = n.id; }
            if (ImGui::IsItemActive() && movingNode == n.id && ImGui::IsMouseDragging(0)) { n.x += io.MouseDelta.x / z; n.y += io.MouseDelta.y / z; dragNode = n.id; }
            if (ImGui::IsItemDeactivated() && movingNode == n.id) { movingNode = 0; ch = true; }
            if (ImGui::IsItemHovered() && in.tip && *in.tip) ImGui::SetTooltip("%s", in.tip);
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * nodeZoom, ImVec2(p.x + 8 * z, p.y + 4 * z), IM_COL32(255, 255, 255, 255), (std::string(in.name) + (n.mute ? "  (muted)" : "")).c_str());
            float y = p.y + head + 4 * z;
            if (n.type != NodeType::Output) {   // its output (right side)
                ImVec2 s(q.x, y + row * 0.5f); outPos[n.id] = s;
                dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * nodeZoom * 0.9f, ImVec2(q.x - 60 * z, y + 2 * z), IM_COL32(220, 220, 220, 255), "Image");
                ImGui::SetCursorScreenPos(ImVec2(s.x - 8 * z, s.y - 8 * z)); ImGui::InvisibleButton("##out", ImVec2(16 * z, 16 * z));
                if (ImGui::IsItemActivated()) { linkFrom = n.id; linkDragging = true; linkTo = 0; }
                y += row;
            }
            for (int k = 0; k < in.inputs; k++) {   // inputs (left side)
                ImVec2 s(p.x, y + row * 0.5f); inPos[{ n.id, k }] = s;
                dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * nodeZoom * 0.9f, ImVec2(p.x + 12 * z, y + 2 * z), IM_COL32(220, 220, 220, 255), in.inName[k]);
                ImGui::SetCursorScreenPos(ImVec2(s.x - 8 * z, s.y - 8 * z)); ImGui::PushID(100 + k); ImGui::InvisibleButton("##in", ImVec2(16 * z, 16 * z));
                if (ImGui::IsItemActivated() && n.in[k]) { linkFrom = n.in[k]; n.in[k] = 0; linkDragging = true; ch = true; }   // pick a wire up again
                if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { n.in[k] = 0; ch = true; }
                if (linkDragging && ImGui::IsMouseHoveringRect(ImVec2(s.x - 10 * z, s.y - 10 * z), ImVec2(s.x + 10 * z, s.y + 10 * z))) { linkTo = n.id; linkSlot = k; }
                ImGui::PopID();
                y += row;
            }
            ImGui::PushItemWidth(nodeW - 16 * z);
            for (int k = 0; k < in.params; k++) {   // its values
                ImGui::SetCursorScreenPos(ImVec2(p.x + 8 * z, y)); ImGui::PushID(200 + k);
                if (ImGui::SliderFloat("##p", &n.p[k], in.pMin[k], in.pMax[k], (std::string(in.pName[k]) + " %.2f").c_str())) ch = true;
                ImGui::PopID(); y += row;
            }
            for (int k = 0; k < in.colors; k++) {
                ImGui::SetCursorScreenPos(ImVec2(p.x + 8 * z, y)); ImGui::PushID(300 + k);
                if (ColorU32("##c", n.c[k])) ch = true;
                ImGui::PopID(); y += row;
            }
            if (in.modes) { ImGui::SetCursorScreenPos(ImVec2(p.x + 8 * z, y)); if (ImGui::Combo("##mode", &n.mode, in.modeName, in.modes)) ch = true; y += row; }
            ImGui::PopItemWidth();
            // the box behind it all
            dl->ChannelsSetCurrent(0);
            bool picked = scrNode == n.id;
            dl->AddRectFilled(p, q, IM_COL32(48, 50, 56, 240), 6 * z);
            dl->AddRectFilled(p, ImVec2(q.x, p.y + head), colOf(in.group), 6 * z, ImDrawFlags_RoundCornersTop);
            dl->AddRect(p, q, picked ? IM_COL32(255, 200, 60, 255) : IM_COL32(0, 0, 0, 160), 6 * z, picked ? 2.f : 1.f, ImDrawFlags_None);
            for (int k = 0; k < in.inputs; k++) { ImVec2 s = inPos[{ n.id, k }]; dl->AddCircleFilled(s, 5 * z, n.in[k] ? IM_COL32(230, 200, 80, 255) : IM_COL32(140, 140, 150, 255)); }
            if (n.type != NodeType::Output) dl->AddCircleFilled(outPos[n.id], 5 * z, IM_COL32(230, 200, 80, 255));
            ImGui::PopID();
        }
        dl->ChannelsMerge();
        // the wires
        auto wire = [&](ImVec2 a, ImVec2 b, ImU32 c) { float d = std::max(40.f * z, std::fabs(b.x - a.x) * 0.5f); dl->AddBezierCubic(a, ImVec2(a.x + d, a.y), ImVec2(b.x - d, b.y), b, c, 2.5f * z); };
        for (const CompNode& n : g.nodes) for (int k = 0; k < nodeInfo(n.type).inputs; k++) if (n.in[k] && outPos.count(n.in[k])) wire(outPos[n.in[k]], inPos[{ n.id, k }], IM_COL32(200, 200, 210, 220));
        if (linkDragging) {
            if (outPos.count(linkFrom)) wire(outPos[linkFrom], io.MousePos, IM_COL32(255, 220, 120, 255));
            if (!ImGui::IsMouseDown(0)) {   // let go: over an input, it connects
                if (linkTo && linkSlot >= 0) { if (g.connect(linkFrom, linkTo, linkSlot)) ch = true; else Toast("That wire would make a loop"); }
                linkDragging = false; linkFrom = linkTo = 0; linkSlot = -1;
            } else { linkTo = 0; linkSlot = -1; }   // (found again next frame while hovering)
        }
        if (ImGui::BeginPopup("addnode")) {   // add a node where you clicked
            const char* groupsN[] = { "Input", "Color", "Filter", "Distort", "Stylize", "Output" };
            for (const char* grp : groupsN) {
                if (!ImGui::BeginMenu(grp)) continue;
                for (int t = 0; t < (int)NodeType::COUNT; t++) { const NodeInfo& in = nodeInfo((NodeType)t); if (std::string(in.group) != grp) continue;
                    if (ImGui::MenuItem(in.name)) { if ((NodeType)t == NodeType::Output && g.output()) Toast("There is an Output already"); else { scrNode = g.add((NodeType)t, addAt.x, addAt.y); ch = true; } } }
                ImGui::EndMenu();
            }
            ImGui::EndPopup();
        }
        if (scrNode && ImGui::IsWindowFocused() && (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_X)) && !io.WantTextInput) { g.remove(scrNode); scrNode = 0; ch = true; }
        if (scrNode && ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_M) && !io.WantTextInput) if (CompNode* n = g.find(scrNode)) { n->mute = !n->mute; ch = true; }
        ImGui::SetCursorScreenPos(ImVec2(o.x + 8, o.y + csz.y - ImGui::GetTextLineHeight() - 6));
        ImGui::TextDisabled("Right click: add a node.  Drag from a node's Image out to an input.  Right / middle drag: move around, wheel: zoom.  Delete / X: remove, M: mute.");
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("nodeprev", ImVec2(propW, ah), ImGuiChildFlags_Borders);
        ImGui::TextDisabled("WHAT IT LOOKS LIKE");
        { float w = ImGui::GetContentRegionAvail().x, h = w / ScrAspect(EdScreen()); ScreenPreviewImage(w, h); }
        if (CompNode* n = g.find(scrNode)) {
            ImGui::SeparatorText(nodeInfo(n->type).name);
            if (nodeInfo(n->type).tip && *nodeInfo(n->type).tip) ImGui::TextWrapped("%s", nodeInfo(n->type).tip);
            if (n->type != NodeType::Output && n->type != NodeType::Background && n->type != NodeType::UI) { if (ImGui::Checkbox("Muted (passes its picture through)", &n->mute)) ch = true; }
            if (ImGui::Button("Remove this node")) { g.remove(scrNode); scrNode = 0; ch = true; }
        }
        ImGui::Spacing();
        if (ImGui::Button("Start over with the usual graph")) { sc.comp = defaultCompositor(); scrNode = 0; ch = true; }
        if (!g.output()) Hint("No Output node: the screen shows its background with the items over it.");
        ImGui::EndChild();
    }

std::vector<MenuPane>* App::MenuEdPanes() {
        if (menuEdAlways) return &menu.always;
        if (menuEdPage < 0 || menuEdPage >= (int)menu.pages.size()) return nullptr;
        return &menu.pages[menuEdPage].panes;
    }

bool App::ColorU32(const char* id, uint32_t& v) {
        float c[3] = { ((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f };
        if (!ImGui::ColorEdit3(id, c)) return false;
        v = ((uint32_t)(c[0] * 255 + 0.5f) << 16) | ((uint32_t)(c[1] * 255 + 0.5f) << 8) | (uint32_t)(c[2] * 255 + 0.5f); return true;
    }

void App::MenuList(bool& ch) {
        auto paneNodes = [&](std::vector<MenuPane>& panes, bool always, int page) {
            for (int pi = 0; pi < (int)panes.size(); pi++) {
                MenuPane& p = panes[pi]; ImGui::PushID(pi);
                bool selP = menuEdAlways == always && (always || menuEdPage == page) && menuEdPane == pi && menuEdItem < 0;
                ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth | (selP ? ImGuiTreeNodeFlags_Selected : 0) | (p.items.empty() ? ImGuiTreeNodeFlags_Leaf : 0);
                bool open = ImGui::TreeNodeEx("pane", f, "%s", (p.name + "  (pane)").c_str());
                if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { menuEdAlways = always; if (!always) menuEdPage = page; menuEdPane = pi; menuEdItem = -1; }
                if (open) {
                    for (int ii = 0; ii < (int)p.items.size(); ii++) {
                        ImGui::PushID(ii); bool selI = menuEdAlways == always && (always || menuEdPage == page) && menuEdPane == pi && menuEdItem == ii;
                        std::string l = p.items[ii].name + "  - " + menuKindName(p.items[ii].kind);
                        ImGui::TreeNodeEx("it", ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth | (selI ? ImGuiTreeNodeFlags_Selected : 0), "%s", l.c_str());
                        if (ImGui::IsItemClicked()) { menuEdAlways = always; if (!always) menuEdPage = page; menuEdPane = pi; menuEdItem = ii; }
                        ImGui::PopID();
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
        };
        ImGui::SeparatorText("On every page");
        ImGui::PushID("always"); paneNodes(menu.always, true, -1); ImGui::PopID();
        ImGui::SeparatorText("Pages");
        for (int pg = 0; pg < (int)menu.pages.size(); pg++) {
            ImGui::PushID(1000 + pg); MenuPage& P = menu.pages[pg];
            bool selPg = !menuEdAlways && menuEdPage == pg && menuEdPane < 0;
            std::string l = P.name + (pg == 0 ? "  (opens first)" : "") + (P.tab ? "" : "  (not a tab)");
            bool open = ImGui::TreeNodeEx("page", ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth | (selPg ? ImGuiTreeNodeFlags_Selected : 0), "%s", l.c_str());
            if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { menuEdAlways = false; menuEdPage = pg; menuEdPane = -1; menuEdItem = -1; }
            if (open) { paneNodes(P.panes, false, pg); ImGui::TreePop(); }
            ImGui::PopID();
        }
        ImGui::Separator();
        if (ImGui::Button("+ Page")) { MenuPage p; p.name = "Page " + std::to_string(menu.pages.size() + 1); MenuPane pn; pn.name = "Pane"; p.panes.push_back(pn); menu.pages.push_back(p); menuEdAlways = false; menuEdPage = (int)menu.pages.size() - 1; menuEdPane = -1; menuEdItem = -1; ch = true; }
        if (menu.optionsPage() < 0) { ImGui::SameLine(); if (ImGui::Button("+ Options page")) { menu.pages.push_back(defaultOptionsPage()); menuEdAlways = false; menuEdPage = (int)menu.pages.size() - 1; menuEdPane = 0; menuEdItem = -1; ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The player's options (Sound, Graphics, Controls) as a page of the menu.\nOptions buttons lead there."); }
        ImGui::SameLine(); if (ImGui::Button("+ Pane")) { if (auto* v = MenuEdPanes()) { MenuPane pn; pn.name = "Pane " + std::to_string(v->size() + 1); v->push_back(pn); menuEdPane = (int)v->size() - 1; menuEdItem = -1; ch = true; } }
        ImGui::SameLine(); if (ImGui::Button("+ Item...")) ImGui::OpenPopup("additem");
        if (ImGui::BeginPopup("additem")) {
            for (int k = 0; k < (int)MenuKind::COUNT; k++) if (ImGui::Selectable(menuKindName((MenuKind)k))) {
                MenuPane* p = MenuEdPane(); if (!p) { Toast("Pick a pane first"); break; }
                MenuItem it; it.kind = (MenuKind)k; it.name = menuKindName((MenuKind)k);
                if (it.kind == MenuKind::Button) { it.text = "Button"; it.act = MenuAct::Resume; }
                if (it.kind == MenuKind::Text) it.text = "Text";
                if (it.kind == MenuKind::Panel) { it.w = 0.5f; it.h = 0.3f; }
                if (it.kind == MenuKind::ItemList || it.kind == MenuKind::BeamList || it.kind == MenuKind::ScanList || it.kind == MenuKind::ScanText || it.kind == MenuKind::ScanModel) { it.y = 0.15f; it.h = 0.8f; it.textSize = 32; }
                p->items.push_back(it); menuEdItem = (int)p->items.size() - 1; ch = true;
            }
            ImGui::EndPopup();
        }
        if (ImGui::Button("Duplicate")) {
            if (MenuItem* it = MenuEdItem()) { MenuItem c = *it; c.name += " copy"; c.y = std::min(0.95f, c.y + 0.05f); MenuEdPane()->items.push_back(c); menuEdItem = (int)MenuEdPane()->items.size() - 1; ch = true; }
            else if (MenuPane* p = MenuEdPane()) { MenuPane c = *p; c.name += " copy"; c.pos.y -= 0.1; MenuEdPanes()->push_back(c); menuEdPane = (int)MenuEdPanes()->size() - 1; ch = true; }
            else if (!menuEdAlways && menuEdPage >= 0 && menuEdPage < (int)menu.pages.size()) { MenuPage c = menu.pages[menuEdPage]; c.name += " copy"; menu.pages.push_back(c); menuEdPage = (int)menu.pages.size() - 1; ch = true; }
        }
        ImGui::SameLine(); if (ImGui::Button("Delete")) {
            if (MenuEdItem()) { MenuEdPane()->items.erase(MenuEdPane()->items.begin() + menuEdItem); menuEdItem = -1; ch = true; }
            else if (MenuEdPane()) { MenuEdPanes()->erase(MenuEdPanes()->begin() + menuEdPane); menuEdPane = -1; ch = true; }
            else if (!menuEdAlways && menuEdPage >= 0 && menuEdPage < (int)menu.pages.size() && menu.pages.size() > 1) { menu.pages.erase(menu.pages.begin() + menuEdPage); menuEdPage = 0; ch = true; }
        }
        auto move = [&](int d) {
            if (MenuEdItem()) { auto& v = MenuEdPane()->items; int j = menuEdItem + d; if (j >= 0 && j < (int)v.size()) { std::swap(v[menuEdItem], v[j]); menuEdItem = j; ch = true; } }
            else if (MenuEdPane()) { auto& v = *MenuEdPanes(); int j = menuEdPane + d; if (j >= 0 && j < (int)v.size()) { std::swap(v[menuEdPane], v[j]); menuEdPane = j; ch = true; } }
            else if (!menuEdAlways) { int j = menuEdPage + d; if (j >= 0 && j < (int)menu.pages.size()) { std::swap(menu.pages[menuEdPage], menu.pages[j]); menuEdPage = j; ch = true; } }
        };
        ImGui::SameLine(); if (ImGui::ArrowButton("##mup", ImGuiDir_Up)) move(-1);
        ImGui::SameLine(); if (ImGui::ArrowButton("##mdn", ImGuiDir_Down)) move(1);
        ImGui::Spacing();
        if (ImGui::SmallButton("Use the new three-pane menu")) ImGui::OpenPopup("menureset");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The sharp helmet menu: tabs on top (System, Inventory, Log), three bent panes, Options / Quick save / Quit below.");
        ImGui::SameLine(); if (ImGui::SmallButton("The first menu")) ImGui::OpenPopup("menuclassic");
        if (ImGui::BeginPopup("menuclassic")) { ImGui::TextUnformatted("Replace this whole menu with the first one (Main, Inventory, Logbook)?"); if (ImGui::Button("Yes, replace it")) { menu = classicMenu(); menuEdAlways = false; menuEdPage = 0; menuEdPane = -1; menuEdItem = -1; ch = true; ImGui::CloseCurrentPopup(); } ImGui::EndPopup(); }
        if (ImGui::BeginPopup("menureset")) { ImGui::TextUnformatted("Replace this whole menu with the new three-pane one?"); if (ImGui::Button("Yes, replace it")) { menu = defaultMenu(); menuEdAlways = false; menuEdPage = 0; menuEdPane = -1; menuEdItem = -1; ch = true; ImGui::CloseCurrentPopup(); } ImGui::EndPopup(); }
    }

void App::MenuCanvas(ImVec2 avail, bool& ch) {   // the picked pane laid out flat: click an item to pick it, drag to move, the corner to resize
        MenuPane* p = MenuEdPane();
        if (!p) { ImGui::TextDisabled("Pick a pane (or an item) on the left to lay it out here."); return; }
        int idx = (menuEdAlways ? 0 : (int)menu.always.size()) + menuEdPane;
        float W = (float)MENU_PANE_W, H = (float)menuPaneHeight(*p), k = std::min(avail.x / W, avail.y / H); ImVec2 sz(W * k, H * k);
        ImVec2 o = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(o, ImVec2(o.x + sz.x, o.y + sz.y), IM_COL32(20, 24, 30, 255));
        if (idx < (int)menuTargets.size() && menuTargets[idx].srv) dl->AddImage((ImTextureID)(intptr_t)menuTargets[idx].srv.Get(), o, ImVec2(o.x + sz.x, o.y + sz.y));
        ImGui::InvisibleButton("menucanvas", sz);
        ImGuiIO& io = ImGui::GetIO(); float mx = (io.MousePos.x - o.x) / sz.x, my = (io.MousePos.y - o.y) / sz.y;
        for (int i = 0; i < (int)p->items.size(); i++) {
            const MenuItem& it = p->items[i]; ImVec2 a(o.x + it.x * sz.x, o.y + it.y * sz.y), b(o.x + (it.x + it.w) * sz.x, o.y + (it.y + it.h) * sz.y);
            bool sel = i == menuEdItem; dl->AddRect(a, b, sel ? IM_COL32(255, 210, 80, 255) : IM_COL32(255, 255, 255, 60), 0, sel ? 2.f : 1.f, ImDrawFlags_None);
            if (sel) dl->AddRectFilled(ImVec2(b.x - 8, b.y - 8), b, IM_COL32(255, 210, 80, 255));
        }
        if (ImGui::IsItemActivated()) {
            menuDragMode = 0; MenuItem* s = MenuEdItem();
            if (s && std::fabs(mx - (s->x + s->w)) * sz.x < 10 && std::fabs(my - (s->y + s->h)) * sz.y < 10) menuDragMode = 2;
            else {
                int hitI = -1; for (int i = (int)p->items.size() - 1; i >= 0; i--) { const MenuItem& it = p->items[i]; if (mx >= it.x && mx <= it.x + it.w && my >= it.y && my <= it.y + it.h) { hitI = i; break; } }
                menuEdItem = hitI; if (hitI >= 0) menuDragMode = 1;
            }
            menuDragX = mx; menuDragY = my;
        }
        if (ImGui::IsItemActive() && menuDragMode) if (MenuItem* s = MenuEdItem()) {
            float dx = mx - menuDragX, dy = my - menuDragY; menuDragX = mx; menuDragY = my;
            if (dx != 0 || dy != 0) {
                if (menuDragMode == 1) { s->x = std::clamp(s->x + dx, -0.5f, 1.f); s->y = std::clamp(s->y + dy, -0.5f, 1.f); }
                else { s->w = std::clamp(s->w + dx, 0.02f, 1.5f); s->h = std::clamp(s->h + dy, 0.02f, 1.5f); }
                ch = true;
            }
        }
        ImGui::TextDisabled("%s: drag an item to move it, its corner to resize it", p->name.c_str());
    }

void App::MenuProps(bool& ch) {
        float ui = settings.uiScale;
        if (MenuItem* it = MenuEdItem()) {
            ImGui::SeparatorText("Item");
            Prop("Name"); ch |= ImGui::InputText("##min", &it->name);
            int k = (int)it->kind; Prop("Kind");
            if (ImGui::BeginCombo("##mik", menuKindName(it->kind))) { for (int i = 0; i < (int)MenuKind::COUNT; i++) if (ImGui::Selectable(menuKindName((MenuKind)i), i == k)) { it->kind = (MenuKind)i; ch = true; } ImGui::EndCombo(); }
            float xy[2] = { it->x, it->y }, wh[2] = { it->w, it->h };
            Prop("Where (left, top)"); if (ImGui::DragFloat2("##mixy", xy, 0.002f, -0.5f, 1.f, "%.3f")) { it->x = xy[0]; it->y = xy[1]; ch = true; }
            Prop("Size"); if (ImGui::DragFloat2("##miwh", wh, 0.002f, 0.02f, 1.5f, "%.3f")) { it->w = wh[0]; it->h = wh[1]; ch = true; }
            Prop("Colour"); ch |= ColorU32("##mic", it->color);
            Prop("See-through"); ch |= ImGui::SliderFloat("##mia", &it->alpha, 0, 1, "%.2f");
            bool hasText = it->kind == MenuKind::Text || it->kind == MenuKind::Button;
            if (hasText) {
                Prop("Text");
                if (it->kind == MenuKind::Text) ch |= ImGui::InputTextMultiline("##mit", &it->text, ImVec2(-1, 70 * ui)); else ch |= ImGui::InputText("##mit", &it->text);
                Hint("{game} {world} {energy} {maxenergy} {missiles} {scans} are filled in.");
            }
            if (it->kind != MenuKind::Panel && it->kind != MenuKind::Image && it->kind != MenuKind::ScanModel) { Prop("Text size"); ch |= ImGui::SliderFloat("##mis", &it->textSize, 12, 120, "%.0f"); }
            if (hasText) { const char* al[] = { "Left", "Middle", "Right" }; Prop("Line up"); ch |= ImGui::Combo("##mial", &it->align, al, 3); }
            if (it->kind == MenuKind::Panel) {
                Prop("Filled"); ch |= ImGui::Checkbox("##mif", &it->filled);
                if (!it->filled) { Prop("Line"); ch |= ImGui::SliderFloat("##mith", &it->thickness, 1, 12, "%.0f"); }
                Prop("Round corners"); ch |= ImGui::SliderFloat("##mir", &it->rounding, 0, 60, "%.0f");
            }
            if (it->kind == MenuKind::Image) { Prop("Picture"); ch |= ImGui::InputText("##mim", &it->image); Hint("The name of a picture in the assets (like on the HUD)."); }
            if (it->kind == MenuKind::Options) {   // which options: all (with their own tabs) or one group
                const auto& gs = optionGroups(); int cur = 0; for (int k = 0; k < (int)gs.size(); k++) if (gs[k] == it->text) cur = k + 1;
                const char* partName = it->text == "@categories" ? "Just the categories" : it->text == "@list" ? "Just the open category's options" : it->text == "@detail" ? "Just the picked option" : nullptr;
                Prop("Shows"); if (ImGui::BeginCombo("##mio", partName ? partName : cur ? gs[cur - 1].c_str() : "All (Sound, Graphics, Controls as tabs)")) {
                    if (ImGui::Selectable("All (Sound, Graphics, Controls as tabs)", cur == 0)) { it->text.clear(); ch = true; }
                    for (int k = 0; k < (int)gs.size(); k++) if (ImGui::Selectable(gs[k].c_str(), cur == k + 1)) { it->text = gs[k]; ch = true; }
                    ImGui::Separator();
                    const char* pk[3] = { "@categories", "@list", "@detail" }; const char* pn[3] = { "Just the categories (a side pane)", "Just the open category's options (a side pane)", "Just the picked option, big (the middle)" };
                    for (int k = 0; k < 3; k++) if (ImGui::Selectable(pn[k], it->text == pk[k])) { it->text = pk[k]; ch = true; }
                    ImGui::EndCombo();
                }
                Hint("The player's own options: they are kept for this computer, not for the game. One group per item lets you put Sound, Graphics and Controls on panes of their own.");
                Prop("Own colours"); ch |= ImGui::Checkbox("##mioc", &it->ownColors);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: everything in the item's colour (above). On: its own text, picked and dim colours.");
                if (it->ownColors) { Prop("Text"); ch |= ColorU32("##mioc2", it->c2); Prop("Picked"); ch |= ColorU32("##mioc3", it->c3); Prop("Dim"); ch |= ColorU32("##mioc4", it->c4); }
            }
            if (it->kind == MenuKind::Button) {
                Prop("Does");
                if (ImGui::BeginCombo("##miact", menuActName(it->act))) { for (int i = 0; i < (int)MenuAct::COUNT; i++) if (ImGui::Selectable(menuActName((MenuAct)i), (int)it->act == i)) { it->act = (MenuAct)i; ch = true; } ImGui::EndCombo(); }
                if (it->act == MenuAct::GoTo) {
                    Prop("Page");
                    if (ImGui::BeginCombo("##mitg", it->target.empty() ? "(pick a page)" : it->target.c_str())) { for (auto& pg : menu.pages) if (ImGui::Selectable(pg.name.c_str(), pg.name == it->target)) { it->target = pg.name; ch = true; } ImGui::EndCombo(); }
                }
            }
            const char* what[] = { "A box or frame.", "Words (more lines: they wrap).", "A picture.", "Picked with the mouse or W / S and Enter: does what you set.", "The pages that are tabs; the one you are on is lit. Q / E switch too.",
                "Everything the game has: what you found by name, the rest as ???.", "Beams and missiles: pick the one to use.", "The scan index: what you scanned, by category. Picking one shows it in a Scan text and a Scan model.",
                "The picked scan entry: its name, category and text.", "The picked scan entry's model, turning." };
            Hint(what[std::clamp((int)it->kind, 0, 9)]);
        } else if (MenuPane* p = MenuEdPane()) {
            ImGui::SeparatorText("Pane");
            Prop("Name"); ch |= ImGui::InputText("##mpn", &p->name);
            ch |= DragV3("Where", p->pos, 0.005f, "%.3f");
            float r[3] = { p->yaw, p->pitch, p->roll }; Prop("Turn (side, tilt, roll)"); if (ImGui::DragFloat3("##mpr", r, 0.5f, -180, 180, "%.0f")) { p->yaw = r[0]; p->pitch = r[1]; p->roll = r[2]; ch = true; }
            Prop("Width"); ch |= ImGui::SliderFloat("##mpw", &p->width, 0.05f, 3, "%.2f");
            Prop("Height"); ch |= ImGui::SliderFloat("##mph", &p->height, 0.05f, 3, "%.2f");
            Prop("Bend side to side"); ch |= ImGui::SliderFloat("##mpbx", &p->bendX, 0, 1, "%.2f");
            Prop("Bend top to bottom"); ch |= ImGui::SliderFloat("##mpby", &p->bendY, 0, 1, "%.2f");
            Prop("Colour"); ch |= ColorU32("##mpc", p->color);
            Prop("Dark glass behind"); ch |= ImGui::SliderFloat("##mpbk", &p->backing, 0, 1, "%.2f");
            Prop("Glow"); ch |= ImGui::SliderFloat("##mpgl", &p->bloom, 0, 2, "%.2f");
            Prop("Frame"); ch |= ImGui::Checkbox("##mpfr", &p->frame);
            Hint("A pane is a bent sheet inside the helmet, like a HUD plane. Turn panes on the left and right toward you (side turn) for a wrap-around look.");
        } else if (!menuEdAlways && menuEdPage >= 0 && menuEdPage < (int)menu.pages.size()) {
            MenuPage& P = menu.pages[menuEdPage];
            ImGui::SeparatorText("Page");
            Prop("Name"); { std::string old = P.name; if (ImGui::InputText("##mpgn", &P.name)) { ch = true; for (auto& pg : menu.pages) for (auto& pn : pg.panes) for (auto& it : pn.items) if (it.target == old) it.target = P.name; for (auto& pn : menu.always) for (auto& it : pn.items) if (it.target == old) it.target = P.name; } }
            Prop("A tab"); ch |= ImGui::Checkbox("##mptab", &P.tab);
            Hint("Tabs are in the tab bar and Q / E go through them. A page that is not a tab can still be opened by a button (Go to a page), and Back returns from it. The first page is where the menu opens.");
            if (menuEdPage > 0 && ImGui::Button("Make it open first")) { std::swap(menu.pages[0], menu.pages[menuEdPage]); menuEdPage = 0; ch = true; }
        } else ImGui::TextDisabled("Pick a page, pane or item on the left.");
        ImGui::SeparatorText("All pages");
        Prop("New page slides in"); ch |= ImGui::SliderFloat("##mslide", &menu.slide, 0, 1, "%.2f s");
    }

void App::MenuTab() {
        float ui = settings.uiScale; bool ch = false; menuPreview = true;
        if (menu.pages.empty()) {
            ImGui::Spacing(); Hint("The pause menu: pages shown as tabs, each made of bent panes inside the helmet with text, buttons, pictures and lists (items, beams, the scan index).");
            if (ImGui::Button("Start with the example menu")) { menu = defaultMenu(); SaveMenu(); }
            return;
        }
        menuEdPage = std::clamp(menuEdPage, 0, (int)menu.pages.size() - 1);
        float listW = 260 * ui, propW = 340 * ui, sp = ImGui::GetStyle().ItemSpacing.x;
        ImGui::BeginChild("menulist", ImVec2(listW, 0), ImGuiChildFlags_Borders); MenuList(ch); ImGui::EndChild();
        ImGui::SameLine();
        float midW = std::max(200.f, ImGui::GetContentRegionAvail().x - propW - sp), midH = ImGui::GetContentRegionAvail().y;
        ImGui::BeginChild("menumid", ImVec2(midW, midH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        {
            float asp = (float)rw / std::max(1, rh); ImVec2 psz(midW, midW / asp); if (psz.y > midH * 0.55f) psz = ImVec2(midH * 0.55f * asp, midH * 0.55f);
            ImGui::TextDisabled("Through the camera: %s", menuEdAlways ? "every page (shown with the picked page)" : ("the page \"" + menu.pages[menuEdPage].name + "\"").c_str());
            hudPrevWant = ImVec2(std::floor(psz.x), std::floor(psz.y));
            if (hudPrev.srv) ImGui::Image((ImTextureID)(intptr_t)hudPrev.srv.Get(), psz); else ImGui::Dummy(psz);
            MenuCanvas(ImVec2(midW, ImGui::GetContentRegionAvail().y - ImGui::GetTextLineHeightWithSpacing()), ch);
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("menuprops", ImVec2(0, 0), ImGuiChildFlags_Borders); MenuProps(ch); ImGui::EndChild();
        if (ch) SaveMenu();
    }

void App::VisorsTab() {
        float ui = settings.uiScale; bool ch = false; visorEd = std::clamp(visorEd, 0, VISORS - 1); previewVisor = visorEd;
        float listW = 230 * ui, propW = 360 * ui, sp = ImGui::GetStyle().ItemSpacing.x;
        ImGui::BeginChild("visorlist", ImVec2(listW, 0), ImGuiChildFlags_Borders);
        for (int v = 0; v < VISORS; v++) if (ImGui::Selectable(visorName((VisorKind)v), visorEd == v)) visorEd = v;
        ImGui::Separator();
        if (visorEd == 0) Hint("The Combat Visor: always there. Beams and missiles only fire with it.");
        else {
            ItemType t = visorEd == 1 ? ItemType::ScanVisor : visorEd == 2 ? ItemType::ThermalVisor : ItemType::XRayVisor;
            for (const ItemDef& d : items.items) if (d.type == t) { ImGui::TextDisabled("In the game: %s", d.used ? "yes" : "no"); ImGui::TextDisabled("From the start: %s", d.startsOwned ? "yes" : "no (a pickup)"); }
            if (ImGui::SmallButton("Items...")) selectItemsTab = true;
            Hint(visorEd == 1 ? "Scan Visor: markers on everything with a scan entry; aim at one and hold the right mouse button. What you scan goes into the scan index (the Logbook in the menu)."
                 : visorEd == 2 ? "Thermal Visor: for now only its look (bright = hot). Seeing heat through things comes with the enemies." : "X-Ray Visor: for now only its look. Seeing through walls comes later.");
        }
        Hint("V switches visors while playing (only the ones you have).");
        ImGui::EndChild(); ImGui::SameLine();
        float midW = std::max(200.f, ImGui::GetContentRegionAvail().x - propW - sp), midH = ImGui::GetContentRegionAvail().y;
        ImGui::BeginChild("visormid", ImVec2(midW, midH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        {
            float asp = (float)rw / std::max(1, rh); ImVec2 psz(midW, midW / asp); if (psz.y > midH - 30 * ui) psz = ImVec2((midH - 30 * ui) * asp, midH - 30 * ui);
            ImGui::TextDisabled("Through the camera, with the %s", visorName((VisorKind)visorEd));
            hudPrevWant = ImVec2(std::floor(psz.x), std::floor(psz.y));
            if (hudPrev.srv) ImGui::Image((ImTextureID)(intptr_t)hudPrev.srv.Get(), psz); else ImGui::Dummy(psz);
        }
        ImGui::EndChild(); ImGui::SameLine();
        ImGui::BeginChild("visorprops", ImVec2(0, 0), ImGuiChildFlags_Borders);
        VisorFx& x = visors.fx[visorEd];
        ImGui::SeparatorText("Colour");
        Prop("Tint"); ch |= ColorU32("##vt", x.tint);
        Prop("  how much"); ch |= ImGui::SliderFloat("##vta", &x.tintAmount, 0, 1, "%.2f");
        Prop("Colourfulness"); ch |= ImGui::SliderFloat("##vs", &x.saturation, 0, 2, "%.2f");
        Prop("Contrast"); ch |= ImGui::SliderFloat("##vc", &x.contrast, 0.3f, 2.5f, "%.2f");
        Prop("Brightness"); ch |= ImGui::SliderFloat("##vb", &x.brightness, 0.2f, 2, "%.2f");
        Prop("Heat colours"); ch |= ImGui::SliderFloat("##vh", &x.heat, 0, 1, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Colours by brightness, like a thermal camera: dark = cold (blue), bright = hot (yellow, white).");
        ImGui::SeparatorText("Lines and grain");
        Prop("Scan lines"); ch |= ImGui::SliderFloat("##vl", &x.lines, 0, 1, "%.2f");
        Prop("  how many"); ch |= ImGui::SliderFloat("##vlc", &x.lineCount, 20, 800, "%.0f");
        Prop("  moving"); ch |= ImGui::SliderFloat("##vls", &x.lineSpeed, -10, 10, "%.1f");
        Prop("Grain"); ch |= ImGui::SliderFloat("##vn", &x.noise, 0, 0.3f, "%.3f");
        ImGui::SeparatorText("Edges");
        Prop("Outlines"); ch |= ImGui::SliderFloat("##ve", &x.edges, 0, 2, "%.2f");
        Prop("  colour"); ch |= ColorU32("##vec", x.edgeColor);
        Prop("Colour fringes"); ch |= ImGui::SliderFloat("##vch", &x.chroma, 0, 8, "%.1f px");
        Prop("Dark edges"); ch |= ImGui::SliderFloat("##vv", &x.vignette, 0, 1.5f, "%.2f");
        if (ImGui::Button("Back to its starter look")) { x = defaultVisors().fx[visorEd]; ch = true; }
        if (visorEd == 1) {
            ImGui::SeparatorText("Scanning");
            Prop("Reaches"); ch |= ImGui::SliderFloat("##vsr", &visors.scanRange, 4, 120, "%.0f blocks");
            Prop("Seconds to scan"); ch |= ImGui::SliderFloat("##vst", &visors.scanTime, 0.2f, 6, "%.1f");
            Prop("Marker"); ch |= ColorU32("##vmk", visors.markColor);
            Prop("Important marker"); ch |= ColorU32("##vmi", visors.importantColor);
            Prop("Scanned marker"); ch |= ColorU32("##vmd", visors.doneColor);
            ImGui::SeparatorText("Scan entries");
            if (scanLib.defs.empty()) ImGui::TextDisabled("None yet: give an object a scan entry (its inspector: Scan).");
            int del = -1;
            for (int i = 0; i < (int)scanLib.defs.size(); i++) {
                const ScanDef& x = scanLib.defs[i]; int u = ScanUses(x.id); ImGui::PushID(x.id);
                ImGui::TextColored(x.important ? ImVec4(1, 0.4f, 0.35f, 1) : ImVec4(0.75f, 0.9f, 1, 1), "#%d  %s", x.id, x.name.empty() ? "(no name)" : x.name.c_str());
                ImGui::SameLine(); ImGui::TextDisabled("%s, %d object%s", x.category.c_str(), u, u == 1 ? "" : "s");
                if (u == 0) { ImGui::SameLine(); if (ImGui::SmallButton("Delete")) del = i; }
                ImGui::PopID();
            }
            if (del >= 0) { scanLib.defs.erase(scanLib.defs.begin() + del); SaveScans(); }
        }
        ImGui::SeparatorText("Switching");
        Prop("Flash"); ch |= ImGui::SliderFloat("##vfl", &visors.switchFlash, 0, 1, "%.2f s");
        Hint("Which HUD elements and parts show in which visor: Player > HUD, on each element and part (\"Shown in visors\").");
        ImGui::EndChild();
        if (ch) SaveVisors();
    }

bool App::GiveCoords(const std::string& site, const std::string& how) {   // false: known already (nothing shown)
        if (site.empty() || sitesOpen.count(site)) return false;
        std::vector<SiteRef> all = AllSites(); const SiteRef* r = nullptr; for (const SiteRef& x : all) if (x.name == site) r = &x;
        if (r && r->open) return false;
        sitesOpen.insert(site); sitesClosed.erase(site);
        coordSite = site; coordArea = r ? areaKindName(r->area) : ""; coordHow = how;
        GameSnd(&PlayerSounds::itemGet, SND_WORLD);
        int scr = screens.byRole(ScreenRole::Coordinates);
        if (scr >= 0) { itemGetKeyPrev = true; ShowScreen(scr, false); }
        else { savedBannerAt = animTime; savedBannerTitle = "COORDINATES RECEIVED"; savedBannerText = site + (coordArea.empty() ? "" : "  -  " + coordArea) + "\nA new destination for the gunship"; }
        return true;
    }

void App::CoordsInspector(WorldObject& o, bool& ch_) {
        ImGui::SeparatorText("Coordinates");
        Prop(o.kind == ObjKind::Pickup ? "Taking it gives" : o.kind == ObjKind::Trigger ? "A signal here gives" : "Scanning it gives");
        if (ImGui::BeginCombo("##coords", o.coords.empty() ? "(no coordinates)" : o.coords.c_str())) {
            if (ImGui::Selectable("(no coordinates)", o.coords.empty())) { o.coords.clear(); ch_ = true; }
            for (const SiteRef& r : AllSites()) { std::string lab = r.name + (r.open ? "   (on the map from the start)" : ""); if (ImGui::Selectable(lab.c_str(), o.coords == r.name)) { o.coords = r.name; ch_ = true; } }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The coordinates of a landing site that needs them: it shows up on the gunship's travel map, with the \"Coordinates received\" pop-up.\n(A landing site needs coordinates when \"On the map from the start\" is off.)");
        if (o.kind == ObjKind::Prop && !o.scan.on && !o.coords.empty()) Hint("It gives them when scanned: turn on \"Can be scanned\" above.");
    }

void App::PhysicsInspector(WorldObject& o, bool& ch_) {
        PhysSettings& P = o.phys;
        ImGui::SeparatorText("Physics");
        { const char* md[] = { "Static (stays where it is put)", "Dynamic (falls, tips over, gets pushed)" }; Prop("Physics"); ch_ |= ImGui::Combo("##phm", &P.mode, md, 2); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Dynamic: it has weight. It falls, tips over, rolls, bounces, stacks and slides; shots knock it, bombs throw it,\nSamus pushes it by walking (or rolling) into it. In Play only - back where you put it afterwards.");
        if (P.mode != 1) return;
        Prop("Weight"); ch_ |= ImGui::SliderFloat("##phw", &P.mass, 0.1f, 50, "%.1f", ImGuiSliderFlags_Logarithmic);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("1: a crate Samus pushes easily. 10: heavy - shots barely move it, a Power Bomb does.");
        Prop("Bounciness"); ch_ |= ImGui::SliderFloat("##phb", &P.bounce, 0, 0.9f, "%.2f");
        Prop("Friction"); ch_ |= ImGui::SliderFloat("##phf", &P.friction, 0, 1.5f, P.friction < 0.05f ? "ice" : "%.2f");
        { const char* wt[] = { "Sinks", "Floats" }; Prop("In water"); ch_ |= ImGui::Combo("##phwt", &P.water, wt, 2); }
        Prop("Hit sound"); ch_ |= SoundEdit("##phs", P.hitSound, false);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("When it lands or hits something - louder the harder.");
        if (o.brk.on) { Prop("Breaks when it hits"); ch_ |= ImGui::SliderFloat("##phbr", &P.breakSpeed, 0, 30, P.breakSpeed <= 0 ? "never" : "this hard (%.0f blocks/s)");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("It is breakable: a hit this hard breaks it too (dropped from high up, thrown by a bomb ...). About 8: a fall of 2 blocks; 14: 5 blocks."); }
        Hint("Its shape: its model's own collision boxes (Collision above). Placed objects it can land on, and other dynamic ones it stacks on.");
    }

void App::BreakableInspector(WorldObject& o, bool& ch_) {   // crates, rocks ...: what breaks it, how it breaks, what is in it, whether it comes back
        BreakSettings& B = o.brk; float ui = settings.uiScale;
        ImGui::SeparatorText("Breakable");
        Prop("Breakable"); if (ImGui::Checkbox("##brk", &B.on)) { ch_ = true; if (B.on && B.drops.empty() && B.hides.empty() && B.by.empty() && B.health == 0) {} }
        ImGui::SameLine(); if (ImGui::SmallButton("Crate")) { std::string h = B.hides; B = breakPreset("Crate"); B.hides = h; for (BreakDrop& d : B.drops) if (d.what == "Missile" && !weapons.missileCounter.empty()) d.what = weapons.missileCounter; ch_ = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Any shot breaks it into splinters; energy or missiles may fall out; it is back once you have left the room.");
        ImGui::SameLine(); if (ImGui::SmallButton("Rock")) { std::string h = B.hides; B = breakPreset("Rock"); B.hides = h; ch_ = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Only a missile breaks it: big chunks, dust, a little shake; gone for good.");
        if (!B.on) return;
        Prop("Breaks with"); ch_ |= BreakerCombo("##brkby", B.by);
        Prop("Tough"); ch_ |= ImGui::SliderFloat("##brkhp", &B.health, 0, 300, B.health <= 0 ? "one hit" : "%.0f damage");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("One hit: the first hit that can break it does. Else hits wear it down by their damage (a beam shot about 10, a missile 30, a bomb 15) - it shakes at each.");
        { const char* pc[] = { "None (only the burst)", "A few big chunks", "Little cubes" }; Prop("Pieces"); ch_ |= ImGui::Combo("##brkpc", &B.pieces, pc, 3); }
        Prop("Burst"); if (ImGui::BeginCombo("##brklk", breakLookName(B.look))) { for (int k = 0; k < (int)BreakLook::COUNT; k++) if (ImGui::Selectable(breakLookName((BreakLook)k), (int)B.look == k)) { B.look = (BreakLook)k; ch_ = true; } ImGui::EndCombo(); }
        { bool own = B.color != 0; Prop("Own colour"); if (ImGui::Checkbox("##brkoc", &own)) { B.color = own ? 0xB0A898 : 0; ch_ = true; } if (own) { ImGui::SameLine(); ch_ |= ColorU32("##brkc", B.color); } }
        Prop("Screen shake"); ch_ |= ImGui::SliderFloat("##brksh", &B.shake, 0, 1, B.shake <= 0.001f ? "none" : "%.2f");
        Prop("Hit sound"); ch_ |= SoundEdit("##brkhs", B.hitSound, false);
        Prop("Break sound"); ch_ |= SoundEdit("##brkbs", B.breakSound, false);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("None: the game's crumble sound.");
        ImGui::SeparatorText("In it");
        int del = -1;
        for (int i = 0; i < (int)B.drops.size(); i++) {
            BreakDrop& d = B.drops[i]; ImGui::PushID(3000 + i);
            ImGui::SetNextItemWidth(110 * ui); if (ImGui::BeginCombo("##bdw", d.what.c_str())) {
                std::vector<std::string> opts{ "Energy" }; if (!weapons.missileCounter.empty()) opts.push_back(weapons.missileCounter); if (!items.powerBombCounter.empty()) opts.push_back(items.powerBombCounter);
                for (const std::string& w : opts) if (ImGui::Selectable(w.c_str(), d.what == w)) { d.what = w; ch_ = true; }
                ImGui::EndCombo();
            }
            ImGui::SameLine(); ImGui::SetNextItemWidth(70 * ui); ch_ |= ImGui::DragInt("##bda", &d.amount, 0.2f, 1, 999, "%d");
            ImGui::SameLine(); ImGui::SetNextItemWidth(90 * ui); { float pc = d.chance * 100; if (ImGui::SliderFloat("##bdc", &pc, 1, 100, "%.0f%%")) { d.chance = pc / 100; ch_ = true; } }
            ImGui::SameLine(); if (ImGui::SmallButton("x")) del = i;
            ImGui::PopID();
        }
        if (del >= 0) { B.drops.erase(B.drops.begin() + del); ch_ = true; }
        if (ImGui::SmallButton("+ Something that may fall out")) { BreakDrop d; B.drops.push_back(d); ch_ = true; }
        Hint("Energy, missiles, Power Bombs - each by its chance. Nothing the player can't use yet (no missiles before the launcher).");
        Prop("Hides"); if (ImGui::BeginCombo("##brkhd", B.hides.empty() ? "(nothing)" : B.hides.c_str())) {
            if (ImGui::Selectable("(nothing)", B.hides.empty())) { B.hides.clear(); ch_ = true; }
            std::vector<std::string> names; for (const WorldObject& q : objects) if (!q.name.empty() && q.id != o.id && q.kind != ObjKind::Trigger && std::find(names.begin(), names.end(), q.name) == names.end()) names.push_back(q.name);
            std::sort(names.begin(), names.end());
            for (const std::string& n : names) if (ImGui::Selectable(n.c_str(), B.hides == n)) { B.hides = n; ch_ = true; }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("An object (by its name) that isn't there until this breaks: an expansion inside a rock, an enemy in a crate...\nPut it inside (or where it should appear).");
        Prop("Comes back"); if (ImGui::BeginCombo("##brkbk", breakBackName(B.back))) { for (int k = 0; k < (int)BreakBack::COUNT; k++) if (ImGui::Selectable(breakBackName((BreakBack)k), (int)B.back == k)) { B.back = (BreakBack)k; ch_ = true; } ImGui::EndCombo(); }
        if (B.back == BreakBack::After) { Prop("After"); ch_ |= ImGui::SliderFloat("##brkba", &B.backAfter, 1, 600, "%.0f s", ImGuiSliderFlags_Logarithmic); }
        if (B.back == BreakBack::LeaveRoom) Hint("Its room: the map camera's room it is in. In no room: once you are far away.");
        if (!B.hides.empty() && B.back != BreakBack::Never) Hint("It hides something: \"Never\" is safer - else what it hides goes back inside when it comes back (if not taken).");
        Hint("Event cards: \"When something breaks\" - name it to use it there.");
    }

void App::ScanInspector(WorldObject& o) {
        float ui = settings.uiScale; bool ch = false;
        ImGui::SeparatorText("Scan");
        Prop("Can be scanned"); ImGui::Checkbox("##scon", &o.scan.on);
        if (!o.scan.on) return;
        ScanDef* d = scanLib.find(o.scan.id);
        Prop("Scan entry");
        std::string shown = d ? "#" + std::to_string(d->id) + "  " + (d->name.empty() ? "(no name)" : d->name) : "(none: pick or make one)";
        if (ImGui::BeginCombo("##scid", shown.c_str())) {
            if (ImGui::Selectable("+ New entry")) { ScanDef n; n.name = o.name; o.scan.id = scanLib.add(n); ch = true; }
            for (const ScanDef& x : scanLib.defs) { std::string l = "#" + std::to_string(x.id) + "  " + (x.name.empty() ? "(no name)" : x.name) + "   (" + std::to_string(ScanUses(x.id)) + ")"; if (ImGui::Selectable(l.c_str(), x.id == o.scan.id)) o.scan.id = x.id; }
            ImGui::EndCombo();
        }
        d = scanLib.find(o.scan.id);
        if (!d) { if (ImGui::Button("Make a new entry for it")) { ScanDef n; n.name = o.name; o.scan.id = scanLib.add(n); SaveScans(); } Hint("A scan entry is written once and has an ID; any number of objects can show the same one (scan one door, and every door with that entry counts as scanned)."); return; }
        int uses = ScanUses(d->id);
        ImGui::TextDisabled("ID %d, used by %d object%s", d->id, uses, uses == 1 ? "" : "s");
        if (uses > 1) { ImGui::SameLine(); if (ImGui::SmallButton("Give this one its own copy")) { ScanDef c = *d; c.id = 0; c.name += " (copy)"; o.scan.id = scanLib.add(c); SaveScans(); return; } }
        Prop("Name"); ch |= ImGui::InputText("##scn", &d->name);
        Prop("Category"); ch |= ImGui::InputText("##scc", &d->category);
        { std::vector<std::string> cats; for (const ScanDef& x : scanLib.defs) if (!x.category.empty() && std::find(cats.begin(), cats.end(), x.category) == cats.end()) cats.push_back(x.category);
          for (const char* c : { "Research", "Creatures", "Lore", "Pirate Data" }) if (std::find(cats.begin(), cats.end(), c) == cats.end()) cats.push_back(c);
          ImGui::SameLine(); if (ImGui::SmallButton("...")) ImGui::OpenPopup("scancats");
          if (ImGui::BeginPopup("scancats")) { for (auto& c : cats) if (ImGui::Selectable(c.c_str())) { d->category = c; ch = true; } ImGui::EndPopup(); } }
        Prop("Important (red)"); ch |= ImGui::Checkbox("##scimp", &d->important);
        Prop("Seconds to scan"); ch |= ImGui::SliderFloat("##sct", &d->time, 0, 10, d->time <= 0 ? "the visor's own" : "%.1f s");
        ImGui::TextDisabled("Text");
        ch |= ImGui::InputTextMultiline("##sctext", &d->text, ImVec2(-1, 120 * ui));
        if (uses > 1) ImGui::TextDisabled("(changes here show on all %d objects with this entry)", uses);
        Hint("The Scan Visor shows a marker on it. Scanning it once puts the entry into the scan index (the Logbook in the menu), and every object with the same entry counts as scanned too (its marker turns blue).");
        if (ch) SaveScans();
    }
