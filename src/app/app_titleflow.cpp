// app_titleflow.cpp : part of App (app.h) - after the title (Lorey's title flow, 2026-12-15, grayscale): New Game asks for the
// brightness, the keeper's name and his natural talent, then the screen burns away into the game; Continue opens the file select.
// The journeys are saved in the project's saves folder (savegame.h): at checkpoints and when quitting to the title.
#include "app.h"
#include "uikit.h"
#include "../game/ironkit.h"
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
        for (int i = 0; i < kSaveSlots; i++) { std::error_code ec; if (std::filesystem::exists(std::filesystem::u8path(saveSlotPath(SavesHome(), i)), ec)) return true; }
        return false;
    }
void App::FlowReadSlots() {
        for (int i = 0; i < kSaveSlots; i++) {
            flowSaves[i] = SaveGame{}; if (!projectDir.empty()) readSave(saveSlotPath(SavesHome(), i), flowSaves[i]);
            for (auto& v : { flowSavePics[i].srv }) if (v) titleOld.push_back(v);   // (the frame may still draw with it)
            flowSavePics[i] = UiTex{}; if (flowSaves[i].used) UiLoadTex(saveSlotPicture(SavesHome(), i), flowSavePics[i]);
        }
    }
std::string App::RegionName() const { return info.name.empty() ? CurrentWorld() : info.name; }
void App::SaveJourney(const char* why) {   // the journey being played, into its slot (a picture of the map around him beside it)
        SlowTimer slow{ this, "saving the journey" }; LogI(std::string("Saving the journey") + (why ? std::string(": ") + why : std::string()));
        if (!playMode || journeySlot < 0 || projectDir.empty() || play.dead() || deathFin.which >= 0) return;
        MenuReturnHeld();   // (an item held in the menu: back into the pack first)
        LumenSettle(false);
        SaveGame g; g.used = true; g.hero = heroName; g.talent = heroTalentName; g.look = keeper.text(); g.difficulty = journeyHard; g.level = skillWeb.on() ? webProg.count() : bag.level; g.world = CurrentWorld(); g.region = RegionName();
        g.played = playedSecs; g.savedAt = (int64_t)std::time(nullptr); g.pos = player.feet; g.yaw = player.yaw; g.health = play.health; g.mana = mana; g.spells = spellsKnown.text(); g.skills = skillProg.text() + (skillWeb.on() ? webProg.text() : std::string());
        g.met = npcMet; g.codex = codexHas.text(); g.frozen = npcFrozen; g.shifter = shifterMem; g.habits = habits.seen > 0 ? habits.text() : std::string(); g.bag = bag.text(); g.keys = inv.keys; g.counts = inv.counts; g.questOn = quest.on; g.questName = quest.name; g.questObjective = quest.objective; g.questMarker = quest.marker; g.questLog = questLog.text();
        g.worlds = worldMem; g.worlds[CurrentWorld()] = CaptureMemory(); g.taken = takenByWorld; g.taken[CurrentWorld()] = inv.taken; g.flags = evRun.flags; g.gone = goneForGood; g.shrines = shrines; g.hour = settings.timeOfDay;
        if (!writeSave(saveSlotPath(SavesHome(), journeySlot), g)) { Toast("Couldn't save the game"); return; }
        journeySavedAt = g.savedAt; savingT = 2.2f;   // (the saving symbol glows)
        if (hudMapShown.size > 0) {   // the map around him: 64 blocks of the minimap's picture, 2 to a pixel ... wider than tall, like the slot's picture
            const int W = 160, H = 104; std::vector<uint8_t> px(W * H * 4); int N = hudMapShown.size;
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
                int bx = (int)std::floor(player.feet.x) - W / 4 + x / 2 - hudMapShown.originX, bz = (int)std::floor(player.feet.z) - H / 4 + y / 2 - hudMapShown.originZ;
                uint32_t c = bx >= 0 && bz >= 0 && bx < N && bz < N ? hudMapShown.px[bz * N + bx] : 0xFF141B1B; std::memcpy(&px[(y * W + x) * 4], &c, 4); px[(y * W + x) * 4 + 3] = 255;
            }
            writePng(saveSlotPicture(SavesHome(), journeySlot), W, H, px);
        }
        {   // the map he has drawn so far (each world's), beside it
            std::string mp = saveSlotPath(SavesHome(), journeySlot); mp = mp.substr(0, mp.size() - 4) + ".map";
            std::vector<uint8_t> b = MapSaveBytes(); SafeOut o(fs::u8path(mp), std::ios::binary); if (o) o.write((const char*)b.data(), (std::streamsize)b.size());
        }
        if (why && *why) Toast(why);
    }
bool App::LoadJourney(int slot) {   // (in play: the game has just started) where he was, what he carried, the quest
        SaveGame g; if (projectDir.empty() || !readSave(saveSlotPath(SavesHome(), slot), g)) { Toast("That save couldn't be read"); EvStart(); return false; }
        journeySavedAt = g.savedAt;
        journeySlot = slot; heroName = g.hero; heroTalentName = g.talent; keeper.parse(g.look); journeyHard = g.difficulty; playedSecs = g.played;
        // the worlds as he left them, before their events start (what ran only once doesn't run again, pickups stay taken, locks stay open)
        worldMem = g.worlds; takenByWorld = g.taken; goneForGood = g.gone; shrines = g.shrines; evRun.flags.clear(); pending = nullptr;
        const std::string first = CurrentWorld();
        if (!g.world.empty() && g.world != first) TravelTo(g.world, "");
        if (CurrentWorld() == first) { auto t = takenByWorld.find(first); inv.taken = t == takenByWorld.end() ? std::map<uint32_t, float>{} : t->second; EvStart(); RebuildSolids(); }
        worldMem = g.worlds; takenByWorld = g.taken; evRun.flags.insert(g.flags.begin(), g.flags.end()); pending = nullptr;   // (leaving the first world noted it down as empty: the save's again)
        if (g.hour >= 0) settings.timeOfDay = g.hour;
        bag.parse(g.bag); bag.level = std::max(1, g.level); inv.keys = g.keys; inv.counts = g.counts;
        questLog.parse(g.questLog);
        npcMet = g.met; codexHas.parse(g.codex); codexNew.clear(); codexAt = 0; npcFrozen = g.frozen; shifterMem = g.shifter; habits.read(g.habits); npcRt.clear(); npcLastMinute = -1; npcLastSaid.clear(); TalkEnd(); talk = TalkState{};   // (who he has met; a conversation in the way ends)
        {   std::string mp = saveSlotPath(SavesHome(), slot); mp = mp.substr(0, mp.size() - 4) + ".map";
            std::ifstream in(fs::u8path(mp), std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()); MapLoadBytes(b); }
        if (questLog.quests.empty() && g.questOn) { questLog.set(questBook, g.questName, g.questObjective); if (QuestState* q = questLog.find(questLog.tracked)) q->marker = g.questMarker; }   // (a save from before the quest log)
        QuestSync();
        player.feet = g.pos; player.yaw = g.yaw; player.vel = { 0, 0, 0 }; playSpawn = g.pos; playYaw = g.yaw;
        skillProg.parse(g.skills); if (skillWeb.on()) { if (webProg.parse(g.skills)) WebChanged(); else WebBegin(g.talent); } UpdatePlayRules(); play.health = g.health > 0 ? std::min(g.health, playRules.maxHealth) : playRules.maxHealth; mana = g.mana; spellsKnown.parse(g.spells);
        return true;
    }
void App::StartJourney() {   // (in play: a new game has just started) the keeper's name, his talent's gear, his slot
        journeySlot = flowNewSlot; heroName = flowName; keeper = flowLook; journeyHard = flowHard; heroTalentName = items.talents[std::clamp(flowTalent, 0, 2)].name; playedSecs = 0;
        bag = Bag{}; bag.startWith(items, flowTalent); skillProg = SkillProgress{}; skillProg.points = skillTrees.pointsPerLevel; WebBegin(heroTalentName); spellsKnown = SpellKnowledge{}; for (const std::string& sp : items.talents[std::clamp(flowTalent, 0, 2)].spells) spellsKnown.learn(sp); questLog.startNewGame(questBook); QuestSync(); UpdatePlayRules(); play.health = playRules.maxHealth; mana = playRules.maxMana;
        SaveJourney(nullptr);
    }

void App::TitleRebuild() { for (auto& v : titleTex) titleOld.push_back(v); titleTex.clear(); }   // (its buttons again: Continue comes and goes with the saves)

// ---------------------------------------------------------------- the steps
void App::FlowOpen(TitleStep f) {
        flow = f; flowT = 0; flowDeleteAsk = -1;
        if (f == TitleStep::Brightness) flowBright = sliderFromBrightness(settings.brightness);
        if (f == TitleStep::Creator) CreatorOpen();
        if (f == TitleStep::Difficulty) { flowAsk = 0; flowAskT = 0; hardFade = 0; eyeX = 1249; eyeY = 440; eyeS = 0.8f; foeFor = -1; foeFade = 0; }
        if (f == TitleStep::Naming) flowGrid = 0;
        if (f == TitleStep::Files) { FlowReadSlots(); flowFile = 0; for (int i = 0; i < kSaveSlots; i++) if (flowSaves[i].used && flowSaves[i].savedAt > flowSaves[flowFile].savedAt) flowFile = i; }
    }
void App::FlowNewGame(int slot) {   // New Game (or an empty slot): the brightness first
        if (slot < 0) {   // the first free slot; all full: the one saved longest ago
            FlowReadSlots(); slot = -1; int oldest = 0;
            for (int i = 0; i < kSaveSlots; i++) { if (!flowSaves[i].used) { slot = i; break; } const SaveGame& q = flowSaves[i], & o = flowSaves[oldest]; if (q.fallen != o.fallen ? q.fallen : q.savedAt < o.savedAt) oldest = i; }   // (a journey that is over goes first)
            if (slot < 0) slot = oldest;
        }
        flowNewSlot = slot; flowName.clear(); flowTalent = 0; flowLook = KeeperLook{}; flowRow = 0; flowBagFor = -1; flowHard = kNormal; FlowOpen(TitleStep::Brightness);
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
            else if ((k == VK_RETURN || k == VK_SPACE) && !repeat) { settings.brightness = brightnessFromSlider(flowBright); settings.save(settingsPath); ok(); FlowOpen(TitleStep::Creator); }
            else if (k == VK_ESCAPE && !repeat) { back(); flow = TitleStep::None; }
            return true;
        case TitleStep::Naming: {
            const int cols = 13, n = kFlowLetterN + kFlowButtons;
            auto confirm = [&]() { if (flowName.empty()) flowName = randomKeeperName((uint32_t)GetTickCount64()); while (!flowName.empty() && flowName.back() == ' ') flowName.pop_back(); ok(); FlowOpen(TitleStep::Creator); flowRow = 1; };
            if (k == VK_ESCAPE && !repeat) { back(); FlowOpen(TitleStep::Creator); return true; }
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
        case TitleStep::Creator: return CreatorKey(k, repeat);
        case TitleStep::Difficulty: return DifficultyKey(k, repeat);
        case TitleStep::Files:
            if (k == VK_UP || k == 'W') { flowFile = (flowFile + kSaveSlots - 1) % kSaveSlots; flowDeleteAsk = -1; move(); }
            else if (k == VK_DOWN || k == 'S') { flowFile = (flowFile + 1) % kSaveSlots; flowDeleteAsk = -1; move(); }
            else if ((k == VK_RETURN || k == VK_SPACE) && !repeat) { if (flowSaves[flowFile].used && flowSaves[flowFile].fallen) { back(); return true; } ok(); if (flowSaves[flowFile].used) FlowBurn(false, flowFile); else FlowNewGame(flowFile); }
            else if (k == 'X' && !repeat && flowSaves[flowFile].used) {
                if (flowDeleteAsk == flowFile) { deleteSave(SavesHome(), flowFile); FlowReadSlots(); flowDeleteAsk = -1; back(); TitleRebuild(); }
                else { flowDeleteAsk = flowFile; move(); }
            }
            else if (k == VK_ESCAPE && !repeat) { back(); flow = TitleStep::None; }
            return true;
        default: return false;
        }
    }

// ---------------------------------------------------------------- drawing (before the burn)
void App::FlowBrighter(ImDrawList* dl, const char* pic, ImVec2 c, float s, float by) {   // the picture again, all white, `by` see-through over itself: brighter than it is
        IronLoad(); const int k = ironFind(pic); if (k < 0) return; const IronDef& d = ironDefs()[k]; const float px = bigPixelOf(s); const ImVec2 a(std::round(c.x - d.w * px * 0.5f), std::round(c.y - d.h * px * 0.5f)); if (flowShapes.empty()) flowShapes.resize(ironDefs().size()); auto& rows = flowShapes[k];
        if (rows.empty()) { int w = 0, h = 0; std::vector<uint8_t> q; if (!readImage(projectDir + "/ui/iron/" + pic + ".png", w, h, q) || w != d.w || h != d.h) q = ironPlain(d); for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w;) { if (q[((size_t)y * d.w + x) * 4 + 3] < 128) { x++; continue; } int e = x; while (e < d.w && q[((size_t)y * d.w + e) * 4 + 3] >= 128) e++; rows.push_back({ x, y, e }); x = e; } }
        for (const auto& r : rows) dl->AddRectFilled(ImVec2(a.x + r[0] * px, a.y + r[1] * px), ImVec2(a.x + r[2] * px, a.y + (r[1] + 1) * px), col(0xFFFFFF, by));
    }
void App::FlowTop(ImDrawList* dl, const MenuSpace& m, const char* above, const char* title, float a) {   // a screen's name top left
        UiCaps(dl, 24 * m.s, m.P(110, 57), col(pal::textMuted, a), above, 0); UiCaps(dl, 52 * m.s, m.P(110, 102), col(0xE3E3E3, a), title, 0);
    }
void App::FlowDraw(ImDrawList* dl, float dt) {
        if (flow == TitleStep::None) return;
        flowT += dt; float a = std::min(1.f, flowT * 5); MenuSpace m = flowSpace(); const float s = m.s; ImGuiIO& io = ImGui::GetIO();
        ImVec2 mouse = m.Inv(io.MousePos); bool click = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !io.WantCaptureMouse && !optOn && !flowLeaving;
        bool moved = io.MouseDelta.x != 0 || io.MouseDelta.y != 0; if (moved) padLast = false;
        auto heading = [&](const char* title) { const float w = std::max(540.f, UiCapsWidth(44 * s, title) / s + 120); UiPlateBig(dl, m.P(960 - w * 0.5f, 66), m.P(960 + w * 0.5f, 132), title, 42 * s, s, a); };
        if (flow != TitleStep::Brightness && !titleWorldOn) UiWall(dl, 0, 0, io.DisplaySize.x, io.DisplaySize.y, flow == TitleStep::Files, a);
        switch (flow) {
        case TitleStep::Brightness: {
            dl->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, (int)(255 * a)));
            UiCaps(dl, 24 * s, m.P(960, 136), col(pal::textMuted, a), "Before you begin"); UiCaps(dl, 52 * s, m.P(960, 188), col(0xE3E3E3, a), "Adjust Brightness");
            const float b = brightnessFromSlider(flowBright); const char* pic[3] = { "crest_b1", "crest_b2", "crest_b3" }; const char* lab[3] = { "barely visible", "dim", "clearly visible" };
            for (int i = 0; i < 3; i++) {   // (as bright as the game will be: darker by the tint, brighter by drawing it over itself)
                const float cx = 960 + (i - 1) * 398.f, dim = std::min(1.f, b); const int v = (int)(255 * dim); IronMark(dl, pic[i], m.P(cx, 438), s, IM_COL32(v, v, v, (int)(255 * a)));
                if (b > 1.001f) { static const int lv[3] = { 0x0D, 0x26, 0xAC }; const float want = std::min(255.f, lv[i] * b), add = (want - lv[i]) / std::max(1.f, 255.f - lv[i]); FlowBrighter(dl, pic[i], m.P(cx, 438), s, add * a); }
                SpacedText(dl, 20 * s, m.P(cx, 584), col(0x999999, a), lab[i], 0);
            }
            SpacedText(dl, 25 * s, m.P(960, 718), col(pal::text, a), "Move the slider until the left lantern is only just visible.", 0);
            SpacedText(dl, 21 * s, m.P(960, 756), col(0x999999, a), "Teneram is meant to be dark. You can change this later in Options.", 0);
            const float x0 = 657, x1 = 1203, y = 867; UiSlider(dl, m.P(x0, y - 15), m.P(x1, y + 15), flowBright / 100.f, s, true, a);
            SpacedText(dl, 30 * s, m.P(630, y), col(0x999999, a), "-", 0); SpacedText(dl, 30 * s, m.P(1230, y), col(0x999999, a), "+", 0);
            char v[8]; std::snprintf(v, sizeof v, "%d", flowBright); SpacedText(dl, 30 * s, m.P(1310, y), col(pal::text, a), v, 0, 1);
            if ((ImGui::IsMouseDown(ImGuiMouseButton_Left) && inBox(mouse, x0 - 20, y - 30, x1 - x0 + 40, 60)) && !optOn) { int nv = std::clamp((int)std::lround((mouse.x - x0 - 9) / (x1 - x0 - 18) * 100), 0, 100); if (nv != flowBright) flowBright = nv; }
            UiKeyHints(dl, m.P(960, 1005), { { "A / D", "Adjust" }, { "Enter", "Confirm" }, { "R", "Reset" } }, s, 0.5f, a);
            break; }
        case TitleStep::Naming: {
            for (ImWchar c : io.InputQueueCharacters) if (!padLast && !flowLeaving) { std::string t = keeperNameTyped(flowName, (unsigned)c, 16); if (t != flowName) { flowName = t; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); } }
            heading("What Is Your Name, Keeper?");
            const float nw = SpacedWidth(60 * s, flowName.c_str(), 0) / s; IronBox(dl, "slot", m.P(600, 270), m.P(1320, 372), s, col(0xFFFFFF, a));
            SpacedText(dl, 60 * s, m.P(960, 318), col(0xFFFFFF, a), flowName.c_str(), 0);
            if (std::fmod(uiClock, 1.0) < 0.6) dl->AddRectFilled(m.P(960 + nw * 0.5f + 6, 294), m.P(960 + nw * 0.5f + 9, 345), col(pal::textBright, a));
            char cap[96]; std::snprintf(cap, sizeof cap, "%d of 16 letters. The people of Teneram will call you this.", (int)flowName.size());
            SpacedText(dl, 21 * s, m.P(960, 405), col(pal::textMuted, a), cap, 0);
            const float gx = 498, gy = 456, cell = 60, gap = 6;
            UiPanel(dl, m.P(gx, gy), m.P(gx + 924, gy + 4 * cell + 3 * gap + 78), s, false, a);
            for (int i = 0; i < kFlowLetterN; i++) {
                const float x = gx + 36 + (i % 13) * (cell + gap), y = gy + 39 + (i / 13) * (cell + gap); const bool on = padLast && i == flowGrid, over = !padLast && inBox(mouse, x, y, cell, cell);
                IronBox(dl, on || over ? "slot_on" : "slot_full", m.P(x, y), m.P(x + cell, y + cell), s, col(0xFFFFFF, a));
                char l[2] = { kFlowLetters[i], 0 }; SpacedText(dl, 30 * s, m.P(x + cell * 0.5f, y + cell * 0.5f - 1), col(on || over ? 0xFFFFFF : pal::text, a), l, 0);
                if (over && click) { flowName = keeperNameTyped(flowName, (unsigned char)kFlowLetters[i], 16); UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); }
            }
            const char* bt[4] = { "Space", "Delete", "Random name", "Confirm" }; float bw[4], tot = 3 * 21;
            for (int i = 0; i < 4; i++) { bw[i] = std::ceil((UiCapsWidth(26 * s, bt[i]) / s + 84) / 3) * 3; tot += bw[i]; }
            float bx = std::round((960 - tot * 0.5f) / 3) * 3; const float by = 834;
            for (int i = 0; i < 4; i++) {
                const bool on = padLast && flowGrid == kFlowLetterN + i, over = !padLast && inBox(mouse, bx, by, bw[i], 60);
                UiButton(dl, m.P(bx, by), m.P(bx + bw[i], by + 60), on || over || (i == 3 && !padLast), bt[i], 26 * s, s, a);
                if (over && click) { flowGrid = kFlowLetterN + i; bool was = padLast; padLast = true; FlowKey(VK_RETURN, false); padLast = was; }
                bx += bw[i] + 21;
            }
            UiKeyHints(dl, m.P(960, 1005), { { "Keyboard", "Type the name" }, { "Stick", "Pick letters on a controller" }, { "Enter", "Confirm" }, { "Esc", "Back" } }, s, 0.5f, a);
            break; }
        case TitleStep::Difficulty: DifficultyDraw(dl, m, dt, a, mouse, click); break;
        case TitleStep::Creator: CreatorDraw(dl, m, dt, a, mouse, click, moved); break;
        case TitleStep::Files: {
            heading("Choose a Journey");
            headWant.clear(); for (int i = 0; i < kSaveSlots; i++) { HeadShot hs; hs.look.parse(flowSaves[i].look); hs.yaw = -0.42f; headWant.push_back(hs); } headOn = true;
            const int64_t now = (int64_t)std::time(nullptr); std::tm lt{}; std::time_t tn = (std::time_t)now;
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
                const bool tall = flowSaves[i].used; const float x = 360, w = 1200, h = tall ? 228.f : 168.f; float y = 204; for (int k = 0; k < i; k++) y += (flowSaves[k].used ? 228.f : 168.f) + 36; const bool on = i == flowFile; const SaveGame& g = flowSaves[i];
                if (!padLast && inBox(mouse, x, y, w, h)) { if (moved && flowFile != i) { flowFile = i; flowDeleteAsk = -1; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); } if (click) { flowFile = i; FlowKey(VK_RETURN, false); return; } }
                if (!g.used) { IronBox(dl, "slab", m.P(x, y), m.P(x + w, y + h), s, col(0xFFFFFF, a)); if (on) { const float px = bigPixelOf(s); const ImVec2 q0 = m.P(x, y), q1 = m.P(x + w, y + h); UiSquare(dl, ImVec2(q0.x - 3 * px, q0.y - 3 * px), ImVec2(q1.x + 3 * px, q1.y + 3 * px), px, col(pal::textBright, a)); } SpacedText(dl, 28 * s, m.P(x + w * 0.5f, y + h * 0.5f), col(on ? pal::text : pal::textMuted, a), "Empty. A new journey begins here.", 0); continue; }
                UiPanel(dl, m.P(x, y), m.P(x + w, y + h), s, on, a); const int br = on ? 255 : 190; const ImU32 lit = IM_COL32(br, br, br, (int)(255 * a));
                IronBox(dl, "slot_full", m.P(x + 42, y + 42), m.P(x + 186, y + 186), s, col(0xFFFFFF, a));
                if (headSRV && headN >= kSaveSlots && !game.player.bodyModel.empty()) dl->AddImage((ImTextureID)(intptr_t)headSRV.Get(), m.P(x + 51, y + 51), m.P(x + 177, y + 177), ImVec2((float)i / headN, 0), ImVec2((i + 1.f) / headN, 1), lit);   // (his face)
                else IronMark(dl, "crest_small", m.P(x + 114, y + 114), s, lit);
                if (flowSavePics[i].srv) dl->AddImage((ImTextureID)(intptr_t)flowSavePics[i].srv.Get(), m.P(x + 204, y + 42), m.P(x + 400, y + 186), ImVec2(0.06f, 0), ImVec2(0.94f, 1), lit); else dl->AddRectFilled(m.P(x + 204, y + 42), m.P(x + 400, y + 186), col(0x0C0C0E, a));
                IronBox(dl, "frame_thin", m.P(x + 198, y + 36), m.P(x + 406, y + 192), s, col(0xFFFFFF, a));
                const float tx = x + 444, R = x + w - 46; auto left = [&](float yy, float size, uint32_t c, const std::string& t, bool caps, float room) { const float tw = (caps ? UiCapsWidth(size * s, t.c_str()) : SpacedWidth(size * s, t.c_str(), 0)) / s, z = size * s * std::min(1.f, room / std::max(1.f, tw)); if (caps) UiCaps(dl, z, m.P(tx, y + yy), col(c, a), t.c_str(), 0); else SpacedText(dl, z, m.P(tx, y + yy), col(c, a), t.c_str(), 0, 0); };
                left(69, 42, pal::textBright, g.hero, true, 440);
                left(117, 25, pal::text, (g.talent.empty() ? std::string("Keeper") : g.talent) + ", " + (skillWeb.on() ? std::to_string(g.level) + (g.level == 1 ? " skill lit" : " skills lit") : "level " + std::to_string(g.level)), false, 440);
                if (g.fallen) left(157, 24, pal::worse, "Fallen: " + (g.fell.empty() ? std::string("died") : g.fell) + ". This journey is over.", false, 700); else left(157, 24, pal::textMuted, g.region + (g.questOn && !g.questName.empty() ? ", " + g.questName : ""), false, 700);
                SpacedText(dl, 25 * s, m.P(R, y + 68), col(pal::text, a), playedText(g.played).c_str(), 0, 1);
                SpacedText(dl, 22 * s, m.P(R, y + 104), col(pal::textMuted, a), savedWhenText(g.savedAt, now, off).c_str(), 0, 1);
                if (g.difficulty != kNormal && flowDeleteAsk != i) SpacedText(dl, 20 * s, m.P(R, y + 134), col(pal::textMuted, a), difficulty(g.difficulty).name, 0, 1);
                if (flowDeleteAsk == i) SpacedText(dl, 21 * s, m.P(R, y + 134), col(pal::worse, a), "X again deletes this journey", 0, 1);
            }
            UiKeyHints(dl, m.P(960, 1020), { { "Enter", flowSaves[flowFile].fallen ? "(over)" : flowSaves[flowFile].used ? "Continue this journey" : "Begin a new journey" }, { "X", "Delete" }, { "Esc", "Back" } }, s, 0.5f, a);
            break; }
        default: break;
        }
    }

// ---------------------------------------------------------------- the loading screen: the dark wall, the region and a tip bottom left, the crest breathing bottom right
void App::DrawLoadingLook(ImDrawList* dl, float vx0, float vy0, float cw0, float ch0) {
        UiWall(dl, vx0, vy0, cw0, ch0, true); { const float e = ch0 * 0.45f; const ImU32 d = IM_COL32(0, 0, 0, 170), z = IM_COL32(0, 0, 0, 0); dl->AddRectFilled(ImVec2(vx0, vy0), ImVec2(vx0 + cw0, vy0 + ch0), IM_COL32(0, 0, 0, 70)); dl->AddRectFilledMultiColor(ImVec2(vx0, vy0 + ch0 - e), ImVec2(vx0 + cw0, vy0 + ch0), z, z, d, d); }   // (the wall, darker toward the bottom)
        MenuSpace m; m.s = ch0 / 1080.f; m.ox = vx0 + (cw0 - 1920 * m.s) * 0.5f; m.oy = vy0; const float s = m.s;
        const std::string region = RegionName(); UiCaps(dl, 38 * s, m.P(108, 863), col(pal::textBright), region.c_str(), 0); UiRule(dl, m.P(108, 894), 240 * s, s);
        if (loadTips.empty()) {   // the project's tips.txt (a tip a line), else a few to start from
            std::string d; if (!projectDir.empty() && vfsRead(projectDir + "/tips.txt", d)) { std::istringstream ls(d); std::string l; while (std::getline(ls, l)) { while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); if (!l.empty() && l[0] != '#') loadTips.push_back(l); } }
            if (loadTips.empty()) loadTips = { "Light a shrine before you rest. The fog does not come into a circle of fire, but it waits just outside.", "A shield held up costs stamina to keep; let it down to breathe.", "Stunned foes can be finished. Walk up close and strike." };
            loadTip = (int)(GetTickCount64() / 1000 % loadTips.size());
        }
        { float ly = 934; for (const std::string& l : UiWrap(loadTips[std::clamp(loadTip, 0, (int)loadTips.size() - 1)], 27 * s, 860 * s)) { SpacedText(dl, 27 * s, m.P(108, ly), col(pal::text), l.c_str(), 0, 0); ly += 36; } }
        const float g = 0.72f + 0.28f * (float)std::sin(uiClock * 1.6); UiLantern(dl, m.P(1674, 852), "crest", s, g); UiCaps(dl, 26 * s, m.P(1674, 987), col(pal::textMuted), "Loading");
        const float fr = std::clamp(loadShown, 0.f, 1.f), px = bigPixelOf(s); { const ImVec2 q = m.P(1530, 1014); dl->AddRectFilled(q, ImVec2(q.x + 288 * s, q.y + 2 * px), col(0x0C0C0E)); dl->AddRectFilled(q, ImVec2(q.x + std::round(288 * s * fr / px) * px, q.y + 2 * px), col(pal::text)); }   // (how far it is)
    }
