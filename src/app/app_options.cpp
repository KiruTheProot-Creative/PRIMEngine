// app_options.cpp : part of App (app.h) - the game's Options menu, in the title's look (optionsmenu.h has what it does):
// OPTIONS, the tabs, a centred list with each value between arrows, the tip, and the keys at the bottom. Changes wait for Apply.
#include "app.h"
#include "uikit.h"

// ---------------------------------------------------------------- the game's font in ImGui (the project's fonts folder), letter-spaced text
void App::GameFontStep() {   // (between frames: ImGui takes new fonts then)
        if (gameFontTried || !(titleOn || playMode || optOn)) return;
        gameFontTried = true;
        std::string f = TitleFontFile(), d;
        if (f.empty() || !vfsRead(f, d) || d.empty()) { fontGame = fontBody; return; }
        void* mem = IM_ALLOC(d.size()); std::memcpy(mem, d.data(), d.size());
        fontGame = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(mem, (int)d.size(), 24.f);
        if (!fontGame) fontGame = fontBody;
    }

static const char* nextChar(const char* p) { unsigned c = 0; int n = ImTextCharFromUtf8(&c, p, nullptr); return p + std::max(1, n); }
float App::SpacedWidth(float size, const char* s, float track) {
        ImFont* f = fontGame ? fontGame : ImGui::GetFont(); float w = 0; int n = 0;
        for (const char* p = s; *p; p = nextChar(p)) { w += f->CalcTextSizeA(size, FLT_MAX, 0, p, nextChar(p)).x; n++; }
        return w + (n > 1 ? (n - 1) * track * size : 0);
    }
void App::SpacedText(ImDrawList* dl, float size, ImVec2 at, ImU32 col, const char* s, float track, float align) {   // align: 0 left, 0.5 middle, 1 right of `at`
        ImFont* f = fontGame ? fontGame : ImGui::GetFont();
        float x = std::round(at.x - SpacedWidth(size, s, track) * align), y = std::round(at.y - size * 0.5f);
        for (const char* p = s; *p; p = nextChar(p)) { const char* q = nextChar(p); dl->AddText(f, size, ImVec2(x, y), col, p, q); x += f->CalcTextSizeA(size, FLT_MAX, 0, p, q).x + track * size; }
    }
static void diamond(ImDrawList* dl, ImVec2 c, float r, ImU32 col) { dl->AddQuadFilled(ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y), col); }
static void chevron(ImDrawList* dl, ImVec2 c, float r, int dir, ImU32 col, float th) { dl->AddLine(ImVec2(c.x - dir * r * 0.5f, c.y - r), ImVec2(c.x + dir * r * 0.5f, c.y), col, th); dl->AddLine(ImVec2(c.x + dir * r * 0.5f, c.y), ImVec2(c.x - dir * r * 0.5f, c.y + r), col, th); }
static ImU32 grey(int v, float a) { return IM_COL32(v, v, std::min(255, v + 4), (int)(std::clamp(a, 0.f, 1.f) * 255)); }

// ---------------------------------------------------------------- opening, closing
void App::OpenOptions() {
        optMenu.open(settings); optOn = true; optFade = 0; optTip.clear();
        UiSnd(&PlayerSounds::optionsOpen);
    }
void App::CloseOptions() { optOn = false; optMenu.rebinding = optMenu.rebindingPad = -1; UiSnd(&PlayerSounds::optionsClose); }
void App::OptionsApply() {
        int n = menuDifferences(optMenu.pending, settings);
        Settings before = settings; optMenu.apply(settings);
        for (const OptionDef& d : optionDefs()) if (d.type != OptType::Key && std::fabs(optionGet(before, d) - optionGet(settings, d)) > 1e-4f && d.key == "guess_materials") matsDirty = true;
        settings.save(settingsPath);
        if (n > 0) UiSnd(&PlayerSounds::optionsConfirm, &PlayerSounds::uiClick);
    }

// ---------------------------------------------------------------- keys
void App::OptionsKey(WPARAM k, bool repeat) {
        OptionsMenu& m = optMenu;
        if (m.rebinding >= 0 || m.rebindingPad >= 0) { if (k == VK_ESCAPE) { m.back(); UiSnd(&PlayerSounds::optionsBack, &PlayerSounds::uiBack); } return; }   // (the key itself: OptionsRebindPoll; a button: PadMenuStep)
        auto moveSnd = [&] { UiSnd(&PlayerSounds::optionsMove, &PlayerSounds::uiHover); };
        auto okSnd = [&] { UiSnd(&PlayerSounds::optionsConfirm, &PlayerSounds::uiClick); };
        if (m.ask == OptionsMenu::Ask::Leave) {   // Apply / Discard / Keep editing
            if (k == VK_LEFT || k == 'A' || k == VK_UP || k == 'W') { m.askSel = (m.askSel + 2) % 3; moveSnd(); }
            else if (k == VK_RIGHT || k == 'D' || k == VK_DOWN || k == 'S') { m.askSel = (m.askSel + 1) % 3; moveSnd(); }
            else if ((k == VK_RETURN || k == VK_SPACE || k == 'E') && !repeat) OptionsAsk(m.askSel);
            else if (k == VK_ESCAPE) { m.back(); UiSnd(&PlayerSounds::optionsBack, &PlayerSounds::uiBack); }
            return;
        }
        const OptionDef* d = m.picked();
        if (menuOn && !repeat && k != 'Q' && k != 'E' && settings.keys.uses(Act::Menu, (int)k)) { if (m.back()) { CloseOptions(); CloseGameMenu(); } return; }   // (in the game menu: its key closes it all)
        m.follow = true;
        if (k == VK_UP || k == 'W') { m.move(-1); optTip.clear(); moveSnd(); }
        else if (k == VK_DOWN || k == 'S') { m.move(1); optTip.clear(); moveSnd(); }
        else if (k == VK_LEFT || k == 'A') { m.change(-1); d && d->type == OptType::Key ? moveSnd() : okSnd(); }
        else if (k == VK_RIGHT || k == 'D') { m.change(1); d && d->type == OptType::Key ? moveSnd() : okSnd(); }
        else if (k == 'Q' || k == VK_PRIOR) { m.tabStep(-1); optTip.clear(); moveSnd(); }
        else if (k == 'E' || k == VK_NEXT || k == VK_TAB) { m.tabStep(1); optTip.clear(); moveSnd(); }
        else if ((k == VK_RETURN || k == VK_SPACE) && !repeat) {
            if (d && d->type == OptType::Key) { m.startRebind(); for (int vk = 1; vk < 256; vk++) capSnap[vk] = Down(vk); okSnd(); }
            else if (d && d->type == OptType::Pad) { m.startPadRebind(); okSnd(); }
            else if (m.dirty()) OptionsApply();
        }
        else if ((k == VK_BACK || k == VK_DELETE) && d && d->type == OptType::Key) { m.rebinding = d->act; m.rebindTo(0); okSnd(); }
        else if ((k == VK_BACK || k == VK_DELETE) && d && d->type == OptType::Pad) { m.rebindingPad = d->act; m.rebindPadTo(-1); okSnd(); }
        else if (k == 'R' && !repeat) { m.resetTab(); okSnd(); }
        else if (k == VK_ESCAPE && !repeat) { UiSnd(&PlayerSounds::optionsBack, &PlayerSounds::uiBack); if (m.back()) CloseOptions(); }
    }
void App::OptionsAsk(int i) {   // leaving with changes: 0 apply, 1 discard, 2 keep editing
        if (i == 0) { OptionsApply(); CloseOptions(); }
        else if (i == 1) { optMenu.discard(); UiSnd(&PlayerSounds::optionsConfirm, &PlayerSounds::uiClick); CloseOptions(); }
        else { optMenu.ask = OptionsMenu::Ask::None; UiSnd(&PlayerSounds::optionsBack, &PlayerSounds::uiBack); }
    }
void App::OptionsRebindPoll() {   // a key being set: the next key or mouse button pressed (one held when it started: once let go)
        if (optMenu.rebinding < 0) return;
        for (int vk = 1; vk < 255; vk++) {
            if (vk == VK_ESCAPE || vk == VK_BACK || vk == VK_DELETE || (vk >= 0x15 && vk <= 0x1A) || vk == 0xE5 || vk == VK_LWIN || vk == VK_RWIN || vk == VK_APPS || vk == VK_PACKET) continue;
            bool dn = Down(vk); if (!dn) { capSnap[vk] = false; continue; }
            if (capSnap[vk]) continue;
            int act = optMenu.rebinding; optMenu.rebindTo(vk);
            if (optMenu.lostAct >= 0) {
                const int* kk = optMenu.pending.keys.key[optMenu.lostAct];
                optTip = KeyLabel(vk) + " was also " + actName((Act)optMenu.lostAct) + (kk[0] || kk[1] ? " - it keeps its other key." : " - that has no key now.");
            } else optTip = std::string(actName((Act)act)) + ": " + KeyLabel(vk);
            for (int v = 1; v < 256; v++) capSnap[v] = Down(v);
            keysQuiet = GetTickCount64() + 250; return;
        }
    }

// ---------------------------------------------------------------- drawing (and the mouse)
void App::OptionsFrame(float dt, ImDrawList* inMenu, const uik::MenuSpace* ms) {   // inMenu: on the game menu's System tab, in its right panel (else the whole screen's)
        if (!optOn) return;
        OptionsRebindPoll();
        OptionsMenu& m = optMenu; ImGuiIO& io = ImGui::GetIO(); ImDrawList* dl = inMenu ? inMenu : ImGui::GetBackgroundDrawList();
        optFade = std::min(1.f, optFade + dt * 6); const float A = optFade;
        const float W = io.DisplaySize.x, H = io.DisplaySize.y, s = inMenu ? ms->s : H / 1080.f, cx = inMenu ? ms->P(1256, 0).x : W * 0.5f, oy = inMenu ? ms->P(0, 0).y : 0;
        const float tabY = inMenu ? 236.f : 202.f, ruleY = inMenu ? 268.f : 242.f, tipY = inMenu ? 850.f : 880.f, keysY = inMenu ? 968.f : 1020.f;
        auto X = [&](float dx) { return cx + dx * s; }; auto Y = [&](float dy) { return oy + dy * s; };
        if (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) padLast = false;   // (the mouse used: the keys are shown again)
        bool mouseOk = !io.WantCaptureMouse && m.rebinding < 0 && m.rebindingPad < 0, clicked = mouseOk && ImGui::IsMouseClicked(ImGuiMouseButton_Left), moved = io.MouseDelta.x != 0 || io.MouseDelta.y != 0;
        auto over = [&](float x0, float y0, float x1, float y1) { return mouseOk && io.MousePos.x >= x0 && io.MousePos.x < x1 && io.MousePos.y >= y0 && io.MousePos.y < y1; };
        auto moveSnd = [&] { UiSnd(&PlayerSounds::optionsMove, &PlayerSounds::uiHover); };
        auto okSnd = [&] { UiSnd(&PlayerSounds::optionsConfirm, &PlayerSounds::uiClick); };
        if (!inMenu) dl->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(3, 3, 5, (int)(150 * A)));   // (what is behind it, darker)
        // OPTIONS and the tabs
        if (!inMenu) SpacedText(dl, 46 * s, ImVec2(cx, Y(112)), grey(238, A), "OPTIONS", 0.38f);
        {
            float gap = 74 * s, total = 0, ws[OPT_TABS];
            for (int t = 0; t < OPT_TABS; t++) { ws[t] = SpacedWidth(24 * s, optTabName(t), 0.3f); total += ws[t] + (t ? gap : 0); }
            float x = cx - total * 0.5f;
            for (int t = 0; t < OPT_TABS; t++) {
                bool on = t == m.tab, hov = over(x - 14 * s, Y(tabY - 20), x + ws[t] + 14 * s, Y(tabY + 20)) && m.ask == OptionsMenu::Ask::None;
                SpacedText(dl, 24 * s, ImVec2(x, Y(tabY)), grey(on ? 240 : hov ? 190 : 120, A), optTabName(t), 0.3f, 0);
                if (on) { diamond(dl, ImVec2(x - 16 * s, Y(tabY)), 4.5f * s, grey(225, A)); diamond(dl, ImVec2(x + ws[t] + 16 * s, Y(tabY)), 4.5f * s, grey(225, A)); }
                if (hov && clicked && !on) { m.setTab(t); optTip.clear(); moveSnd(); }
                x += ws[t] + gap;
            }
            dl->AddLine(ImVec2(X(-560), Y(ruleY)), ImVec2(X(-14), Y(ruleY)), grey(105, 0.8f * A), 1); dl->AddLine(ImVec2(X(14), Y(ruleY)), ImVec2(X(560), Y(ruleY)), grey(105, 0.8f * A), 1);
            diamond(dl, ImVec2(cx, Y(ruleY)), 5 * s, grey(195, A));
        }
        // the list: a window of rows; the wheel scrolls it freely, the keys take it along
        const float top = inMenu ? 290.f : 300.f, rowH = 44; const int shown = 12;
        int n = (int)m.rows.size();
        const float wheel = mouseOk && m.ask == OptionsMenu::Ask::None ? io.MouseWheel : 0; const int firstWas = (int)m.scroll;
        m.scrollStep(wheel, shown);
        int first = (int)m.scroll; if (wheel != 0 && first != firstWas) moved = true;   // (scrolled under the resting pointer: what is under it now is picked)
        const OptionDef* pickedDef = m.picked();
        for (int r = first; r < std::min(n, first + shown); r++) {
            const OptRow& row = m.rows[r]; float y = Y(top + (r - first) * rowH + rowH * 0.5f);
            if (row.kind == OptRow::Heading) {
                float w = SpacedWidth(20 * s, row.text.c_str(), 0.42f) * 0.5f + 22 * s;
                SpacedText(dl, 20 * s, ImVec2(cx, y + 4 * s), grey(150, A), row.text.c_str(), 0.42f);
                dl->AddLine(ImVec2(X(-480), y + 4 * s), ImVec2(cx - w, y + 4 * s), grey(70, A), 1); dl->AddLine(ImVec2(cx + w, y + 4 * s), ImVec2(X(480), y + 4 * s), grey(70, A), 1);
                continue;
            }
            if (row.kind == OptRow::SubHeading) {
                std::string t = row.text; for (char& c : t) if (c >= 'a' && c <= 'z') c = (char)(c - 32);
                SpacedText(dl, 16 * s, ImVec2(X(-480), y + 6 * s), grey(105, A), t.c_str(), 0.24f, 0); continue;
            }
            const OptionDef& d = optionDefs()[row.def]; bool on = r == m.row;
            bool rowHover = over(X(-520), y - rowH * 0.5f * s, X(520), y + rowH * 0.5f * s) && m.ask == OptionsMenu::Ask::None;
            if (rowHover && moved && !on) { m.pickRow(r); optTip.clear(); moveSnd(); on = true; }
            if (on) {
                dl->AddRectFilled(ImVec2(X(-520), y - 19 * s), ImVec2(X(520), y + 19 * s), IM_COL32(255, 255, 255, (int)(11 * A)));
                diamond(dl, ImVec2(X(-505), y), 4.5f * s, grey(230, A)); diamond(dl, ImVec2(X(505), y), 4.5f * s, grey(230, A));
            }
            SpacedText(dl, 23 * s, ImVec2(X(-470), y), grey(on ? 242 : 168, A), d.label.c_str(), 0.06f, 0);
            bool changed = d.type == OptType::Key ? (m.pending.keys.key[d.act][0] != m.applied.keys.key[d.act][0] || m.pending.keys.key[d.act][1] != m.applied.keys.key[d.act][1])
                                                  : d.type != OptType::Preset && std::fabs(optionGet(m.pending, d) - optionGet(m.applied, d)) > 1e-4f;
            ImU32 vc = changed ? IM_COL32(236, 206, 150, (int)(255 * A)) : grey(on ? 240 : 196, A);   // (changed, not applied yet: warm)
            if (d.type == OptType::Key) {   // its two keys
                for (int sl = 0; sl < 2; sl++) {
                    float sx = X(sl ? 380 : 170); int vk = m.pending.keys.key[d.act][sl];
                    bool capt = on && m.rebinding == d.act && m.keySlot == sl;
                    std::string lab = capt ? ((int)(ImGui::GetTime() * 2) % 2 ? "PRESS A KEY" : "") : vk ? KeyLabel(vk) : "-";
                    SpacedText(dl, 21 * s, ImVec2(sx, y), capt ? grey(255, A) : vc, lab.c_str(), 0.08f);
                    if (on && m.keySlot == sl) dl->AddLine(ImVec2(sx - 70 * s, y + 16 * s), ImVec2(sx + 70 * s, y + 16 * s), grey(200, A), 1);
                    bool hov = over(sx - 95 * s, y - 20 * s, sx + 95 * s, y + 20 * s);
                    if (hov && clicked) { m.pickRow(r); m.keySlot = sl; m.startRebind(); for (int vk2 = 1; vk2 < 256; vk2++) capSnap[vk2] = Down(vk2); okSnd(); }
                    if (hov && mouseOk && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { m.pickRow(r); m.keySlot = sl; m.rebinding = d.act; m.rebindTo(0); okSnd(); }
                }
                continue;
            }
            if (d.type == OptType::Pad) {   // a controller button: named as on the controller in use
                int b = m.pending.pad.of((Act)d.act); bool capt = on && m.rebindingPad == d.act;
                std::string lab = capt ? ((int)(ImGui::GetTime() * 2) % 2 ? "PRESS A BUTTON" : "") : b >= 0 ? padButtonLabel((PadButton)b, pad.connected ? pad.kind : PadKind::Xbox) : "-";
                SpacedText(dl, 22 * s, ImVec2(X(270), y), capt ? grey(255, A) : vc, lab.c_str(), 0.06f);
                bool hov = over(X(120), y - 20 * s, X(420), y + 20 * s);
                if (hov && clicked) { m.pickRow(r); m.startPadRebind(); okSnd(); }
                if (hov && mouseOk && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { m.pickRow(r); m.rebindingPad = d.act; m.rebindPadTo(-1); okSnd(); }
                continue;
            }
            // the arrows, and the value between them (a slider: its bar)
            float lx = X(70), rx = X(470);
            chevron(dl, ImVec2(lx, y), 7 * s, -1, grey(on ? 220 : 110, A), 1.5f * s); chevron(dl, ImVec2(rx, y), 7 * s, 1, grey(on ? 220 : 110, A), 1.5f * s);
            if (over(lx - 22 * s, y - 20 * s, lx + 22 * s, y + 20 * s) && clicked) { m.pickRow(r); m.change(-1); okSnd(); }
            if (over(rx - 22 * s, y - 20 * s, rx + 22 * s, y + 20 * s) && clicked) { m.pickRow(r); m.change(1); okSnd(); }
            std::string val = optionText(m.pending, d);
            if (d.type == OptType::Slider) {
                float v = optionGet(m.pending, d), f = d.hi > d.lo ? (v - d.lo) / (d.hi - d.lo) : 0; const int segs = 12; float bx0 = X(100), bx1 = X(300), sw = (bx1 - bx0) / segs;
                for (int k = 0; k < segs; k++) { bool full = (k + 0.5f) / segs <= f + 1e-4f; dl->AddRectFilled(ImVec2(bx0 + k * sw + 1.5f * s, y - 7 * s), ImVec2(bx0 + (k + 1) * sw - 1.5f * s, y + 7 * s), full ? vc : grey(55, A)); }
                SpacedText(dl, 21 * s, ImVec2(X(445), y), vc, val.c_str(), 0.05f, 1);
                if (over(bx0, y - 14 * s, bx1, y + 14 * s) && ImGui::IsMouseDown(ImGuiMouseButton_Left) && mouseOk) {   // (clicked or dragged along the bar)
                    m.pickRow(r); float nv = d.lo + std::clamp((io.MousePos.x - bx0) / (bx1 - bx0), 0.f, 1.f) * (d.hi - d.lo); nv = std::round((nv - d.lo) / d.step) * d.step + d.lo;
                    if (std::fabs(nv - v) > 1e-5f) { optionSet(m.pending, d, nv); m.refresh(); if (clicked) okSnd(); }
                }
            } else SpacedText(dl, 22 * s, ImVec2(X(270), y), vc, val.c_str(), 0.06f);
        }
        if (n > shown) {   // the scroll bar
            float y0 = Y(top), y1 = Y(top + shown * rowH), a = y0 + (y1 - y0) * first / n, b = y0 + (y1 - y0) * std::min(n, first + shown) / n;
            dl->AddLine(ImVec2(X(548), y0), ImVec2(X(548), y1), grey(45, A), 1); dl->AddLine(ImVec2(X(548), a), ImVec2(X(548), b), grey(150, A), 2 * s);
        }
        // the tip (or what the last key set did)
        {
            std::string tip = !optTip.empty() ? optTip : pickedDef ? pickedDef->tip : "";
            if (pickedDef && pickedDef->type == OptType::Key && tip.empty()) tip = "Enter or click: set a key (then press it). Backspace or right click: no key.";
            if (pickedDef && pickedDef->type == OptType::Pad && optTip.empty()) tip = std::string(pad.connected ? pad.name + ": " : "No controller connected. ") + "Yes or click: set a button (then press it). Backspace or right click: none. Moving is the left stick, the camera the right one, Start pauses.";
            if (!tip.empty()) { ImFont* f = fontGame ? fontGame : ImGui::GetFont(); float fs = 19 * s; ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 1000 * s, tip.c_str());
                dl->AddText(f, fs, ImVec2(std::round(cx - std::min(ts.x, 1000 * s) * 0.5f), Y(tipY)), grey(150, A), tip.c_str(), nullptr, 1000 * s); }
        }
        // the keys at the bottom (each can be clicked)
        {
            int diffs = menuDifferences(m.pending, m.applied); char ap[48]; std::snprintf(ap, sizeof ap, diffs ? "APPLY (%d)" : "APPLY", diffs);
            struct F { const char* key; std::string what; int id; bool lit; };
            std::vector<F> fs = { { "Q / E", "TABS", 0, false }, { "ENTER", ap, 1, diffs > 0 }, { "R", "RESET TAB", 2, false }, { "ESC", "BACK", 3, false } };
            std::string padTabs, padYes, padReset, padBack;
            if (padLast && pad.connected) {   // (the controller used last: its buttons)
                padTabs = padButtonLabel(PadButton::LeftShoulder, pad.kind) + " / " + padButtonLabel(PadButton::RightShoulder, pad.kind);
                padYes = padButtonLabel(padConfirm(pad.kind, settings.padConfirm), pad.kind); padReset = padButtonLabel(PadButton::North, pad.kind); padBack = padButtonLabel(padCancel(pad.kind, settings.padConfirm), pad.kind);
                fs[0].key = padTabs.c_str(); fs[1].key = padYes.c_str(); fs[2].key = padReset.c_str(); fs[3].key = padBack.c_str();
            }
            float gap = 56 * s, total = 0; std::vector<float> ws;
            for (auto& f : fs) { float w = SpacedWidth(17 * s, f.key, 0.15f) + 12 * s + SpacedWidth(19 * s, f.what.c_str(), 0.25f); ws.push_back(w); total += w; }
            total += gap * (fs.size() - 1); float x = cx - total * 0.5f;
            for (size_t i = 0; i < fs.size(); i++) {
                float kw = SpacedWidth(17 * s, fs[i].key, 0.15f); bool hov = over(x - 8 * s, Y(keysY - 20), x + ws[i] + 8 * s, Y(keysY + 20)) && m.ask == OptionsMenu::Ask::None;
                dl->AddRect(ImVec2(x - 6 * s, Y(keysY - 12)), ImVec2(x + kw + 6 * s, Y(keysY + 12)), grey(90, A), 3 * s);
                SpacedText(dl, 17 * s, ImVec2(x, Y(keysY)), grey(150, A), fs[i].key, 0.15f, 0);
                SpacedText(dl, 19 * s, ImVec2(x + kw + 14 * s, Y(keysY)), fs[i].lit ? IM_COL32(236, 206, 150, (int)(255 * A)) : grey(hov ? 220 : 140, A), fs[i].what.c_str(), 0.25f, 0);
                if (hov && clicked) {
                    if (fs[i].id == 0) { m.tabStep(1); moveSnd(); }
                    else if (fs[i].id == 1 && diffs) OptionsApply();
                    else if (fs[i].id == 2) { m.resetTab(); okSnd(); }
                    else if (fs[i].id == 3) { UiSnd(&PlayerSounds::optionsBack, &PlayerSounds::uiBack); if (m.back()) { CloseOptions(); return; } }
                }
                x += ws[i] + gap;
            }
        }
        // leaving with changes: the question
        if (m.ask == OptionsMenu::Ask::Leave) {
            dl->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, 150));
            dl->AddRectFilled(ImVec2(X(-380), Y(430)), ImVec2(X(380), Y(650)), IM_COL32(8, 8, 10, 235)); dl->AddRect(ImVec2(X(-380), Y(430)), ImVec2(X(380), Y(650)), grey(80, 1), 0.f, 1.f);
            SpacedText(dl, 26 * s, ImVec2(cx, Y(490)), grey(235, 1), "APPLY THE CHANGES?", 0.3f);
            const char* b[3] = { "APPLY", "DISCARD", "KEEP EDITING" }; float bx[3] = { -230, 0, 230 };
            for (int i = 0; i < 3; i++) {
                float w = SpacedWidth(21 * s, b[i], 0.25f) * 0.5f; bool hov = mouseOk && io.MousePos.x > X(bx[i]) - w - 20 * s && io.MousePos.x < X(bx[i]) + w + 20 * s && io.MousePos.y > Y(570) && io.MousePos.y < Y(610);
                if (hov && moved && m.askSel != i) { m.askSel = i; moveSnd(); }
                bool on = m.askSel == i;
                SpacedText(dl, 21 * s, ImVec2(X(bx[i]), Y(590)), grey(on ? 240 : 130, 1), b[i], 0.25f);
                if (on) { diamond(dl, ImVec2(X(bx[i]) - w - 16 * s, Y(590)), 4 * s, grey(225, 1)); diamond(dl, ImVec2(X(bx[i]) + w + 16 * s, Y(590)), 4 * s, grey(225, 1)); }
                if (hov && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { OptionsAsk(i); return; }
            }
        }
    }
