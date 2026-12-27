// app_difficulty.cpp : part of App (app.h) - New Game's last screen (Lorey's "How dark shall it be?", 2026-12-23): six levels, what each
// changes, and on the right an enemy of the project in a pose for each. The last level has no words and no enemy, only two eyes in the
// dark, and asks twice. Also what one life means: dying ends the journey.
#include "app.h"
#include "uikit.h"
using namespace uik;

void flowKeys(App* app, ImDrawList* dl, const MenuSpace& m, std::initializer_list<std::pair<const char*, const char*>> keys, float y, float a);   // (app_titleflow.cpp)

// ---------------------------------------------------------------- one life
void App::JourneyFell() {   // he died: on the last level the journey is over - at once in its save, so nothing brings it back
        if (journeyHard != kOneLife || journeySlot < 0 || projectDir.empty() || journeyFell) return;
        SaveGame g; const std::string path = saveSlotPath(SavesHome(), journeySlot); if (!readSave(path, g)) return;
        g.fallen = true; g.fell = play.cause; g.played = playedSecs; g.level = bag.level; writeSave(path, g); journeyFell = true; journeySlot = -1;   // (never written over)
    }
void App::JourneyOver() {   // (after the death screen) back to the title
        journeyFell = false; if (menuOn) CloseGameMenu();
        if (!gameOnly) StopPlay(); else if (game.titleScreen) OpenTitle(false); else PostMessageA(hwnd, WM_CLOSE, 0, 0);
    }

// ---------------------------------------------------------------- the enemy on the right
const EnemyDef* App::DifficultyFoe() const {   // the first of the project's enemies with a model that can stand there
        for (const EnemyDef& e : enemyBook.list) { auto it = meshModels.find(e.model); if (it != meshModels.end() && !it->second.raw.empty() && it->second.findClip(e.prefix + "idle") >= 0) return &e; } return nullptr;
    }
bool App::RenderMenuFoe(float w, float h, float dt) {
        const EnemyDef* d = DifficultyFoe(); if (!d) return false; const MeshModel& m = meshModels[d->model];
        // one pose a level (Lorey's frames); he moves over into it
        struct Pose { const char* clip; float frame; }; static const Pose P[5] = { { "idle_skull", 27 }, { "idle", 10 }, { "guard", 0 }, { "thrust_strike", 99 }, { "slam_windup", 99 } }; const int lv = std::clamp(flowHard, 0, 4);
        if (foeFor != lv || foePose.empty()) {
            int c = m.findClip(d->prefix + P[lv].clip); if (c < 0) c = m.findClip(d->prefix + (lv < 2 ? "idle" : "guard")); if (c < 0) c = m.findClip(d->prefix + "idle");
            if (!foePose.empty() && foePose.size() == m.parts.size() * 9) { std::vector<double> now = foePose; if (foeFade > 0 && foeFrom.size() == now.size()) for (size_t i = 0; i < m.parts.size(); i++) partMix(&now[i * 9], &foeFrom[i * 9], foeFade * foeFade * (3 - 2 * foeFade), m.parts[i].order); foeFrom = now; foeFade = 1; } else foeFade = 0;
            foePose = m.pose(c, std::min(P[lv].frame / 24, m.clips[c].length)); foeFor = lv;
        }
        std::vector<double> pose = foePose; if (foeFade > 0 && foeFrom.size() == pose.size()) { for (size_t i = 0; i < m.parts.size(); i++) partMix(&pose[i * 9], &foeFrom[i * 9], foeFade * foeFade * (3 - 2 * foeFade), m.parts[i].order); foeFade = std::max(0.0, foeFade - dt / 0.35); }
        const double k = HeroBodyScale() * d->size, tall = m.sy * k; WorldObject at; at.model = d->model; at.kind = ObjKind::Prop; at.scale = k; at.yaw = 180 + 26;   // (turned a little toward the words)
        UploadMeshVerts(menuHeroGpu, m, m.posedFrom(pose)); menuHeroGpu.mesh = true; menuHeroGpu.tex = GpuModel(d->model).tex;
        std::vector<std::pair<WorldObject, const ModelGpu*>> what{ { at, &menuHeroGpu } };
        for (const WeaponDef& wd : game.weapons) if (wd.name == d->weapon && !d->weapon.empty()) { auto wm = meshModels.find(wd.model); WorldObject o; if (wm != meshModels.end()) { GpuModel(wd.model); if (placeWeapon(m, pose, at, wd.hand, wm->second, wd.grip, o)) what.push_back({ o, nullptr }); } }
        const float none4[4] = { 0, 0, 0, 0 }; ctx->ClearRenderTargetView(menuHeroRTV.Get(), none4); ctx->ClearDepthStencilView(menuHeroDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        DrawHeroPicture(menuHeroRTV.Get(), menuHeroDSV.Get(), 0, w, h, heroPictureCamera(tall, 0.62), what); return true;
    }

// ---------------------------------------------------------------- the screen
void App::DifficultyBegin() {
        if (flowHard == kOneLife && flowAsk < 2) { flowAsk++; flowAskYes = 0; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); return; }
        UiSnd(&PlayerSounds::titleConfirm, &PlayerSounds::uiClick); if (flowHard == kOneLife) { flowAsk = 3; flowAskT = 0; } else FlowBurn(true, -1);
    }
bool App::DifficultyKey(WPARAM k, bool repeat) {
        auto move = [&]() { UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); }; auto back = [&]() { UiSnd(&PlayerSounds::titleBack, &PlayerSounds::uiBack); };
        if (flowAsk == 3) return true;
        if (flowAsk > 0) {
            if (k == VK_ESCAPE && !repeat) { flowAsk = 0; back(); }
            else if (k == VK_LEFT || k == VK_RIGHT || k == 'A' || k == 'D') { flowAskYes = !flowAskYes; move(); }
            else if ((k == VK_RETURN || k == VK_SPACE) && !repeat) { if (flowAskYes) DifficultyBegin(); else { flowAsk = 0; back(); } }
            return true;
        }
        if (k == VK_UP || k == 'W') { if (flowHard > 0) { flowHard--; move(); } }
        else if (k == VK_DOWN || k == 'S') { if (flowHard < kDifficulties - 1) { flowHard++; move(); } }
        else if ((k == VK_RETURN || k == VK_SPACE) && !repeat) DifficultyBegin();
        else if (k == VK_ESCAPE && !repeat) { back(); FlowOpen(TitleStep::Creator); flowRow = 1; }
        return true;
    }
void App::DifficultyDraw(ImDrawList* dl, const MenuSpace& m, float dt, float a, ImVec2 mouse, bool click) {
        const float s = m.s; const ImVec2 scr = ImGui::GetIO().DisplaySize; const bool last = flowHard == kOneLife; const Difficulty& D = difficulty(flowHard);
        auto ease = [&](float& v, float to, float secs) { v += (to - v) * (1 - std::exp(-dt * 4 / secs)); };
        ease(hardFade, last ? 1.f : 0.f, 0.35f); const float lv[4] = { D.damage, D.speed, D.health, D.poise }; for (int i = 0; i < 4; i++) ease(hardBars[i], lv[i], 0.25f);
        const bool ask = flowAsk > 0; ease(eyeX, ask ? 834.f : 1249.f, 0.9f); ease(eyeY, flowAsk >= 2 ? 290.f : ask ? 350.f : 440.f, 0.9f); ease(eyeS, flowAsk == 3 ? 2.6f : flowAsk == 2 ? 2.1f : flowAsk == 1 ? 1.35f : 0.8f, 0.9f);
        dl->AddRectFilled(ImVec2(0, 0), scr, col(0x060607, 0.62f * a));
        UiGlow(dl, m.P(1375, 497), 540 * s, 0x96969C, 0.26f * a * (1 - hardFade));
        if (!last || hardFade < 0.99f) if (DifficultyFoe()) {   // him, as this level has him
            if (!last) { menuFoeOn = true; menuHeroWant = ImVec2(1090 * s, 1080 * s); }
            if (menuHeroSRV && foeFor >= 0) dl->AddImage((ImTextureID)(intptr_t)menuHeroSRV.Get(), m.P(830, 0), m.P(1920, 1080), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(215, 215, 220, (int)(255 * a * (1 - hardFade))));
        }
        if (hardFade > 0.01f) for (int i = 8; i > 0; i--) dl->AddEllipseFilled(m.P(1375, 497), ImVec2(620 * s * i / 8, 640 * s * i / 8), IM_COL32(0, 0, 0, (int)(110 * a * hardFade)));   // (only the dark)
        SpacedText(dl, 16 * s, m.P(110, 54), col(pal::textMuted, a), "A NEW JOURNEY  -  DIFFICULTY", 0.34f, 0); SpacedText(dl, 44 * s, m.P(110, 102), col(pal::textBright, a), "HOW DARK SHALL IT BE?", 0.12f, 0);
        UiPanel(dl, m.P(110, 160), m.P(810, 874), s); const float L = 152, W = 616;
        for (int i = 0; i < kDifficulties; i++) {
            const float y = 194 + i * 66.f + (i == kOneLife ? 18 : 0); const bool on = i == flowHard, over = !padLast && !ask && inRectM(mouse, L, y, W, 58);
            dl->AddRectFilled(m.P(L, y), m.P(L + W, y + 58), on ? col(0xA9A9A9, 0.20f * a) : col(0x000000, 0.30f * a)); dl->AddRect(m.P(L, y), m.P(L + W, y + 58), on ? col(pal::textBright, a) : col(0xA9A9A9, (over ? 0.6f : 0.22f) * a), 0.f, 0, on ? 1.5f : 1.f);
            if (on) UiDiamond(dl, m.P(L + 29, y + 29), 6 * s, col(pal::textBright, a)); SpacedText(dl, 26 * s, m.P(L + 52, y + 29), col(on ? 0xFFFFFF : 0xA9A9A9, a), difficulty(i).name, 0.05f, 0);
            if (over && click && flowHard != i) { flowHard = i; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); }
        }
        { const float w = SpacedWidth(24 * s, D.about, 0.02f) / s; SpacedText(dl, 24 * s * std::min(1.f, W / std::max(1.f, w)), m.P(L, 640), col(0xCFCFCF, a), D.about, 0.02f, 0); }
        static const char* kBar[4] = { "Damage you take", "Speed of enemies", "Health of enemies", "Poise of enemies" }; const float most = 3.5f;
        for (int i = 0; i < 4; i++) {   // (the mark: 100 %)
            const float y = 690 + i * 38.f, x0 = L + 228, x1 = L + W - 102; SpacedText(dl, 23 * s, m.P(L, y), col(pal::metalHi, a), kBar[i], 0.02f, 0);
            dl->AddRectFilled(m.P(x0, y - 3), m.P(x1, y + 3), col(0xA9A9A9, 0.18f * a)); dl->AddRectFilled(m.P(x0, y - 3), m.P(x0 + (x1 - x0) * std::min(1.f, hardBars[i] / most), y + 3), col(pal::text, a)); dl->AddLine(m.P(x0 + (x1 - x0) / most, y - 8), m.P(x0 + (x1 - x0) / most, y + 8), col(0x8A8A8A, a), 1);
            char t[16]; snprintf(t, sizeof t, "%d %%", (int)std::lround(lv[i] * 100)); SpacedText(dl, 26 * s, m.P(L + W, y), col(0xFFFFFF, a), t, 0.01f, 1);
        }
        SpacedText(dl, 21 * s, m.P(L, 846), col(last ? 0xFFFFFF : 0xA0A0A0, a), last ? "One life. It cannot be changed later." : "You can change this at any time.", 0.02f, 0);
        auto button = [&](float x, float y, float w, float h, const char* t, bool main) {
            const bool over = !padLast && inRectM(mouse, x, y, w, h); dl->AddRectFilled(m.P(x, y), m.P(x + w, y + h), main || over ? col(0xA9A9A9, (over ? 0.26f : 0.16f) * a) : col(0x000000, 0.6f * a));
            dl->AddRect(m.P(x, y), m.P(x + w, y + h), main ? col(pal::textBright, a) : col(0xA9A9A9, (over ? 0.8f : 0.4f) * a), 0.f, 0, 1.f); SpacedText(dl, 19 * s, m.P(x + w * 0.5f, y + h * 0.5f), col(main || over ? 0xFFFFFF : pal::metalHi, a), t, 0.14f); return over && click; };
        const bool goBack = button(110, 922, 340, 58, "BACK", false) && !ask, go = button(470, 922, 340, 58, "BEGIN", true) && !ask;
        if (flowNewSlot >= 0 && flowNewSlot < kSaveSlots && flowSaves[flowNewSlot].used) { const std::string n = "No free slot: this journey takes the place of " + flowSaves[flowNewSlot].hero + "'s."; SpacedText(dl, 18 * s, m.P(460, 1002), col(pal::worse, a), n.c_str(), 0.02f); }
        flowKeys(this, dl, m, { { "W / S", "Choose" }, { "ENTER", "Begin" }, { "ESC", "Back" } }, 1040, a);
        // the last one: asked twice, everything else black, the eyes coming closer
        flowAskT = ask ? std::min(1.f, flowAskT + dt / (flowAsk == 3 ? 1.4f : 0.6f)) : std::max(0.f, flowAskT - dt / 0.6f);
        if (flowAsk != 3 && flowAskT > 0) dl->AddRectFilled(ImVec2(0, 0), scr, IM_COL32(0, 0, 0, (int)(255 * flowAskT))); else if (flowAsk == 3) dl->AddRectFilled(ImVec2(0, 0), scr, IM_COL32(0, 0, 0, 255));
        if (hardFade > 0.01f) {
            const float cx = eyeX + 126, cy = eyeY + 38, e = hardFade * a; UiGlow(dl, m.P(cx, cy), 300 * eyeS * s, 0x7209FB, 0.34f * e);
            for (int i = 0; i < 2; i++) { const float x = cx + (i ? 50 : -126) * eyeS, y = cy - 38 * eyeS, w = 76 * eyeS; UiGlow(dl, m.P(x + w * 0.5f, y + w * 0.5f), w * 1.1f * s, 0x7209FB, 0.6f * e); dl->AddRectFilled(m.P(x, y), m.P(x + w, y + w), col(0x7209FB, e)); dl->AddRectFilled(m.P(x + w * 0.5f, y), m.P(x + w, y + w * 0.5f), col(0xA56CFF, e)); }
        }
        if (flowAsk == 1 || flowAsk == 2) {
            const float q = flowAsk == 1 ? flowAskT : 1; SpacedText(dl, 48 * s, m.P(960, 592), col(0xFFFFFF, q), flowAsk == 1 ? "Are you sure?" : "...Are you really sure?", 0.08f);
            SpacedText(dl, 28 * s, m.P(960, 672), col(0xCFCFCF, q), "If you die, this journey is over for good.", 0.02f); SpacedText(dl, 28 * s, m.P(960, 712), col(0xCFCFCF, q), "You cannot change this later.", 0.02f);
            if (button(690, 778, 260, 58, "NO", flowAskYes == 0)) { flowAsk = 0; UiSnd(&PlayerSounds::titleBack, &PlayerSounds::uiBack); } else if (button(970, 778, 260, 58, "YES", flowAskYes == 1)) DifficultyBegin();
        }
        if (flowAsk == 3) { dl->AddRectFilled(ImVec2(0, 0), scr, IM_COL32(0, 0, 0, (int)(255 * flowAskT))); if (flowAskT >= 1 && !flowLeaving) FlowBurn(true, -1); }
        if (goBack) { UiSnd(&PlayerSounds::titleBack, &PlayerSounds::uiBack); FlowOpen(TitleStep::Creator); flowRow = 1; } else if (go) DifficultyBegin();
    }
