// app_quests.cpp : part of App (app.h) - the game's quests: the book (the project's quests.txt, the Quests window), the journey's log
// (events start quests and move them on), the HUD's tracked quest, and the menu's Quests tab (Lorey's Quests.dc.html).
#include "app.h"
#include "uikit.h"
#include <sstream>
using namespace uik;

void App::LoadQuests() {
        questBook = QuestBook{};
        if (projectDir.empty() || !questBook.load(projectDir + "/quests.txt")) questBook = QuestBook::examples();   // (a new project: Lorey's examples)
    }
void App::SaveQuests() { if (!projectDir.empty() && !questBook.save(projectDir + "/quests.txt")) Toast("Couldn't save quests.txt"); }
void App::QuestSync() {   // what the HUD shows: the tracked quest
        QuestNow q; q.on = questLog.shown(questBook, q.name, q.objective, q.marker); quest = q;
    }
void App::QuestReward(const QuestDef& d) {
        bag.xp += d.xp; bag.gold += d.gold;
        if (!d.item.empty()) if (const ItemDef* it = items.find(d.item)) { int left = bag.give(items, it->id, std::max(1, d.itemCount)); if (left > 0) Toast("No room in the pack: the " + it->name + " waits until there is"); }
        if (d.xp > 0 || d.gold > 0) Toast((d.xp > 0 ? "+" + std::to_string(d.xp) + " XP" : std::string()) + (d.xp > 0 && d.gold > 0 ? ", " : "") + (d.gold > 0 ? "+" + std::to_string(d.gold) + " gold" : std::string()));
    }

// ---------------------------------------------------------------- the Quests tab
std::vector<std::string> App::MenuQuestOrder() {
        std::vector<std::string> v;
        for (int pass = 0; pass < 3; pass++) for (const QuestState& q : questLog.quests) {
            const QuestDef* d = questBook.find(q.id); bool main = d && d->main;
            if ((pass == 0 && !q.done && main) || (pass == 1 && !q.done && !main) || (pass == 2 && q.done)) v.push_back(q.id);
        }
        return v;
    }
void App::MenuQuests(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click) {
        const float s = m.s; std::vector<std::string> order = MenuQuestOrder();
        menuQuest = order.empty() ? 0 : std::clamp(menuQuest, 0, (int)order.size() - 1);
        // ---- the list: the main quest, the ones along the way, the done ones
        UiPanel(dl, m.P(72, 162), m.P(632, 1008), s); UiTitle(dl, m.P(108, 147), "Quests", s);
        {   // (more than fit: the list follows the chosen one)
            float all = 0; for (int pass = 0; pass < 3; pass++) { int n = 0; for (const std::string& id : order) { const QuestState* q = questLog.find(id); const QuestDef* d = questBook.find(id); const bool main = d && d->main; n += (pass == 0 && !q->done && main) || (pass == 1 && !q->done && !main) || (pass == 2 && q->done); } if (n || !pass) all += 63 + std::max(n, 1) * 63.f + 24; }
            const float over = std::max(0.f, all - 760); menuQuestScroll = order.size() > 1 ? std::round(over * menuQuest / (order.size() - 1) / 3) * 3 : 0;
        }
        dl->PushClipRect(m.P(72, 204), m.P(632, 990), true);
        float y = 219 - menuQuestScroll; int row = 0;
        for (int pass = 0; pass < 3; pass++) {
            int n = 0; for (const std::string& id : order) { const QuestState* q = questLog.find(id); const QuestDef* d = questBook.find(id); const bool main = d && d->main; n += (pass == 0 && !q->done && main) || (pass == 1 && !q->done && !main) || (pass == 2 && q->done); }
            if (!n && pass != 0) continue;
            UiCaps(dl, 24 * s, m.P(114, y + 30), col(pal::textMuted), pass == 0 ? "Main" : pass == 1 ? "Along the way" : "Done", 0); y += 51;
            if (!n) { SpacedText(dl, 21 * s, m.P(114, y + 27), col(pal::textMuted), "No main quest yet", 0, 0); y += 63; }
            for (int k = 0; k < n; k++, row++, y += 63) {
                const QuestState* q = questLog.find(order[row]); const bool sel = row == menuQuest;
                if (inRectM(mouse, 108, y, 488, 57) && mouse.y > 204 && mouse.y < 990 && menuMouse && click) { menuQuest = row; click = false; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
                IronBox(dl, sel ? "slot_on" : pass == 2 ? "slot" : "slot_full", m.P(108, y), m.P(596, y + 57), s);
                const char* tag = q->done ? nullptr : questLog.tracked == q->id ? "followed" : !q->seen ? "new" : nullptr; const float tagW = tag ? SpacedWidth(20 * s, tag, 0) / s + 18 : pass == 2 ? 48.f : 0.f;
                const std::string t = questLog.title(questBook, *q); const float tw = SpacedWidth(25 * s, t.c_str(), 0) / s, room = 440 - tagW; SpacedText(dl, 25 * s * std::min(1.f, room / std::max(1.f, tw)), m.P(132, y + 27), col(sel ? pal::textBright : pass == 2 ? 0x8B867B : pal::text), t.c_str(), 0, 0);
                if (tag) SpacedText(dl, 20 * s, m.P(576, y + 27), col(pal::textBright), tag, 0, 1); else if (pass == 2) IronMark(dl, "mark_done", m.P(562, y + 28), s);
            }
            y += 24;
        }
        if (order.empty()) SpacedText(dl, 21 * s, m.P(114, y + 10), col(pal::textMuted), "Quests you are given show up here.", 0, 0);
        dl->PopClipRect();
        // ---- the chosen quest, written on parchment
        UiPanel(dl, m.P(672, 162), m.P(1848, 1008), s); IronPic(dl, "paper", m.P(720, 216), m.P(1800, 954));
        const ImU32 ink = col(pal::paperInk), faded = col(pal::paperMuted), past = col(0x8A7048);
        if (order.empty()) { UiCaps(dl, 34 * s, m.P(1260, 580), faded, "Nothing written yet"); return; }
        QuestState* q = questLog.find(order[menuQuest]); const QuestDef* d = questBook.find(q->id);
        q->seen = true;
        const float x0 = 780, wide = 960; const std::string title = questLog.title(questBook, *q); float cy = 289;
        { const float tw = UiCapsWidth(46 * s, title.c_str()) / s; UiCaps(dl, 46 * s * std::min(1.f, wide / std::max(1.f, tw)), m.P(x0, cy), ink, title.c_str(), 0); }
        dl->AddRectFilled(m.P(x0, 324), m.P(x0 + wide, 327), faded); cy = 366;
        if (d && d->main && !d->chapter.empty()) { UiCaps(dl, 24 * s, m.P(x0, cy), faded, d->chapter.c_str(), 0); cy += 36; }
        std::vector<std::pair<std::string, int>> objs;   // text, 0 done / 1 now / 2 later / 3 hidden
        if (d && !d->objectives.empty()) {
            for (int i = 0; i < (int)d->objectives.size(); i++) {
                const int st = q->done || i < q->step ? 0 : i == q->step ? 1 : 2; const QuestObjective& o = d->objectives[i];
                if (o.hidden && st == 2) { objs.push_back({ "Hidden until you get there", 3 }); continue; }
                objs.push_back({ st == 1 && !q->objective.empty() ? q->objective : o.text, st });
            }
        } else objs.push_back({ q->objective.empty() ? std::string("Done") : q->objective, q->done ? 0 : 1 });
        const bool pays = d && (d->xp > 0 || d->gold > 0 || !d->item.empty() || !d->rewardNote.empty());
        // (all of it on the page: a long story is written a little smaller)
        const std::string story = d ? d->story : std::string(); float size = 28; std::vector<std::string> lines; const float room = 850 - cy - (float)objs.size() * 46 - (pays ? 92 : 0) - 24;
        for (; size > 17; size -= 1) { lines = story.empty() ? std::vector<std::string>() : UiWrap(story, size * s, wide * s); if ((float)lines.size() * size * 1.32f <= room) break; }
        for (const std::string& l : lines) { SpacedText(dl, size * s, m.P(x0, cy), ink, l.c_str(), 0, 0); cy += size * 1.32f; }
        cy += 24;
        for (const auto& o : objs) {
            IronMark(dl, o.second == 0 ? "mark_done" : o.second == 1 ? "mark_quest" : "mark_todo", m.P(x0 + 16, cy + 2), s, o.second > 1 ? IM_COL32(255, 255, 255, 120) : IM_COL32_WHITE);
            const float tw = SpacedWidth(27 * s, o.first.c_str(), 0) / s; SpacedText(dl, 27 * s * std::min(1.f, (wide - 48) / std::max(1.f, tw)), m.P(x0 + 48, cy), o.second == 1 ? ink : o.second == 0 ? past : faded, o.first.c_str(), 0, 0); cy += 46;
        }
        if (pays) {
            cy += 10; UiCaps(dl, 26 * s, m.P(x0, cy), faded, "What waits there", 0); cy += 40; float rx = x0; const char* sep = "";
            auto word = [&](const std::string& t) { const std::string w = std::string(sep) + t; SpacedText(dl, 27 * s, m.P(rx, cy), ink, w.c_str(), 0, 0); rx += SpacedWidth(27 * s, w.c_str(), 0) / s; sep = ", "; };
            if (d->xp > 0 && !skillWeb.on()) word(std::to_string(d->xp) + " XP"); if (d->gold > 0) word(std::to_string(d->gold) + (skillWeb.on() ? " Lumen" : " gold"));
            if (!d->item.empty()) if (const ItemDef* it = items.find(d->item)) word((d->itemCount > 1 ? std::to_string(d->itemCount) + " x " : std::string()) + it->name);
            if (!d->rewardNote.empty()) { if (rx > x0) sep = ""; if (rx > x0) rx += 10; word(d->rewardNote); }
        }
        if (!q->done) {   // the keys
            float kx = x0; auto key = [&](const char* k, const char* t) { kx += UiKeyCap(dl, m.P(kx, 888), k, s) / s + 14; SpacedText(dl, 24 * s, m.P(kx, 887), ink, t, 0, 0); kx += SpacedWidth(24 * s, t, 0) / s + 42; };
            key("F", questLog.tracked == q->id ? "You follow this one" : "Follow this one"); key("M", "Show on the map");
        }
    }

// ---------------------------------------------------------------- the Quests window (Game > Quests)
void App::QuestsWindow() {
        if (!questsWin) return;
        const ImGuiViewport* mv = ImGui::GetMainViewport();
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.55f, mv->WorkSize.y * 0.72f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (!ImGui::Begin("Quests", &questsWin)) { ImGui::End(); return; }
        bool ch = false; float ui = settings.uiScale;
        ImGui::BeginChild("##qlist", ImVec2(230 * ui, 0), ImGuiChildFlags_Borders);
        if (ImGui::Button("New quest")) { QuestDef d; d.name = "New quest"; d.id = questBook.uniqueId(d.name); d.objectives.push_back({ "What to do", "", false }); questBook.defs.push_back(d); questsSel = (int)questBook.defs.size() - 1; ch = true; }
        ImGui::SameLine(); ImGui::BeginDisabled(questsSel < 0 || questsSel >= (int)questBook.defs.size());
        if (ImGui::Button("Delete")) { questBook.defs.erase(questBook.defs.begin() + questsSel); questsSel = std::min(questsSel, (int)questBook.defs.size() - 1); ch = true; }
        ImGui::EndDisabled(); ImGui::Separator();
        for (int i = 0; i < (int)questBook.defs.size(); i++) { const QuestDef& d = questBook.defs[i]; ImGui::PushID(i); if (ImGui::Selectable(((d.main ? "* " : "  ") + d.name).c_str(), i == questsSel)) questsSel = i; ImGui::PopID(); }
        ImGui::EndChild(); ImGui::SameLine();
        ImGui::BeginChild("##qedit", ImVec2(0, 0));
        if (questsSel >= 0 && questsSel < (int)questBook.defs.size()) {
            QuestDef& d = questBook.defs[questsSel];
            auto prop = [&](const char* l) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l); ImGui::SameLine(160 * ui); ImGui::SetNextItemWidth(-1); };
            prop("Name"); ch |= ImGui::InputText("##qname", &d.name);
            prop("Id"); ImGui::TextDisabled("%s", d.id.c_str()); ImGui::SameLine(); if (ImGui::SmallButton("From the name")) { d.id.clear(); d.id = questBook.uniqueId(d.name); ch = true; }
            prop("Main quest"); ch |= ImGui::Checkbox("##qmain", &d.main);
            if (d.main) { prop("Chapter"); ch |= ImGui::InputTextWithHint("##qch", "Chapter I", &d.chapter); }
            prop("Starts with a new game"); ch |= ImGui::Checkbox("##qstart", &d.startsNewGame);
            prop("Story"); ch |= ImGui::InputTextMultiline("##qstory", &d.story, ImVec2(-1, ImGui::GetTextLineHeight() * 5));
            ImGui::SeparatorText("Objectives (one after another)");
            int drop = -1, up = -1;
            for (int i = 0; i < (int)d.objectives.size(); i++) {
                QuestObjective& o = d.objectives[i]; ImGui::PushID(100 + i);
                ImGui::AlignTextToFramePadding(); ImGui::TextDisabled("%d", i + 1); ImGui::SameLine();
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f); ch |= ImGui::InputText("##ot", &o.text);
                ImGui::SameLine(); ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.45f); ch |= ImGui::InputTextWithHint("##om", "marker: an object's name", &o.marker);
                ImGui::SameLine(); ch |= ImGui::Checkbox("hidden", &o.hidden); if (ImGui::IsItemHovered()) ImGui::SetTooltip("\"Hidden until you get there\" until it is the objective");
                ImGui::SameLine(); ImGui::BeginDisabled(i == 0); if (ImGui::ArrowButton("##up", ImGuiDir_Up)) up = i; ImGui::EndDisabled();
                ImGui::SameLine(); if (ImGui::SmallButton("x")) drop = i;
                ImGui::PopID();
            }
            if (drop >= 0) { d.objectives.erase(d.objectives.begin() + drop); ch = true; }
            if (up > 0) { std::swap(d.objectives[up], d.objectives[up - 1]); ch = true; }
            if (ImGui::Button("Add an objective")) { d.objectives.push_back({ "What to do", "", false }); ch = true; }
            ImGui::TextDisabled("Events: \"set the quest\" starts it, \"move the quest on\" marks the objective done, the last one finishes it.");
            ImGui::SeparatorText("Reward");
            prop("XP"); if (ImGui::InputInt("##qxp", &d.xp)) { d.xp = std::max(0, d.xp); ch = true; }
            prop("Gold"); if (ImGui::InputInt("##qgold", &d.gold)) { d.gold = std::max(0, d.gold); ch = true; }
            const ItemDef* it = items.find(d.item);
            prop("An item"); if (ImGui::BeginCombo("##qitem", it ? it->name.c_str() : "(none)")) { if (ImGui::Selectable("(none)", !it)) { d.item.clear(); ch = true; } for (const ItemDef& x : items.defs) if (ImGui::Selectable(x.name.c_str(), &x == it)) { d.item = x.id; ch = true; } ImGui::EndCombo(); }
            if (it) { prop("How many"); if (ImGui::SliderInt("##qitn", &d.itemCount, 1, 99)) ch = true; }
            prop("A line after it"); ch |= ImGui::InputTextWithHint("##qnote", "and something the keeper left behind", &d.rewardNote);
        }
        ImGui::EndChild();
        if (ch) SaveQuests();
        ImGui::End();
    }
