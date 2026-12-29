// app_system.cpp : part of App (app.h) - the menu's SYSTEM tab (Lorey hasn't drawn it yet: built in the other tabs' look, an engine
// proposal): the journey on the left (who, where, how long, when saved); on the right RESUME, SAVE THE JOURNEY, OPTIONS, QUIT TO THE TITLE (or BACK
// TO THE EDITOR) and, in a built game, QUIT THE GAME. Quitting asks once more and saves first.
#include "app.h"
#include "uikit.h"
#include <ctime>
using namespace uik;

std::vector<App::SysBtn> App::MenuSystemButtons() const {
        std::vector<SysBtn> v = { SysBtn::Resume, SysBtn::Save, SysBtn::Options, SysBtn::Difficulty, SysBtn::Title };
        if (gameOnly) v.push_back(SysBtn::Quit);
        return v;
    }
static std::string localWhen(int64_t at) {
    std::time_t tn = std::time(nullptr); std::tm lt{}, gt{};
#ifdef _WIN32
    localtime_s(&lt, &tn); gmtime_s(&gt, &tn);
#else
    localtime_r(&tn, &lt); gmtime_r(&tn, &gt);
#endif
    int off = (int)((lt.tm_hour * 60 + lt.tm_min) - (gt.tm_hour * 60 + gt.tm_min)); if (lt.tm_yday != gt.tm_yday) off += lt.tm_yday > gt.tm_yday || (lt.tm_yday == 0 && gt.tm_yday > 300) ? 1440 : -1440;
    return savedWhenText(at, (int64_t)tn, off);
}
void App::MenuSystemChoose(int i) {
        std::vector<SysBtn> b = MenuSystemButtons(); if (i < 0 || i >= (int)b.size()) return;
        menuSys = i;
        switch (b[i]) {
        case SysBtn::Resume: UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); CloseGameMenu(); break;
        case SysBtn::Save:
            if (journeySlot < 0) { Toast("A play test from the editor isn't saved: start a journey from the title screen"); UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); return; }
            SaveJourney(nullptr); Toast("Saved in slot " + std::to_string(journeySlot + 1)); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); break;
        case SysBtn::Difficulty: if (journeyHard == kOneLife) { UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); return; } journeyHard = difficultyNext(journeyHard, 1); UpdatePlayRules(); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); break;
        case SysBtn::Options: UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); OpenOptions(); break;
        case SysBtn::Title: case SysBtn::Quit:
            if (menuSysAsk != i) { menuSysAsk = i; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); return; }   // (asked once more)
            menuSysAsk = -1; UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick);
            CloseGameMenu(); SaveJourney(nullptr);
            if (b[i] == SysBtn::Quit) { PostMessageA(hwnd, WM_CLOSE, 0, 0); break; }
            if (!gameOnly) StopPlay(); else if (game.titleScreen) OpenTitle(false); else PostMessageA(hwnd, WM_CLOSE, 0, 0);
            break;
        }
    }
bool App::MenuSystemKey(WPARAM k, bool repeat) {
        int n = (int)MenuSystemButtons().size();
        if (k == VK_UP || k == 'W') { menuSys = (menuSys + n - 1) % n; menuSysAsk = -1; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
        else if (k == VK_DOWN || k == 'S') { menuSys = (menuSys + 1) % n; menuSysAsk = -1; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
        else if ((k == VK_LEFT || k == 'A') && menuSys < n && MenuSystemButtons()[menuSys] == SysBtn::Difficulty && journeyHard != kOneLife) { journeyHard = difficultyNext(journeyHard, -1); UpdatePlayRules(); UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
        else if ((k == VK_RIGHT || k == 'D') && menuSys < n && MenuSystemButtons()[menuSys] == SysBtn::Difficulty) MenuSystemChoose(menuSys);
        else if ((k == VK_RETURN || k == VK_SPACE || k == 'F') && !repeat) MenuSystemChoose(menuSys);
        return true;
    }
void App::MenuSystem(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click) {
        const float s = m.s; std::vector<SysBtn> b = MenuSystemButtons(); menuSys = std::clamp(menuSys, 0, (int)b.size() - 1);
        // ---- the journey
        UiPanel(dl, m.P(72, 148), m.P(632, 1008), s);
        UiPlate(dl, m.P(102, 186), "THE JOURNEY", s);
        UiCrest(dl, m.P(352, 910), 90 * s, col(pal::crest, 0.10f));
        SpacedText(dl, 34 * s, m.P(102, 262), col(pal::textBright), heroName.empty() ? "The keeper" : heroName.c_str(), 0.02f, 0);
        { std::string t = (heroTalentName.empty() ? std::string("Keeper") : heroTalentName); float x = 102; SpacedText(dl, 20 * s, m.P(x, 302), col(pal::textMuted), t.c_str(), 0.02f, 0); x += SpacedWidth(20 * s, t.c_str(), 0.02f) / s + 10;
          dl->AddCircleFilled(m.P(x, 302), 1.8f * s, col(pal::textMuted)); std::string lv = skillWeb.on() ? std::to_string(webProg.count()) + " skills lit" : "Level " + std::to_string(bag.level); SpacedText(dl, 20 * s, m.P(x + 10, 302), col(pal::textMuted), lv.c_str(), 0.02f, 0); }
        float y = 350; dl->AddLine(m.P(102, y), m.P(602, y), col(0xA9A9A9, 0.25f), 1); y += 36;
        auto row = [&](const char* label, const std::string& v) { SpacedText(dl, 20 * s, m.P(102, y), col(pal::textMuted), label, 0.02f, 0); SpacedText(dl, 20 * s, m.P(602, y), col(pal::text), v.c_str(), 0.01f, 1); y += 42; };
        row("Region", RegionName());
        { std::string p = playedText(playedSecs); size_t k = p.rfind(" played"); if (k != std::string::npos) p.erase(k); row("Time played", p); }
        row("Save slot", journeySlot >= 0 ? "Slot " + std::to_string(journeySlot + 1) : std::string("None (a play test)"));
        row("Last saved", journeySlot < 0 ? std::string("Never") : journeySavedAt > 0 ? [&] { std::string w = localWhen(journeySavedAt).substr(std::string("Saved ").size()); if (!w.empty()) w[0] = (char)std::toupper((unsigned char)w[0]); return w; }() : std::string("At the last checkpoint"));
        y += 6; dl->AddLine(m.P(102, y - 20), m.P(602, y - 20), col(0xA9A9A9, 0.25f), 1); y += 16;
        row(skillWeb.on() ? "Lumen" : "Gold", std::to_string(bag.gold));
        { int done = 0, open = 0; for (const QuestState& q : questLog.quests) (q.done ? done : open)++; row("Quests", std::to_string(open) + " open, " + std::to_string(done) + " done"); }
        row("Places found", std::to_string(placesFound.size()));
        row("Spells known", std::to_string(spellsKnown.learned.size()));
        if (!skillWeb.on()) row("Skill points", std::to_string(skillProg.available(skillTrees)));
        // ---- the buttons
        UiPanel(dl, m.P(664, 148), m.P(1848, 1008), s);
        if (optOn) { UiPlate(dl, m.P(1256, 186), "OPTIONS", s, 0.5f); OptionsFrame(ImGui::GetIO().DeltaTime, dl, &m); return; }   // (the options, in place of the buttons)
        UiPlate(dl, m.P(1256, 186), "SYSTEM", s, 0.5f);
        UiCrest(dl, m.P(1256, 304), 110 * s, col(pal::crest, 0.22f));
        static const char* kWhy[] = { "Writes the journey into its slot (it also saves at every checkpoint)", "Sound, display, graphics and controls", "", "Closes the game" };
        for (int i = 0; i < (int)b.size(); i++) {
            float by = 400 + i * 94.f; const float w = 560, h = 64, bx = 1256 - w * 0.5f; bool sel = i == menuSys, over = inRectM(mouse, bx, by, w, h) && menuMouse;
            if (over && i != menuSys) { menuSys = i; menuSysAsk = -1; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
            if (over && click) { click = false; MenuSystemChoose(i); if (!menuOn || optOn) return; }
            dl->AddRectFilled(m.P(bx, by), m.P(bx + w, by + h), col(sel ? 0x262626 : 0x0E0E0E, sel ? 0.8f : 0.55f));
            if (sel) { UiFrame(dl, m.P(bx, by), m.P(bx + w, by + h), s, true); UiGlow(dl, m.P(1256, by + h * 0.5f), 220 * s, pal::glow, 0.05f); }
            else dl->AddRect(m.P(bx, by), m.P(bx + w, by + h), col(0xA9A9A9, 0.22f), 0.f, 0, 1.f * s);
            std::string hard = std::string("DIFFICULTY:  ") + difficulty(journeyHard).name; for (char& c : hard) c = (char)std::toupper((unsigned char)c);
            const char* label = b[i] == SysBtn::Resume ? "RESUME" : b[i] == SysBtn::Difficulty ? hard.c_str() : b[i] == SysBtn::Save ? "SAVE THE JOURNEY" : b[i] == SysBtn::Options ? "OPTIONS" : b[i] == SysBtn::Quit ? "QUIT THE GAME" : !gameOnly ? "BACK TO THE EDITOR" : game.titleScreen ? "QUIT TO THE TITLE" : "QUIT";
            SpacedText(dl, 24 * s, m.P(1256, by + h * 0.5f), col(sel ? pal::pale : 0xBFBFBF), label, 0.14f);
            if (sel) { float tw = SpacedWidth(24 * s, label, 0.14f) / s; UiDiamond(dl, m.P(1256 - tw * 0.5f - 26, by + h * 0.5f), 5 * s, col(pal::pale)); UiDiamond(dl, m.P(1256 + tw * 0.5f + 26, by + h * 0.5f), 5 * s, col(pal::pale)); }
            std::string why = menuSysAsk == i ? std::string(b[i] == SysBtn::Quit ? "Press again to quit: the journey is saved first" : "Press again to leave: the journey is saved first")
                            : b[i] == SysBtn::Resume ? std::string("Back into the game") : b[i] == SysBtn::Title ? std::string(!gameOnly ? "Ends the play test" : "Saves, then back to the title screen") : b[i] == SysBtn::Difficulty ? (journeyHard == kOneLife ? std::string("One life. It cannot be changed.") : [&] { const Difficulty& D = difficulty(journeyHard); char t[160]; snprintf(t, sizeof t, "Damage you take %.0f %%.  Enemies: speed %.0f %%, health %.0f %%, poise %.0f %%", D.damage * 100, D.speed * 100, D.health * 100, D.poise * 100); return std::string(t); }()) : kWhy[(int)b[i]];
            if (b[i] == SysBtn::Save && journeySlot < 0) why = "A play test from the editor isn't saved";
            if (sel || menuSysAsk == i) SpacedText(dl, 18 * s, m.P(1256, by + h + 18), col(menuSysAsk == i ? pal::textBright : pal::textMuted), why.c_str(), 0.01f);
        }
    }
