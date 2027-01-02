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
        ImFont* f = spacedFont ? spacedFont : fontGame ? fontGame : ImGui::GetFont(); float w = 0; int n = 0;
        for (const char* p = s; *p; p = nextChar(p)) { w += f->CalcTextSizeA(size, FLT_MAX, 0, p, nextChar(p)).x; n++; }
        return w + (n > 1 ? (n - 1) * track * size : 0);
    }
void App::SpacedText(ImDrawList* dl, float size, ImVec2 at, ImU32 col, const char* s, float track, float align) {   // align: 0 left, 0.5 middle, 1 right of `at`
        ImFont* f = spacedFont ? spacedFont : fontGame ? fontGame : ImGui::GetFont();
        float x = std::round(at.x - SpacedWidth(size, s, track) * align), y = std::round(at.y - size * 0.5f);
        for (const char* p = s; *p; p = nextChar(p)) { const char* q = nextChar(p); dl->AddText(f, size, ImVec2(x, y), col, p, q); x += f->CalcTextSizeA(size, FLT_MAX, 0, p, q).x + track * size; }
    }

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
void App::UiArrow(ImDrawList* dl, ImVec2 c, int dir, bool on, float s, float alpha) {   // a small iron button with a stepped arrow in it
        const float px = uik::bigPixelOf(s), h = std::round(19.5f * s); IronBox(dl, on ? "slot_on" : "key", ImVec2(c.x - h, c.y - h), ImVec2(c.x + h, c.y + h), s, uik::col(0xFFFFFF, alpha)); const ImU32 q = uik::col(on ? 0xFFFFFF : uik::pal::text, alpha); c.x = std::round(c.x); c.y = std::round(c.y - (on ? 0 : px));
        for (int k = 0; k < 4; k++) { const float x = c.x + dir * (1.5f - k) * px - px * 0.5f; dl->AddRectFilled(ImVec2(x, c.y - (k + 0.5f) * px), ImVec2(x + px, c.y + (k + 0.5f) * px), q); }
    }
void App::OptionsFrame(float dt, ImDrawList* inMenu, const uik::MenuSpace* ms) {   // inMenu: on the game menu's System tab, in its right panel (else the whole screen's)
        if (!optOn) return;
        OptionsRebindPoll();
        OptionsMenu& m = optMenu; ImGuiIO& io = ImGui::GetIO(); ImDrawList* dl = inMenu ? inMenu : ImGui::GetBackgroundDrawList();
        optFade = std::min(1.f, optFade + dt * 6); const float A = optFade;
        const float H = io.DisplaySize.y, W = io.DisplaySize.x; uik::MenuSpace M; if (inMenu) M = *ms; else { M.s = std::min(H / 1080.f, W / 1400.f); M.ox = (W - 1920 * M.s) * 0.5f - 260 * M.s; M.oy = (H - 1080 * M.s) * 0.5f; }   // (alone on the screen: the same panel, in the middle)
        const float s = M.s; using namespace uik; auto X = [&](float x) { return M.P(x, 0).x; }; auto Y = [&](float y) { return M.P(0, y).y; }; const float L = 652, R = 1788, V0 = 1040, V1 = 1640;   // (the rows: labels from L, values V0 to V1, numbers to R)
        // the mech game's menu wears steel and light (app_hangar.cpp): the same page, its pieces drawn by these
        const bool e1 = hg.on && !inMenu; const float big = e1 ? 1.2f : 1.f; struct FontNow { App* a; ~FontNow() { a->spacedFont = nullptr; } } fontNow{ this }; spacedFont = e1 ? hg.font[1] : nullptr; if (e1) { M.ox = (W - 1920 * std::min(W / 1920, H / 1080)) * 0.5f - 532 * M.s; }   // (at the left, the mech beside it)
        auto col = [&](uint32_t c, float a = 1) { if (e1) c = c == pal::textBright || c == 0xFFFFFF ? 0xF1F8F4 : c == pal::text ? 0xA9B6AF : c == pal::textMuted ? 0x7F8B85 : c == 0xECCE96 ? 0xE3B063 : c == 0xF4EFE2 ? 0x050706 : c == 0x6A6F7A ? 0xA9B6AF : c; return uik::col(c, a); };
        auto SpacedText = [&](ImDrawList* d, float size, ImVec2 at, ImU32 c, const char* t, float track, float align = 0.5f) { App::SpacedText(d, size * big, at, c, t, track, align); }; auto SpacedWidth = [&](float size, const char* t, float track) { return App::SpacedWidth(size * big, t, track); };
        auto UiWrap = [&](const std::string& t, float size, float w) { return App::UiWrap(t, size * big, w); };
        auto UiButton = [&](ImDrawList* d, ImVec2 a, ImVec2 b, bool on, const char* label, float size, float k, float alpha = 1, uint32_t rgb1 = 0) { if (e1) HgOptField(d, a, b, rgb1 && std::string(label).rfind("Apply", 0) == 0 ? (on ? 4 : 0) : on ? 2 : 0, label, size, k, alpha); else if (rgb1) App::UiButton(d, a, b, on, label, size, k, alpha, rgb1); else App::UiButton(d, a, b, on, label, size, k, alpha); };
        auto IronBox = [&](ImDrawList* d, const char* name, ImVec2 a, ImVec2 b, float k, ImU32 tint) { if (e1) HgOptField(d, a, b, std::string(name) == "slot_on" ? 1 : 0, "", 0, k, ((tint >> 24) & 255) / 255.f); else App::IronBox(d, name, a, b, k, tint); };
        auto UiArrow = [&](ImDrawList* d, ImVec2 c, int dir, bool on, float k, float alpha) { if (!e1) { App::UiArrow(d, c, dir, on, k, alpha); return; } const ImU32 q = col(on ? 0xFFFFFF : 0x7F8B85, alpha); d->AddLine(ImVec2(c.x + dir * 5 * k, c.y), ImVec2(c.x - dir * 4 * k, c.y - 9 * k), q, 2 * k); d->AddLine(ImVec2(c.x + dir * 5 * k, c.y), ImVec2(c.x - dir * 4 * k, c.y + 9 * k), q, 2 * k); };
        auto UiSlider = [&](ImDrawList* d, ImVec2 a, ImVec2 b, float v, float k, bool on, float alpha) { if (!e1) { App::UiSlider(d, a, b, v, k, on, alpha); return; } const float y = std::round((a.y + b.y) * 0.5f), t = std::max(1.f, std::round(2 * k)); d->AddRectFilled(ImVec2(a.x, y), ImVec2(b.x, y + 1), col(0xCDE2D7, 0.2f * alpha)); d->AddRectFilled(ImVec2(a.x, y - t * 0.5f), ImVec2(a.x + (b.x - a.x) * v, y + t), col(on ? 0xF1F8F4 : 0xA9B6AF, alpha)); };
        auto UiRule = [&](ImDrawList* d, ImVec2 a, float w, float k, float alpha) { if (e1) d->AddRectFilled(a, ImVec2(a.x + w, a.y + 1), col(0xCDE2D7, 0.2f * alpha)); else App::UiRule(d, a, w, k, alpha); };
        auto UiCaps = [&](ImDrawList* d, float size, ImVec2 at, ImU32 c, const char* t, float align = 0.5f) -> float { if (!e1) return App::UiCaps(d, size, at, c, t, align); App::SpacedText(d, size * big, at, c, t, 0, align); return App::SpacedWidth(size * big, t, 0); };
        auto UiPanel = [&](ImDrawList* d, ImVec2 a, ImVec2 b, float k, bool sel = false, float alpha = 1) { if (e1) HgOptField(d, a, b, 3, "", 0, k, alpha); else App::UiPanel(d, a, b, k, sel, alpha); };
        auto UiKeyHints = [&](ImDrawList* d, ImVec2 at, const std::vector<std::pair<std::string, std::string>>& ks, float k, float align, float alpha) { return e1 ? HgOptHint(d, at, ks[0].first, ks[0].second, k, alpha) : App::UiKeyHints(d, at, ks, k, align, alpha); };
        if (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) padLast = false;   // (the mouse used: the keys are shown again)
        bool mouseOk = !io.WantCaptureMouse && m.rebinding < 0 && m.rebindingPad < 0, clicked = mouseOk && ImGui::IsMouseClicked(ImGuiMouseButton_Left), moved = io.MouseDelta.x != 0 || io.MouseDelta.y != 0;
        auto over = [&](float x0, float y0, float x1, float y1) { return mouseOk && io.MousePos.x >= x0 && io.MousePos.x < x1 && io.MousePos.y >= y0 && io.MousePos.y < y1; };
        auto moveSnd = [&] { UiSnd(&PlayerSounds::optionsMove, &PlayerSounds::uiHover); };
        auto okSnd = [&] { UiSnd(&PlayerSounds::optionsConfirm, &PlayerSounds::uiClick); };
        if (e1) { HgOptBack(dl, A); HgOptField(dl, M.P(592, 162), M.P(1848, 1000), 3, "", 0, s, A); } else if (!inMenu) { if (!titleWorldOn) UiWall(dl, 0, 0, W, H, true, A); UiPanel(dl, M.P(592, 162), M.P(1848, 1008), s, false, A); UiPlateBig(dl, M.P(1040, 60), M.P(1400, 126), "Options", 42 * s, s, A); }
        for (int t = 0; t < OPT_TABS; t++) {   // the tabs
            const float w = (R - L - 18.f * (OPT_TABS - 1)) / OPT_TABS, x = L + t * (w + 18); const bool on = t == m.tab, hov = over(X(x), Y(204), X(x + w), Y(264)) && m.ask == OptionsMenu::Ask::None; std::string nm = optTabName(t); for (size_t q = 1; q < nm.size(); q++) nm[q] = (char)std::tolower((unsigned char)nm[q]);
            UiButton(dl, M.P(x, 204), M.P(x + w, 264), on, nm.c_str(), 26 * s, s, A, on ? pal::textBright : hov ? pal::text : pal::textMuted); if (hov && clicked && !on) { m.setTab(t); optTip.clear(); moveSnd(); }
        }
        // the list: a window of rows; the wheel scrolls it freely, the keys take it along
        const float top = 288.f, rowH = 48; const int shown = 11;
        int n = (int)m.rows.size();
        const float wheel = mouseOk && m.ask == OptionsMenu::Ask::None ? io.MouseWheel : 0; const int firstWas = (int)m.scroll;
        m.scrollStep(wheel, shown);
        int first = (int)m.scroll; if (wheel != 0 && first != firstWas) moved = true;   // (scrolled under the resting pointer: what is under it now is picked)
        const OptionDef* pickedDef = m.picked();
        for (int r = first; r < std::min(n, first + shown); r++) {
            const OptRow& row = m.rows[r]; float y = Y(top + (r - first) * rowH + rowH * 0.5f);
            if (row.kind == OptRow::Heading || row.kind == OptRow::SubHeading) {
                const bool big = row.kind == OptRow::Heading; std::string t = row.text; bool up = false; for (char& c : t) { if (c >= 'A' && c <= 'Z') { if (up) c = (char)(c + 32); up = true; } else up = up && c != '.'; }   // (SOUND: Sound)
                const float w = UiCaps(dl, (big ? 26 : 22) * s, ImVec2(X(L), y + 3 * s), col(big ? pal::textBright : pal::textMuted, A), t.c_str(), 0); if (big) UiRule(dl, ImVec2(X(L) + w + 18 * s, y + 3 * s), X(R) - X(L) - w - 18 * s, s, A); continue;
            }
            const OptionDef& d = optionDefs()[row.def]; bool on = r == m.row;
            bool rowHover = over(X(L - 24), y - rowH * 0.5f * s, X(R + 24), y + rowH * 0.5f * s) && m.ask == OptionsMenu::Ask::None;
            if (rowHover && moved && !on) { m.pickRow(r); optTip.clear(); moveSnd(); on = true; }
            if (on) { dl->AddRectFilled(ImVec2(X(L - 24), y - 23 * s), ImVec2(X(R + 24), y + 23 * s), col(0xF4EFE2, 0.08f * A)); dl->AddRectFilled(ImVec2(X(L - 24), y - 23 * s), ImVec2(X(L - 24) + bigPixelOf(s) * 2, y + 23 * s), col(pal::textBright, A)); }
            { const float lw = SpacedWidth(26 * s, d.label.c_str(), 0), room = (V0 - L - 18) * s; SpacedText(dl, 26 * s * std::min(1.f, room / std::max(1.f, lw)), ImVec2(X(L), y), col(on ? 0xFFFFFF : pal::text, A), d.label.c_str(), 0, 0); }
            bool changed = d.type == OptType::Key ? (m.pending.keys.key[d.act][0] != m.applied.keys.key[d.act][0] || m.pending.keys.key[d.act][1] != m.applied.keys.key[d.act][1])
                                                  : d.type != OptType::Preset && std::fabs(optionGet(m.pending, d) - optionGet(m.applied, d)) > 1e-4f;
            const ImU32 vc = changed ? col(0xECCE96, A) : col(on ? pal::textBright : pal::text, A);   // (changed, not applied yet: warm)
            if (d.type == OptType::Key) {   // its two keys
                for (int sl = 0; sl < 2; sl++) {
                    float sx = X(sl ? 1500 : 1180); int vk = m.pending.keys.key[d.act][sl];
                    bool capt = on && m.rebinding == d.act && m.keySlot == sl;
                    std::string lab = capt ? ((int)(ImGui::GetTime() * 2) % 2 ? "Press a key" : "") : vk ? KeyLabel(vk) : "-";
                    IronBox(dl, on && m.keySlot == sl ? "slot_on" : vk || capt ? "slot_full" : "slot", ImVec2(sx - 130 * s, y - 21 * s), ImVec2(sx + 130 * s, y + 21 * s), s, col(0xFFFFFF, A)); SpacedText(dl, 23 * s, ImVec2(sx, y - 1 * s), capt ? col(0xFFFFFF, A) : vc, lab.c_str(), 0);
                    bool hov = over(sx - 130 * s, y - 22 * s, sx + 130 * s, y + 22 * s);
                    if (hov && clicked) { m.pickRow(r); m.keySlot = sl; m.startRebind(); for (int vk2 = 1; vk2 < 256; vk2++) capSnap[vk2] = Down(vk2); okSnd(); }
                    if (hov && mouseOk && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { m.pickRow(r); m.keySlot = sl; m.rebinding = d.act; m.rebindTo(0); okSnd(); }
                }
                continue;
            }
            if (d.type == OptType::Pad) {   // a controller button: named as on the controller in use
                int b = m.pending.pad.of((Act)d.act); bool capt = on && m.rebindingPad == d.act;
                std::string lab = capt ? ((int)(ImGui::GetTime() * 2) % 2 ? "Press a button" : "") : b >= 0 ? padButtonLabel((PadButton)b, pad.connected ? pad.kind : PadKind::Xbox) : "-";
                IronBox(dl, on ? "slot_on" : b >= 0 || capt ? "slot_full" : "slot", ImVec2(X(1190), y - 21 * s), ImVec2(X(1490), y + 21 * s), s, col(0xFFFFFF, A)); SpacedText(dl, 23 * s, ImVec2(X(1340), y - 1 * s), capt ? col(0xFFFFFF, A) : vc, lab.c_str(), 0);
                bool hov = over(X(1190), y - 22 * s, X(1490), y + 22 * s);
                if (hov && clicked) { m.pickRow(r); m.startPadRebind(); okSnd(); }
                if (hov && mouseOk && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { m.pickRow(r); m.rebindingPad = d.act; m.rebindPadTo(-1); okSnd(); }
                continue;
            }
            // the arrows, and the value between them (a slider: its rail and grip, the number behind it)
            const std::string val = optionText(m.pending, d);
            if (d.type == OptType::Slider) {
                const float v = optionGet(m.pending, d), f = d.hi > d.lo ? (v - d.lo) / (d.hi - d.lo) : 0; const float bx0 = X(V0) + 9 * s, bx1 = X(V1) - 9 * s;
                UiSlider(dl, ImVec2(X(V0), y - 10.5f * s), ImVec2(X(V1), y + 10.5f * s), f, s, on, A); SpacedText(dl, 27 * s, ImVec2(X(R), y), vc, val.c_str(), 0, 1);
                if (over(X(V0) - 15 * s, y - 21 * s, X(V1) + 15 * s, y + 21 * s) && ImGui::IsMouseDown(ImGuiMouseButton_Left) && mouseOk) {   // (clicked or dragged along the rail)
                    m.pickRow(r); float nv = d.lo + std::clamp((io.MousePos.x - bx0) / (bx1 - bx0), 0.f, 1.f) * (d.hi - d.lo); nv = std::round((nv - d.lo) / d.step) * d.step + d.lo;
                    if (std::fabs(nv - v) > 1e-5f) { optionSet(m.pending, d, nv); m.refresh(); if (clicked) okSnd(); }
                }
            } else {
                const float lx = X(V0 + 20), rx = X(V1 - 20); const bool hl = over(lx - 22 * s, y - 22 * s, lx + 22 * s, y + 22 * s), hr = over(rx - 22 * s, y - 22 * s, rx + 22 * s, y + 22 * s);
                UiArrow(dl, ImVec2(lx, y), -1, on && hl, s, A); UiArrow(dl, ImVec2(rx, y), 1, on && hr, s, A); if (hl && clicked) { m.pickRow(r); m.change(-1); okSnd(); } if (hr && clicked) { m.pickRow(r); m.change(1); okSnd(); }
                const float vw = SpacedWidth(26 * s, val.c_str(), 0), room = rx - lx - 60 * s; SpacedText(dl, 26 * s * std::min(1.f, room / std::max(1.f, vw)), ImVec2((lx + rx) * 0.5f, y), vc, val.c_str(), 0);
            }
        }
        if (n > shown) {   // the scroll bar
            const float y0 = Y(top), y1 = Y(top + shown * rowH), a = y0 + (y1 - y0) * first / n, b = y0 + (y1 - y0) * std::min(n, first + shown) / n, x = std::round(X(1818)), px = bigPixelOf(s);
            dl->AddRectFilled(ImVec2(x, y0), ImVec2(x + 2 * px, y1), col(0x0C0C0E, A)); dl->AddRectFilled(ImVec2(x, a), ImVec2(x + 2 * px, b), col(0x6A6F7A, A));
        }
        // the tip (or what the last key set did)
        {
            std::string tip = !optTip.empty() ? optTip : pickedDef ? pickedDef->tip : "";
            if (pickedDef && pickedDef->type == OptType::Key && tip.empty()) tip = "Enter or click: set a key (then press it). Backspace or right click: no key.";
            if (pickedDef && pickedDef->type == OptType::Pad && optTip.empty()) tip = std::string(pad.connected ? pad.name + ": " : "No controller connected. ") + "Yes or click: set a button (then press it). Backspace or right click: none. Moving is the left stick, the camera the right one, Start pauses.";
            UiRule(dl, M.P(L, 831), (R - L) * s, s, A); float ty = 866, size = 23; std::vector<std::string> ls; for (; size > 15; size -= 1) { ls = UiWrap(tip, size * s, (1500 - L) * s); if ((float)ls.size() * size * 1.25f <= 118) break; }
            for (const std::string& l : ls) { SpacedText(dl, size * s, M.P(L, ty), col(pal::textMuted, A), l.c_str(), 0, 0); ty += size * 1.25f; }
        }
        // Apply, and the keys at the bottom (each can be clicked)
        {
            const int diffs = menuDifferences(m.pending, m.applied); char ap[48]; std::snprintf(ap, sizeof ap, diffs ? "Apply (%d)" : "Apply", diffs); const bool ask = m.ask != OptionsMenu::Ask::None;
            const bool hov = over(X(1540), Y(906), X(R), Y(966)) && !ask; UiButton(dl, M.P(1540, 906), M.P(R, 966), diffs > 0, ap, 26 * s, s, A, diffs ? (hov ? 0xFFFFFF : 0xECCE96) : pal::textMuted); if (hov && clicked && diffs) OptionsApply();
            std::vector<std::pair<std::string, std::string>> fs = { { "Q / E", "Tabs" }, { "A / D", "Change" }, { "Enter", "Apply" }, { "R", "Reset this page" }, { "Esc", "Back" } };
            if (padLast && pad.connected) {   // (the controller used last: its buttons)
                fs[0].first = padButtonLabel(PadButton::LeftShoulder, pad.kind) + " / " + padButtonLabel(PadButton::RightShoulder, pad.kind); fs[1].first = "D-pad"; fs[2].first = padButtonLabel(padConfirm(pad.kind, settings.padConfirm), pad.kind); fs[3].first = padButtonLabel(PadButton::North, pad.kind); fs[4].first = padButtonLabel(padCancel(pad.kind, settings.padConfirm), pad.kind);
            }
            float x = inMenu ? X(72) : e1 ? X(L) : X(592); const float ky = Y(1045);
            for (int i = 0; i < (int)fs.size(); i++) {
                const float w = UiKeyHints(dl, ImVec2(x, ky), { fs[i] }, s, 0, A); const bool h2 = over(x, ky - 21 * s, x + w, ky + 21 * s) && !ask;
                if (h2 && clicked) {
                    if (i == 0) { m.tabStep(1); moveSnd(); } else if (i == 2 && diffs) OptionsApply(); else if (i == 3) { m.resetTab(); okSnd(); }
                    else if (i == 4) { UiSnd(&PlayerSounds::optionsBack, &PlayerSounds::uiBack); if (m.back()) { CloseOptions(); return; } }
                }
                x += w + 36 * s;
            }
        }
        // leaving with changes: the question
        if (m.ask == OptionsMenu::Ask::Leave) {
            dl->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, 150)); const float cx = 1220;
            UiPanel(dl, M.P(cx - 440, 414), M.P(cx + 440, 666), s); UiCaps(dl, 38 * s, M.P(cx, 492), col(pal::textBright), "Apply the changes?");
            const char* b[3] = { "Apply", "Discard", "Keep editing" };
            for (int i = 0; i < 3; i++) {
                const float x = cx - 390 + i * 264.f; const bool hov = mouseOk && io.MousePos.x >= X(x) && io.MousePos.x < X(x + 252) && io.MousePos.y >= Y(555) && io.MousePos.y < Y(618);
                if (hov && moved && m.askSel != i) { m.askSel = i; moveSnd(); }
                UiButton(dl, M.P(x, 555), M.P(x + 252, 618), m.askSel == i, b[i], 28 * s, s);
                if (hov && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { OptionsAsk(i); return; }
            }
        }
    }
