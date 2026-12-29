// app_system.cpp : part of App (app.h) - the menu's System tab in stone and iron: Resume, Save, Options, the difficulty, Report a problem,
// Quit to title (or Back to the editor) and, in a built game, Quit the game on the left; on the right the journey (who, where, how long,
// when saved), or the options while they are open. Quitting asks once more and saves first.
#include "app.h"
#include "uikit.h"
#include <ctime>
using namespace uik;

std::vector<App::SysBtn> App::MenuSystemButtons() const {
        std::vector<SysBtn> v = { SysBtn::Resume, SysBtn::Save, SysBtn::Options, SysBtn::Difficulty, SysBtn::Report, SysBtn::Title };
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
void App::MenuSysReport() {   // the log, with where he is, in a folder of its own beside the logs, opened to send along
        char at[300]; snprintf(at, sizeof at, "PROBLEM REPORTED: in %s at %.1f %.1f %.1f, looking %.2f %.2f, %.0f played seconds, health %.0f", CurrentWorld().c_str(), player.feet.x, player.feet.y, player.feet.z, player.yaw, player.pitch, playedSecs, play.health); LogI(at); logFlush();
        std::time_t tn = std::time(nullptr); std::tm lt{}; localtime_s(&lt, &tn); char nm[64]; std::strftime(nm, sizeof nm, "report_%Y-%m-%d_%H-%M-%S", &lt);
        std::error_code ec; const fs::path from = fs::u8path(logPath()), to = from.parent_path() / nm; fs::create_directories(to, ec); if (!ec) fs::copy_file(from, to / "latest.log", fs::copy_options::overwrite_existing, ec);
        if (ec) { Toast("Couldn't write the report"); return; } Toast("The report is in " + to.u8string()); if (shotDir.empty()) ShellExecuteW(nullptr, L"open", to.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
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
        case SysBtn::Report: UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); MenuSysReport(); break;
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
        // ---- the buttons
        UiPanel(dl, m.P(72, 162), m.P(552, 1008), s); UiTitle(dl, m.P(108, 147), "System", s);
        const float step = b.size() > 6 ? 87.f : 96.f;
        for (int i = 0; i < (int)b.size(); i++) {
            const float by = 240 + i * step; const bool here = b[i] == SysBtn::Options && optOn, over = !optOn && inRectM(mouse, 126, by, 372, 72) && menuMouse, sel = optOn ? here : i == menuSys;
            if (over && i != menuSys) { menuSys = i; menuSysAsk = -1; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
            if (over && click) { click = false; MenuSystemChoose(i); if (!menuOn || optOn) return; }
            const std::string hard = std::string("Difficulty: ") + difficulty(journeyHard).name;
            const char* label = menuSysAsk == i ? "Again to leave" : b[i] == SysBtn::Resume ? "Resume" : b[i] == SysBtn::Difficulty ? hard.c_str() : b[i] == SysBtn::Save ? "Save the journey" : b[i] == SysBtn::Options ? "Options" : b[i] == SysBtn::Report ? "Report a problem" : b[i] == SysBtn::Quit ? "Quit the game" : !gameOnly ? "Back to the editor" : game.titleScreen ? "Quit to title" : "Quit";
            const float lw = UiCapsWidth(29 * s, label) / s; UiButton(dl, m.P(126, by), m.P(498, by + 72), sel, label, 29 * s * std::min(1.f, 324 / std::max(1.f, lw)), s);
        }
        const std::string saved = journeySlot < 0 ? std::string("A play test: nothing is saved") : journeySavedAt > 0 ? localWhen(journeySavedAt) : std::string("Saved at the last checkpoint");
        SpacedText(dl, 21 * s, m.P(312, 942), col(pal::textMuted), saved.c_str(), 0);
        // ---- the options, or the journey
        UiPanel(dl, m.P(592, 162), m.P(1848, 1008), s);
        if (optOn) { OptionsFrame(ImGui::GetIO().DeltaTime, dl, &m); return; }
        UiTitle(dl, m.P(628, 147), "The journey", s); UiLantern(dl, m.P(1650, 345), "crest", s, 0.9f);
        UiCaps(dl, 46 * s, m.P(652, 276), col(pal::textBright), heroName.empty() ? "The keeper" : heroName.c_str(), 0);
        { const std::string t = (heroTalentName.empty() ? std::string("Keeper") : heroTalentName) + ", " + (skillWeb.on() ? std::to_string(webProg.count()) + " skills lit" : "level " + std::to_string(bag.level)); SpacedText(dl, 25 * s, m.P(652, 327), col(pal::textMuted), t.c_str(), 0, 0); }
        UiRule(dl, m.P(652, 372), 760 * s, s); float y = 420;
        auto row = [&](const char* label, const std::string& v) { SpacedText(dl, 26 * s, m.P(652, y), col(pal::textMuted), label, 0, 0); SpacedText(dl, 26 * s, m.P(1412, y), col(pal::text), v.c_str(), 0, 1); y += 48; };
        row("Region", RegionName());
        { std::string p = playedText(playedSecs); const size_t k = p.rfind(" played"); if (k != std::string::npos) p.erase(k); row("Time played", p); }
        row("Save slot", journeySlot >= 0 ? "Slot " + std::to_string(journeySlot + 1) : std::string("None (a play test)"));
        row(skillWeb.on() ? "Lumen" : "Gold", std::to_string(bag.gold));
        { int done = 0, open = 0; for (const QuestState& q : questLog.quests) (q.done ? done : open)++; row("Quests", std::to_string(open) + " open, " + std::to_string(done) + " done"); }
        row("Places found", std::to_string(placesFound.size())); row("Spells known", std::to_string(spellsKnown.learned.size()));
        if (!skillWeb.on()) row("Skill points", std::to_string(skillProg.available(skillTrees)));
        // ---- what the chosen button does
        const SysBtn B = b[menuSys]; const Difficulty& D = difficulty(journeyHard); char dt[200]; snprintf(dt, sizeof dt, "Damage you take %.0f %%. Enemies: speed %.0f %%, health %.0f %%, poise %.0f %%.", D.damage * 100.0, D.speed * 100.0, D.health * 100.0, D.poise * 100.0);
        const std::string why = menuSysAsk == menuSys ? std::string("The journey is saved first. Choose it again to leave.") : B == SysBtn::Resume ? std::string("Back into the game.") : B == SysBtn::Save ? std::string(journeySlot < 0 ? "A play test from the editor isn't saved." : "Writes the journey into its slot. It also saves at every checkpoint.") : B == SysBtn::Options ? std::string("Sound, display, graphics and controls.")
            : B == SysBtn::Report ? std::string("Puts the log, with where you are now, in a folder and opens it, to send along.") : B == SysBtn::Difficulty ? (journeyHard == kOneLife ? std::string("One life. It cannot be changed.") : std::string(dt)) : B == SysBtn::Quit ? std::string("Saves, then closes the game.") : std::string(!gameOnly ? "Ends the play test." : "Saves, then back to the title screen.");
        UiRule(dl, m.P(652, 846), 1136 * s, s); SpacedText(dl, 25 * s, m.P(652, 900), col(menuSysAsk == menuSys ? pal::textBright : pal::text), why.c_str(), 0, 0);
    }
