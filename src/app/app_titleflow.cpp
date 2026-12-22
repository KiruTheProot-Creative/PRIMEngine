// app_titleflow.cpp : part of App (app.h) - after the title (Lorey's title flow, 2026-12-15, grayscale): New Game asks for the
// brightness, the keeper's name and his natural talent, then the screen burns away into the game; Continue opens the file select.
// The journeys are saved in the project's saves folder (savegame.h): at checkpoints and when quitting to the title.
#include "app.h"
#include "uikit.h"
#include <ctime>
#include <filesystem>
#include <sstream>
using namespace uik;

static MenuSpace flowSpace() { ImVec2 d = ImGui::GetIO().DisplaySize; MenuSpace m; m.s = d.y / 1080.f; m.ox = (d.x - 1920 * m.s) * 0.5f; m.oy = 0; return m; }
static bool inBox(ImVec2 p, float x, float y, float w, float h) { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
static const char* kFlowLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";   // the controller's letter grid (13 x 4), then the 4 buttons
static const int kFlowLetterN = 52, kFlowButtons = 4;

// ---------------------------------------------------------------- the journeys: saving, reading, the slots
void App::UiLoadTex(const std::string& path, UiTex& t) {
        t = UiTex{}; int w = 0, h = 0; std::vector<uint8_t> px;
        if (!readImage(path, w, h, px) || w <= 0 || h <= 0) return;
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.Usage = D3D11_USAGE_IMMUTABLE;
        D3D11_SUBRESOURCE_DATA sd{ px.data(), (UINT)w * 4, 0 }; ComPtr<ID3D11Texture2D> tx;
        if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &tx)) && SUCCEEDED(dev->CreateShaderResourceView(tx.Get(), nullptr, &t.srv))) { t.w = w; t.h = h; }
    }
bool App::TitleHasSave() {
        if (projectDir.empty()) return false;
        for (int i = 0; i < kSaveSlots; i++) { std::error_code ec; if (std::filesystem::exists(saveSlotPath(projectDir, i), ec)) return true; }
        return false;
    }
void App::FlowReadSlots() {
        for (int i = 0; i < kSaveSlots; i++) {
            flowSaves[i] = SaveGame{}; if (!projectDir.empty()) readSave(saveSlotPath(projectDir, i), flowSaves[i]);
            for (auto& v : { flowSavePics[i].srv }) if (v) titleOld.push_back(v);   // (the frame may still draw with it)
            flowSavePics[i] = UiTex{}; if (flowSaves[i].used) UiLoadTex(saveSlotPicture(projectDir, i), flowSavePics[i]);
        }
    }
std::string App::RegionName() const { return info.name.empty() ? CurrentWorld() : info.name; }
void App::SaveJourney(const char* why) {   // the journey being played, into its slot (a picture of the map around him beside it)
        if (!playMode || journeySlot < 0 || projectDir.empty() || play.dead()) return;
        MenuReturnHeld();   // (an item held in the menu: back into the pack first)
        SaveGame g; g.used = true; g.hero = heroName; g.talent = heroTalentName; g.level = bag.level; g.world = CurrentWorld(); g.region = RegionName();
        g.played = playedSecs; g.savedAt = (int64_t)std::time(nullptr); g.pos = player.feet; g.yaw = player.yaw; g.health = play.health; g.mana = mana; g.spells = spellsKnown.text(); g.skills = skillProg.text();
        g.met = npcMet; g.frozen = npcFrozen; g.bag = bag.text(); g.keys = inv.keys; g.counts = inv.counts; g.questOn = quest.on; g.questName = quest.name; g.questObjective = quest.objective; g.questMarker = quest.marker; g.questLog = questLog.text();
        g.worlds = worldMem; g.worlds[CurrentWorld()] = CaptureMemory(); g.taken = takenByWorld; g.taken[CurrentWorld()] = inv.taken; g.flags = evRun.flags; g.gone = goneForGood; g.hour = settings.timeOfDay;
        if (!writeSave(saveSlotPath(projectDir, journeySlot), g)) { Toast("Couldn't save the game"); return; }
        journeySavedAt = g.savedAt; savingT = 2.2f;   // (the saving symbol glows)
        if (hudMapShown.size > 0) {   // the map around him: 64 blocks of the minimap's picture, 2 to a pixel ... wider than tall, like the slot's picture
            const int W = 160, H = 104; std::vector<uint8_t> px(W * H * 4); int N = hudMapShown.size;
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
                int bx = (int)std::floor(player.feet.x) - W / 4 + x / 2 - hudMapShown.originX, bz = (int)std::floor(player.feet.z) - H / 4 + y / 2 - hudMapShown.originZ;
                uint32_t c = bx >= 0 && bz >= 0 && bx < N && bz < N ? hudMapShown.px[bz * N + bx] : 0xFF141B1B; std::memcpy(&px[(y * W + x) * 4], &c, 4); px[(y * W + x) * 4 + 3] = 255;
            }
            writePng(saveSlotPicture(projectDir, journeySlot), W, H, px);
        }
        {   // the map he has drawn so far (each world's), beside it
            std::string mp = saveSlotPath(projectDir, journeySlot); mp = mp.substr(0, mp.size() - 4) + ".map";
            std::vector<uint8_t> b = MapSaveBytes(); SafeOut o(mp, std::ios::binary); if (o) o.write((const char*)b.data(), (std::streamsize)b.size());
        }
        if (why && *why) Toast(why);
    }
bool App::LoadJourney(int slot) {   // (in play: the game has just started) where he was, what he carried, the quest
        SaveGame g; if (projectDir.empty() || !readSave(saveSlotPath(projectDir, slot), g)) { Toast("That save couldn't be read"); EvStart(); return false; }
        journeySavedAt = g.savedAt;
        journeySlot = slot; heroName = g.hero; heroTalentName = g.talent; playedSecs = g.played;
        // the worlds as he left them, before their events start (what ran only once doesn't run again, pickups stay taken, locks stay open)
        worldMem = g.worlds; takenByWorld = g.taken; goneForGood = g.gone; evRun.flags.clear(); pending = nullptr;
        const std::string first = CurrentWorld();
        if (!g.world.empty() && g.world != first) TravelTo(g.world, "");
        if (CurrentWorld() == first) { auto t = takenByWorld.find(first); inv.taken = t == takenByWorld.end() ? std::map<uint32_t, float>{} : t->second; EvStart(); RebuildSolids(); }
        worldMem = g.worlds; takenByWorld = g.taken; evRun.flags.insert(g.flags.begin(), g.flags.end()); pending = nullptr;   // (leaving the first world noted it down as empty: the save's again)
        if (g.hour >= 0) settings.timeOfDay = g.hour;
        bag.parse(g.bag); bag.level = std::max(1, g.level); inv.keys = g.keys; inv.counts = g.counts;
        questLog.parse(g.questLog);
        npcMet = g.met; npcFrozen = g.frozen; npcRt.clear(); npcLastMinute = -1; npcLastSaid.clear(); TalkEnd(); talk = TalkState{};   // (who he has met; a conversation in the way ends)
        {   std::string mp = saveSlotPath(projectDir, slot); mp = mp.substr(0, mp.size() - 4) + ".map";
            std::ifstream in(mp, std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()); MapLoadBytes(b); }
        if (questLog.quests.empty() && g.questOn) { questLog.set(questBook, g.questName, g.questObjective); if (QuestState* q = questLog.find(questLog.tracked)) q->marker = g.questMarker; }   // (a save from before the quest log)
        QuestSync();
        player.feet = g.pos; player.yaw = g.yaw; player.vel = { 0, 0, 0 }; playSpawn = g.pos; playYaw = g.yaw;
        skillProg.parse(g.skills); UpdatePlayRules(); play.health = g.health > 0 ? std::min(g.health, playRules.maxHealth) : playRules.maxHealth; mana = g.mana; spellsKnown.parse(g.spells);
        return true;
    }
void App::StartJourney() {   // (in play: a new game has just started) the keeper's name, his talent's gear, his slot
        journeySlot = flowNewSlot; heroName = flowName; heroTalentName = items.talents[std::clamp(flowTalent, 0, 2)].name; playedSecs = 0;
        bag = Bag{}; bag.startWith(items, flowTalent); skillProg = SkillProgress{}; skillProg.points = skillTrees.pointsPerLevel; spellsKnown = SpellKnowledge{}; for (const std::string& sp : items.talents[std::clamp(flowTalent, 0, 2)].spells) spellsKnown.learn(sp); questLog.startNewGame(questBook); QuestSync(); UpdatePlayRules(); play.health = playRules.maxHealth; mana = playRules.maxMana;
        SaveJourney(nullptr);
    }

void App::TitleRebuild() { for (auto& v : titleTex) titleOld.push_back(v); titleTex.clear(); }   // (its buttons again: Continue comes and goes with the saves)

// ---------------------------------------------------------------- the steps
void App::FlowOpen(TitleStep f) {
        flow = f; flowT = 0; flowDeleteAsk = -1;
        if (f == TitleStep::Brightness) flowBright = sliderFromBrightness(settings.brightness);
        if (f == TitleStep::Naming) { flowGrid = 0; if (flowName.empty()) flowName.clear(); }
        if (f == TitleStep::Files) { FlowReadSlots(); flowFile = 0; for (int i = 0; i < kSaveSlots; i++) if (flowSaves[i].used && flowSaves[i].savedAt > flowSaves[flowFile].savedAt) flowFile = i; }
    }
void App::FlowNewGame(int slot) {   // New Game (or an empty slot): the brightness first
        if (slot < 0) {   // the first free slot; all full: the one saved longest ago
            FlowReadSlots(); slot = -1; int oldest = 0;
            for (int i = 0; i < kSaveSlots; i++) { if (!flowSaves[i].used) { slot = i; break; } if (flowSaves[i].savedAt < flowSaves[oldest].savedAt) oldest = i; }
            if (slot < 0) slot = oldest;
        }
        flowNewSlot = slot; flowName.clear(); flowTalent = 0; FlowOpen(TitleStep::Brightness);
    }
void App::FlowBurn(bool newGame, int loadSlot) {   // into the game: the screen burns away (then StartJourney / LoadJourney)
        flowGo = newGame ? -2 : loadSlot; flowLeaving = true;   // (its screen stays, burning away with the title)
        titleS.leaving = true; titleS.leaveT = 0; titleS.chosen = 0; UiSnd(&PlayerSounds::titleBurn);
    }
void App::FlowAfterStart() {   // (called right after StartPlay at the end of the burn)
        flow = TitleStep::None; flowLeaving = false;
        if (!playMode) { flowGo = -1; return; }
        if (flowGo == -2) StartJourney(); else if (flowGo >= 0) LoadJourney(flowGo);
        flowGo = -1;
    }

bool App::FlowKey(WPARAM k, bool repeat) {
        if (flow == TitleStep::None) return false;
        if (flowLeaving) return true;
        auto move = [&]() { UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); };
        auto ok = [&]() { UiSnd(&PlayerSounds::titleConfirm, &PlayerSounds::uiClick); };
        auto back = [&]() { UiSnd(&PlayerSounds::titleBack, &PlayerSounds::uiBack); };
        switch (flow) {
        case TitleStep::Brightness:
            if (k == VK_LEFT || k == 'A') { flowBright = std::max(0, flowBright - (repeat ? 2 : 1)); move(); }
            else if (k == VK_RIGHT || k == 'D') { flowBright = std::min(100, flowBright + (repeat ? 2 : 1)); move(); }
            else if (k == 'R' && !repeat) { flowBright = 50; move(); }
            else if ((k == VK_RETURN || k == VK_SPACE) && !repeat) { settings.brightness = brightnessFromSlider(flowBright); settings.save(settingsPath); ok(); FlowOpen(TitleStep::Naming); }
            else if (k == VK_ESCAPE && !repeat) { back(); flow = TitleStep::None; }
            return true;
        case TitleStep::Naming: {
            const int cols = 13, n = kFlowLetterN + kFlowButtons;
            auto confirm = [&]() { if (flowName.empty()) flowName = randomKeeperName((uint32_t)GetTickCount64()); while (!flowName.empty() && flowName.back() == ' ') flowName.pop_back(); ok(); FlowOpen(TitleStep::Talent); };
            if (k == VK_ESCAPE && !repeat) { back(); FlowOpen(TitleStep::Brightness); return true; }
            if (k == VK_BACK) { if (!flowName.empty()) { flowName.pop_back(); move(); } return true; }
            if (k == VK_RETURN && !repeat) {
                if (!padLast) { confirm(); return true; }   // (typed: Enter confirms)
                if (flowGrid < kFlowLetterN) { std::string t = keeperNameTyped(flowName, (unsigned char)kFlowLetters[flowGrid], 16); if (t != flowName) { flowName = t; move(); } }
                else switch (flowGrid - kFlowLetterN) { case 0: flowName = keeperNameTyped(flowName, ' ', 16); move(); break; case 1: if (!flowName.empty()) flowName.pop_back(); move(); break; case 2: flowName = randomKeeperName((uint32_t)GetTickCount64()); move(); break; default: confirm(); }
                return true;
            }
            if (!padLast) return true;   // (the keyboard types; its arrows don't walk the grid)
            int g = flowGrid;
            if (k == VK_LEFT) g = g >= kFlowLetterN ? std::max(kFlowLetterN, g - 1) : (g % cols ? g - 1 : g);
            else if (k == VK_RIGHT) g = g >= kFlowLetterN ? std::min(n - 1, g + 1) : (g % cols < cols - 1 ? g + 1 : g);
            else if (k == VK_UP) g = g >= kFlowLetterN ? kFlowLetterN - cols + std::min(cols - 1, (g - kFlowLetterN) * 3) : std::max(g % cols, g - cols);
            else if (k == VK_DOWN) g = g >= kFlowLetterN ? g : (g + cols < kFlowLetterN ? g + cols : kFlowLetterN + std::min(3, (g % cols) / 3));
            if (g != flowGrid) { flowGrid = g; move(); }
            return true; }
        case TitleStep::Talent:
            if (k == VK_LEFT || k == 'A') { flowTalent = (flowTalent + 2) % 3; move(); }
            else if (k == VK_RIGHT || k == 'D') { flowTalent = (flowTalent + 1) % 3; move(); }
            else if ((k == VK_RETURN || k == VK_SPACE) && !repeat) { ok(); FlowBurn(true, -1); }
            else if (k == VK_ESCAPE && !repeat) { back(); FlowOpen(TitleStep::Naming); }
            return true;
        case TitleStep::Files:
            if (k == VK_UP || k == 'W') { flowFile = (flowFile + kSaveSlots - 1) % kSaveSlots; flowDeleteAsk = -1; move(); }
            else if (k == VK_DOWN || k == 'S') { flowFile = (flowFile + 1) % kSaveSlots; flowDeleteAsk = -1; move(); }
            else if ((k == VK_RETURN || k == VK_SPACE) && !repeat) { ok(); if (flowSaves[flowFile].used) FlowBurn(false, flowFile); else FlowNewGame(flowFile); }
            else if (k == 'X' && !repeat && flowSaves[flowFile].used) {
                if (flowDeleteAsk == flowFile) { deleteSave(projectDir, flowFile); FlowReadSlots(); flowDeleteAsk = -1; back(); TitleRebuild(); }
                else { flowDeleteAsk = flowFile; move(); }
            }
            else if (k == VK_ESCAPE && !repeat) { back(); flow = TitleStep::None; }
            return true;
        default: return false;
        }
    }

// ---------------------------------------------------------------- drawing (over the title's fog, before the burn)
static void flourish(ImDrawList* dl, const MenuSpace& m, float cx, float y, float a) {   // Lorey's heading flourish: lines, two curls a side, a diamond (360 x 22)
    auto P = [&](float x, float yy) { return m.P(cx - 180 + x, y - 11 + yy); }; ImU32 c = col(pal::line, a), c7 = col(pal::line, 0.7f * a); float th = 1.4f * m.s;
    dl->AddLine(P(10, 11), P(140, 11), c7, 1); dl->AddLine(P(220, 11), P(350, 11), c7, 1);
    auto curl = [&](float sx, float sy) { float x0 = sx > 0 ? 140 : 220, d = sx > 0 ? 1.f : -1.f; dl->PathLineTo(P(x0, 11)); dl->PathBezierCubicCurveTo(P(x0 + 10 * d, 11), P(x0 + 12 * d, 11 + 8 * sy), P(x0 + 20 * d, 11 + 8 * sy)); dl->PathBezierCubicCurveTo(P(x0 + 26 * d, 11 + 8 * sy), P(x0 + 28 * d, 11 + 2 * sy), P(x0 + 24 * d, 11)); dl->PathStroke(c, 0, th); };
    curl(1, -1); curl(1, 1); curl(-1, -1); curl(-1, 1);
    ImVec2 dm[4] = { P(180, 2), P(189, 11), P(180, 20), P(171, 11) }; dl->AddConvexPolyFilled(dm, 4, c);
    dl->AddCircleFilled(P(6, 11), 2 * m.s, c); dl->AddCircleFilled(P(354, 11), 2 * m.s, c);
}
static void flowKeys(App* app, ImDrawList* dl, const MenuSpace& m, std::initializer_list<std::pair<const char*, const char*>> keys, float y, float a) {
    float w = 0; for (auto& k : keys) w += app->SpacedWidth(15 * m.s, k.first, 0.05f) / m.s + 16 + 9 + app->SpacedWidth(20 * m.s, k.second, 0.02f) / m.s; w += 40.f * (keys.size() - 1);
    float x = 960 - w * 0.5f;
    for (auto& k : keys) { float kw = app->UiKeyCap(dl, m.P(x, y), k.first, m.s, 15) / m.s; app->SpacedText(dl, 20 * m.s, m.P(x + kw + 9, y), col(pal::text, a), k.second, 0.02f, 0); x += kw + 9 + app->SpacedWidth(20 * m.s, k.second, 0.02f) / m.s + 40; }
}

void App::FlowDraw(ImDrawList* dl, float dt) {
        if (flow == TitleStep::None) return;
        flowT += dt; float a = std::min(1.f, flowT * 5); MenuSpace m = flowSpace(); const float s = m.s; ImGuiIO& io = ImGui::GetIO();
        ImVec2 mouse = m.Inv(io.MousePos); bool click = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !io.WantCaptureMouse && !optOn && !flowLeaving;
        bool moved = io.MouseDelta.x != 0 || io.MouseDelta.y != 0; if (moved) padLast = false;
        auto heading = [&](const char* above, const char* title) {
            SpacedText(dl, 16 * s, m.P(960, 78), col(pal::textMuted, a), above, 0.34f);
            SpacedText(dl, 44 * s, m.P(960, 128), col(pal::textBright, a), title, 0.14f);
            flourish(dl, m, 960, 174, a);
        };
        if (flow != TitleStep::Brightness) dl->AddRectFilled(ImVec2(0, 0), io.DisplaySize, col(0x080808, 0.55f * a));
        switch (flow) {
        case TitleStep::Brightness: {
            dl->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, (int)(255 * a)));
            SpacedText(dl, 16 * s, m.P(960, 128), col(pal::textMuted, a), "BEFORE YOU BEGIN", 0.34f);
            SpacedText(dl, 44 * s, m.P(960, 178), col(pal::textBright, a), "ADJUST BRIGHTNESS", 0.14f);
            float b = brightnessFromSlider(flowBright); const uint32_t lv[3] = { 0x0D0D0E, 0x262628, 0xACACAC }; const char* lab[3] = { "barely visible", "dim", "clearly visible" };
            for (int i = 0; i < 3; i++) {
                float cx = 960 + (i - 1) * 410.f; uint32_t c = lv[i]; int r = std::min(255, (int)(((c >> 16) & 255) * b)), g = std::min(255, (int)(((c >> 8) & 255) * b)), bl = std::min(255, (int)((c & 255) * b));
                UiCrest(dl, m.P(cx, 442), 225 * s, IM_COL32(r, g, bl, (int)(255 * a)));
                SpacedText(dl, 20 * s, m.P(cx, 590), col(pal::textMuted, a), lab[i], 0.02f);
            }
            SpacedText(dl, 25 * s, m.P(960, 718), col(pal::text, a), "Move the slider until the left lantern is only just visible.", 0.02f);
            SpacedText(dl, 21 * s, m.P(960, 756), col(pal::textMuted, a), "Teneram is meant to be dark. You can change this later in Options.", 0.02f);
            float x0 = 660, x1 = 1220, y = 852, fx = x0 + (x1 - x0) * flowBright / 100.f;
            SpacedText(dl, 22 * s, m.P(630, y), col(pal::textMuted, a), "-", 0, 0.5f); SpacedText(dl, 22 * s, m.P(1250, y), col(pal::textMuted, a), "+", 0, 0.5f);
            dl->AddRectFilled(m.P(x0, y - 2), m.P(x1, y + 2), col(0xA9A9A9, 0.22f * a)); dl->AddRectFilled(m.P(x0, y - 2), m.P(fx, y + 2), col(pal::line, a));
            UiDiamond(dl, m.P(fx, y), 14 * s, col(pal::textBright, a));
            char v[8]; std::snprintf(v, sizeof v, "%d", flowBright); SpacedText(dl, 24 * s, m.P(1310, y), col(pal::text, a), v, 0.02f, 1);
            if ((ImGui::IsMouseDown(ImGuiMouseButton_Left) && inBox(mouse, x0 - 20, y - 24, x1 - x0 + 40, 48)) && !optOn) { int nv = std::clamp((int)std::lround((mouse.x - x0) / (x1 - x0) * 100), 0, 100); if (nv != flowBright) flowBright = nv; }
            flowKeys(this, dl, m, { { "A / D", "Adjust" }, { "ENTER", "Confirm" }, { "R", "Reset" } }, 1024, a);
            break; }
        case TitleStep::Naming: {
            for (ImWchar c : io.InputQueueCharacters) if (!padLast && !flowLeaving) { std::string t = keeperNameTyped(flowName, (unsigned)c, 16); if (t != flowName) { flowName = t; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); } }
            heading("A NEW JOURNEY", "WHAT IS YOUR NAME, KEEPER?");
            float nw = SpacedWidth(60 * s, flowName.c_str(), 0.08f) / s;
            SpacedText(dl, 60 * s, m.P(960 - 3, 330), col(pal::textBright, a), flowName.c_str(), 0.08f);
            if (std::fmod(uiClock, 1.0) < 0.6) dl->AddRectFilled(m.P(960 + nw * 0.5f + 4, 303), m.P(960 + nw * 0.5f + 7, 357), col(pal::textBright, a));
            dl->AddLine(m.P(650, 372), m.P(1270, 372), col(0xA9A9A9, 0.6f * a), 1);
            char cap[96]; std::snprintf(cap, sizeof cap, "%d of 16 letters  -  the people of Teneram will call you this", (int)flowName.size());
            SpacedText(dl, 19 * s, m.P(960, 400), col(pal::textMuted, a), cap, 0.02f);
            const float gx = 521, gy = 470, cell = 58, gap = 6;
            UiPanel(dl, m.P(gx, gy), m.P(gx + 878, gy + 4 * cell + 3 * gap + 44), s);
            for (int i = 0; i < kFlowLetterN; i++) {
                float x = gx + 26 + (i % 13) * (cell + gap), y = gy + 22 + (i / 13) * (cell + gap); bool on = padLast && i == flowGrid, over = !padLast && inBox(mouse, x, y, cell, cell);
                if (on || over) { dl->AddRectFilled(m.P(x, y), m.P(x + cell, y + cell), col(0xA9A9A9, 0.16f * a)); dl->AddRect(m.P(x, y), m.P(x + cell, y + cell), col(pal::textBright, a), 0.f, 0, 1.f); }
                char l[2] = { kFlowLetters[i], 0 }; SpacedText(dl, 26 * s, m.P(x + cell * 0.5f, y + cell * 0.5f), col(on || over ? 0xFFFFFF : pal::metalHi, a), l, 0);
                if (over && click) { flowName = keeperNameTyped(flowName, (unsigned char)kFlowLetters[i], 16); UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); }
            }
            const char* bt[4] = { "SPACE", "DELETE", "RANDOM NAME", "CONFIRM" }; float bw[4], tot = 0;
            for (int i = 0; i < 4; i++) { bw[i] = SpacedWidth(19 * s, bt[i], 0.14f) / s + (i == 3 ? 80 : 60); tot += bw[i]; } tot += 3 * 24;
            float bx = 960 - tot * 0.5f, by = 778 + 4 * (cell + gap) - 4 * (cell + gap);
            for (int i = 0; i < 4; i++) {
                bool on = padLast && flowGrid == kFlowLetterN + i, over = !padLast && inBox(mouse, bx, by, bw[i], 52), main = i == 3;
                if (main || on || over) dl->AddRectFilled(m.P(bx, by), m.P(bx + bw[i], by + 52), col(0xA9A9A9, (on || over ? 0.2f : 0.14f) * a));
                dl->AddRect(m.P(bx, by), m.P(bx + bw[i], by + 52), main || on || over ? col(pal::textBright, a) : col(0xA9A9A9, 0.4f * a), 0.f, 0, 1.f);
                SpacedText(dl, 19 * s, m.P(bx + bw[i] * 0.5f, by + 26), col(main || on || over ? pal::textBright : pal::metalHi, a), bt[i], 0.14f);
                if (over && click) { flowGrid = kFlowLetterN + i; bool was = padLast; padLast = true; FlowKey(VK_RETURN, false); padLast = was; }
                bx += bw[i] + 24;
            }
            flowKeys(this, dl, m, { { "KEYBOARD", "Type the name" }, { "STICK", "Pick letters on a controller" }, { "ENTER", "Confirm" }, { "ESC", "Back" } }, 1024, a);
            break; }
        case TitleStep::Talent: {
            std::string sub = "A NEW JOURNEY  -  " + flowName; for (char& c : sub) c = (char)std::toupper((unsigned char)c);
            heading(sub.c_str(), "YOUR NATURAL TALENT");
            SpacedText(dl, 22 * s, m.P(960, 262), col(pal::metalHi, a), "Every keeper can learn every path. This only decides what you carry out of the fog.", 0.02f);
            for (int t = 0; t < 3; t++) {
                const Talent& T = items.talents[t]; float x = 960 - 650 + t * 460.f, y = 316, w = 420, h = 620; bool on = t == flowTalent;
                if (!padLast && inBox(mouse, x, y, w, h)) { if (moved && flowTalent != t) { flowTalent = t; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); } if (click) { flowTalent = t; FlowKey(VK_RETURN, false); return; } }
                UiPanel(dl, m.P(x, y), m.P(x + w, y + h), s, on);
                // its picture: the first item it starts with, big
                const ItemDef* first = T.start.empty() ? nullptr : items.find(T.start[0].first);
                if (first) MenuItemIcon(dl, *first, m.P(x + w * 0.5f - 85, y + 40), m.P(x + w * 0.5f + 85, y + 227), a);
                SpacedText(dl, 34 * s, m.P(x + w * 0.5f, y + 262), col(pal::textBright, a), T.name.c_str(), 0.1f);
                {   // its line, wrapped
                    std::string line, word; std::istringstream ws(T.line); float ly = y + 306;
                    auto flush = [&]() { SpacedText(dl, 21 * s, m.P(x + w * 0.5f, ly), col(pal::metalHi, a), line.c_str(), 0.02f); ly += 28; line.clear(); };
                    while (ws >> word) { std::string tt = line.empty() ? word : line + " " + word; if (SpacedWidth(21 * s, tt.c_str(), 0.02f) / s > w - 76 && !line.empty()) { flush(); line = word; } else line = tt; }
                    if (!line.empty()) flush();
                }
                dl->AddLine(m.P(x + 38, y + 372), m.P(x + w - 38, y + 372), col(0xA9A9A9, 0.22f * a), 1);
                SpacedText(dl, 13 * s, m.P(x + 38, y + 396), col(pal::textMuted, a), "STARTING GEAR", 0.22f, 0);
                float gy = y + 430;
                for (auto& st : T.start) {
                    const ItemDef* d = items.find(st.first); if (!d) continue; if (gy > y + h - 80) break;
                    std::string nm = d->name; if (st.second > 1) { if (nm.back() != 's') nm += 's'; nm = std::to_string(st.second) + " " + nm; }   // ("3 Bandages")
                    if (d->kind == ItemKind::Support) nm += " (support)";
                    UiDiamond(dl, m.P(x + 42, gy), 4 * s, col(pal::line, a)); SpacedText(dl, 21 * s, m.P(x + 58, gy), col(pal::text, a), nm.c_str(), 0.02f, 0); gy += 30;
                }
                const char* an[] = { "Strength", "Dexterity", "Constitution", "Intelligence", "Wisdom", "Charisma" };
                if (T.leanBy > 0 && T.lean >= 0 && T.lean < AttrCount) { std::string ln = std::string("Starts a little stronger in ") + an[T.lean]; SpacedText(dl, 19 * s, m.P(x + 38, y + h - 44), col(0xD2D2D2, a), ln.c_str(), 0.02f, 0); }
            }
            if (flowNewSlot >= 0 && flowNewSlot < kSaveSlots && flowSaves[flowNewSlot].used) {
                std::string n = "No free slot: this journey takes the place of " + flowSaves[flowNewSlot].hero + "'s (saved longest ago).";
                SpacedText(dl, 18 * s, m.P(960, 968), col(pal::worse, a), n.c_str(), 0.02f);
            }
            flowKeys(this, dl, m, { { "A / D", "Choose" }, { "ENTER", "Begin" }, { "ESC", "Back to the name" } }, 1040, a);
            break; }
        case TitleStep::Files: {
            heading("CONTINUE", "CHOOSE A JOURNEY");
            int64_t now = (int64_t)std::time(nullptr); std::tm lt{}; std::time_t tn = (std::time_t)now;
#ifdef _WIN32
            localtime_s(&lt, &tn);
#else
            localtime_r(&tn, &lt);
#endif
            std::tm gt{};
#ifdef _WIN32
            gmtime_s(&gt, &tn);
#else
            gmtime_r(&tn, &gt);
#endif
            int off = (int)((lt.tm_hour * 60 + lt.tm_min) - (gt.tm_hour * 60 + gt.tm_min)); if (lt.tm_yday != gt.tm_yday) off += lt.tm_yday > gt.tm_yday || (lt.tm_yday == 0 && gt.tm_yday > 300) ? 1440 : -1440;
            for (int i = 0; i < kSaveSlots; i++) {
                float x = 370, y = 270 + i * 194.f, w = 1180, h = 170; bool on = i == flowFile; const SaveGame& g = flowSaves[i];
                if (!padLast && inBox(mouse, x, y, w, h)) { if (moved && flowFile != i) { flowFile = i; flowDeleteAsk = -1; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); } if (click) { flowFile = i; FlowKey(VK_RETURN, false); return; } }
                UiPanel(dl, m.P(x, y), m.P(x + w, y + h), s, on);
                if (on) UiDiamond(dl, m.P(x - 19, y + h * 0.5f), 7 * s, col(pal::textBright, a));
                if (!g.used) { SpacedText(dl, 24 * s, m.P(x + w * 0.5f, y + h * 0.5f), col(pal::textMuted, a), "Empty: start a new game here", 0.02f); continue; }
                if (flowSavePics[i].srv) {
                    dl->AddImage((ImTextureID)(intptr_t)flowSavePics[i].srv.Get(), m.P(x + 1, y + 1), m.P(x + 261, y + h - 1), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(220, 220, 220, (int)(255 * a * (on ? 0.85f : 0.55f))));
                    dl->AddRectFilledMultiColor(m.P(x + 156, y + 1), m.P(x + 261, y + h - 1), IM_COL32(14, 14, 14, 0), IM_COL32(14, 14, 14, 230), IM_COL32(14, 14, 14, 230), IM_COL32(14, 14, 14, 0));
                }
                std::string lv = (g.talent.empty() ? std::string("Keeper") : g.talent) + "  -  Level " + std::to_string(g.level);
                SpacedText(dl, 32 * s, m.P(x + 294, y + 62), col(pal::textBright, a), g.hero.c_str(), 0.02f, 0);
                SpacedText(dl, 21 * s, m.P(x + 294 + SpacedWidth(32 * s, g.hero.c_str(), 0.02f) / s + 18, y + 66), col(pal::metalHi, a), lv.c_str(), 0.02f, 0);
                std::string where = g.region + (g.questOn && !g.questName.empty() ? "  -  " + g.questName : "");
                SpacedText(dl, 22 * s, m.P(x + 294, y + 106), col(pal::metalHi, a), where.c_str(), 0.02f, 0);
                SpacedText(dl, 20 * s, m.P(x + w - 36, y + 70), col(pal::textMuted, a), playedText(g.played).c_str(), 0.02f, 1);
                SpacedText(dl, 20 * s, m.P(x + w - 36, y + 100), col(pal::textMuted, a), savedWhenText(g.savedAt, now, off).c_str(), 0.02f, 1);
                if (flowDeleteAsk == i) SpacedText(dl, 18 * s, m.P(x + w - 36, y + 138), col(pal::worse, a), "Press X again to delete this journey", 0.02f, 1);
            }
            UiCrest(dl, m.P(1920 - 64 - 48, 1080 - 44 - 36), 72 * s, col(0xDCDCDC, 0.35f * a));
            flowKeys(this, dl, m, { { "ENTER", flowSaves[flowFile].used ? "Continue this journey" : "Start a new game here" }, { "X", "Delete" }, { "ESC", "Back" } }, 1024, a);
            break; }
        default: break;
        }
    }

// ---------------------------------------------------------------- the loading screen (Lorey's): the fog darker, the region and a tip bottom left, the crest glowing bottom right
void App::DrawLoadingLook(ImDrawList* dl, float vx0, float vy0, float cw0, float ch0) {
        ID3D11ShaderResourceView* noise = !titleTex.empty() ? titleTex[TitleArt::Noise].Get() : (PauseArtReady() && !pauseTex.empty() ? pauseTex[TitleArt::Noise].Get() : nullptr);
        if (noise && TitleFogReady()) { fogNoise = noise; titleFogNow[0] = (float)uiClock; titleFogNow[1] = 1; titleFogNow[2] = 0.6f; dl->AddCallback([](const ImDrawList*, const ImDrawCmd*) { g_app->TitleFogDraw(); }, nullptr); dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr); }
        else dl->AddRectFilled(ImVec2(vx0, vy0), ImVec2(vx0 + cw0, vy0 + ch0), IM_COL32(7, 7, 8, 255));
        dl->AddRectFilled(ImVec2(vx0, vy0), ImVec2(vx0 + cw0, vy0 + ch0), col(0x080808, 0.72f));
        MenuSpace m; m.s = ch0 / 1080.f; m.ox = vx0 + (cw0 - 1920 * m.s) * 0.5f; m.oy = vy0; const float s = m.s;
        std::string region = RegionName(); for (char& c : region) c = (char)std::toupper((unsigned char)c);
        SpacedText(dl, 15 * s, m.P(96, 1080 - 96 - 96), col(pal::textMuted), region.c_str(), 0.3f, 0);
        if (loadTips.empty()) {   // the project's tips.txt (a tip a line), else a few to start from
            std::string d; if (!projectDir.empty() && vfsRead(projectDir + "/tips.txt", d)) { std::istringstream ls(d); std::string l; while (std::getline(ls, l)) { while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); if (!l.empty() && l[0] != '#') loadTips.push_back(l); } }
            if (loadTips.empty()) loadTips = { "Light a shrine before you rest. The fog does not come into a circle of fire, but it waits just outside.", "A shield held up costs stamina to keep; let it down to breathe.", "Stunned foes can be finished. Walk up close and strike." };
            loadTip = (int)(GetTickCount64() / 1000 % loadTips.size());
        }
        {   const std::string& tip = loadTips[std::clamp(loadTip, 0, (int)loadTips.size() - 1)]; std::string line, word; std::istringstream ws(tip); float ly = 1080 - 96 - 60;
            std::vector<std::string> lines; auto flush = [&]() { lines.push_back(line); line.clear(); };
            while (ws >> word) { std::string t = line.empty() ? word : line + " " + word; if (SpacedWidth(26 * s, t.c_str(), 0.02f) / s > 900 && !line.empty()) { flush(); line = word; } else line = t; }
            if (!line.empty()) flush();
            ly = 1080 - 96 - 60 + 0; for (size_t i = 0; i < lines.size(); i++) SpacedText(dl, 26 * s, m.P(96, ly + i * 38.f), col(pal::text), lines[i].c_str(), 0.02f, 0);
        }
        float g = 0.45f + 0.35f * (float)std::sin(uiClock * 1.6);
        ImVec2 cc = m.P(1920 - 90 - 75, 1080 - 80 - 40 - 56);
        UiGlow(dl, cc, 90 * s, 0xE2E2E2, g * 0.5f);
        UiCrest(dl, cc, 112 * s, col(0xDCDCDC, 0.75f + 0.25f * g));
        SpacedText(dl, 15 * s, m.P(1920 - 90 - 75, 1080 - 80 - 8), col(pal::metalHi), "LOADING", 0.34f);
        float fr = std::clamp(loadShown, 0.f, 1.f); dl->AddRectFilled(m.P(1920 - 90 - 135, 1080 - 80 + 10), m.P(1920 - 90 - 135 + 120 * fr, 1080 - 80 + 11), col(pal::line, 0.6f));
    }
