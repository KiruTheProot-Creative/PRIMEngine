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
static void struck(App* a, ImDrawList* dl, float size, ImVec2 at, ImU32 c, const char* t, float track) {   // left-aligned text with a line through it
    a->SpacedText(dl, size, at, c, t, track, 0); float w = a->SpacedWidth(size, t, track); dl->AddLine(ImVec2(at.x, at.y + size * 0.05f), ImVec2(at.x + w, at.y + size * 0.05f), c, std::max(1.f, size / 18));
}
static std::vector<std::string> wrapWords(App* a, const std::string& text, float size, float width) {
    std::vector<std::string> out; std::istringstream ps(text); std::string para;
    while (std::getline(ps, para)) {
        std::istringstream ws(para); std::string w, line;
        while (ws >> w) { std::string t = line.empty() ? w : line + " " + w; if (a->SpacedWidth(size, t.c_str(), 0.01f) > width && !line.empty()) { out.push_back(line); line = w; } else line = t; }
        out.push_back(line);
    }
    return out;
}

void App::MenuQuests(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click) {
        const float s = m.s; std::vector<std::string> order = MenuQuestOrder();
        menuQuest = order.empty() ? 0 : std::clamp(menuQuest, 0, (int)order.size() - 1);
        // ---- the list: MAIN QUEST, SIDE QUESTS, DONE
        UiPanel(dl, m.P(72, 148), m.P(632, 998), s);
        dl->PushClipRect(m.P(72, 160), m.P(632, 990), true);
        float y = 174; int row = 0;
        auto heading = [&](const char* t) { UiPlate(dl, m.P(102, y + 20), t, s); y += 40 + 10; };
        for (int pass = 0; pass < 3; pass++) {
            int n = 0; for (const std::string& id : order) { const QuestState* q = questLog.find(id); const QuestDef* d = questBook.find(id); bool main = d && d->main; n += (pass == 0 && !q->done && main) || (pass == 1 && !q->done && !main) || (pass == 2 && q->done); }
            if (!n && pass != 0) continue;
            if (pass > 0) y += 20;
            heading(pass == 0 ? "MAIN QUEST" : pass == 1 ? "SIDE QUESTS" : "DONE");
            if (!n) { SpacedText(dl, 19 * s, m.P(102, y + 26), col(pal::textMuted), "No main quest yet", 0.02f, 0); y += 52; }
            for (int k = 0; k < n; k++, row++) {
                const QuestState* q = questLog.find(order[row]); bool sel = row == menuQuest, main = pass == 0; float h = main ? 54.f : 52.f;
                if (inRectM(mouse, 72, y, 560, h) && menuMouse) { if (click) { menuQuest = row; click = false; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); } }
                if (sel) { dl->AddRectFilled(m.P(72, y), m.P(632, y + h), col(0xA9A9A9, 0.13f)); dl->AddRectFilled(m.P(72, y), m.P(75, y + h), col(pal::textBright)); }
                else if (!main) dl->AddLine(m.P(72, y), m.P(632, y), col(0xA9A9A9, 0.1f), 1);
                std::string t = questLog.title(questBook, *q);
                SpacedText(dl, 21 * s, m.P(102, y + h * 0.5f), col(pass == 2 ? pal::textMuted : main ? pal::textBright : pal::text), t.c_str(), main ? 0.03f : 0.01f, 0);
                const char* tag = !q->done && questLog.tracked == q->id ? "tracked" : !q->seen && !q->done ? "new" : nullptr;
                if (tag) SpacedText(dl, 17 * s, m.P(602, y + h * 0.5f), col(0xD2D2D2), tag, 0.02f, 1);
                y += h;
            }
        }
        if (order.empty()) SpacedText(dl, 19 * s, m.P(102, y + 10), col(pal::textMuted), "Quests you are given show up here.", 0.02f, 0);
        dl->PopClipRect();
        // ---- the chosen quest
        UiPanel(dl, m.P(672, 148), m.P(1848, 998), s);
        if (order.empty()) { UiCrest(dl, m.P(1260, 573), 120 * s, col(pal::crest, 0.12f)); return; }
        QuestState* q = questLog.find(order[menuQuest]); const QuestDef* d = questBook.find(q->id);
        q->seen = true;
        const float x0 = 732; float cy = 192 + 9;
        std::string kind = d && d->main ? "MAIN QUEST" : "SIDE QUEST"; if (d && d->main && !d->chapter.empty()) { std::string c = d->chapter; for (char& ch : c) ch = (char)std::toupper((unsigned char)ch); kind += "  -  " + c; }
        if (q->done) kind += "  -  DONE";
        SpacedText(dl, 14 * s, m.P(x0, cy), col(pal::textMuted), kind.c_str(), 0.24f, 0);
        std::string title = questLog.title(questBook, *q); cy += 48;
        SpacedText(dl, 46 * s, m.P(x0, cy), col(pal::textBright), title.c_str(), 0.02f, 0); cy += 50;
        dl->AddLine(m.P(x0, cy), m.P(x0 + 90, cy), col(pal::line), 1); cy += 22 + 17;
        if (d && !d->story.empty()) for (const std::string& l : wrapWords(this, d->story, 23 * s, 900 * s)) { SpacedText(dl, 23 * s, m.P(x0, cy), col(pal::text), l.c_str(), 0.01f, 0); cy += 34.5f; }
        cy += 38 - 17 + 7;
        SpacedText(dl, 14 * s, m.P(x0, cy), col(pal::textMuted), "OBJECTIVES", 0.22f, 0); cy += 14 + 22;
        std::vector<std::pair<std::string, int>> objs;   // text, 0 done / 1 now / 2 later / 3 hidden
        if (d && !d->objectives.empty()) {
            for (int i = 0; i < (int)d->objectives.size(); i++) {
                int st = q->done || i < q->step ? 0 : i == q->step ? 1 : 2; const QuestObjective& o = d->objectives[i];
                std::string t = st == 1 && !q->objective.empty() ? q->objective : o.text;
                if (o.hidden && st == 2) { objs.push_back({ "Hidden until you get there", 3 }); continue; }
                objs.push_back({ t, st });
            }
        } else objs.push_back({ q->objective.empty() ? std::string("Done") : q->objective, q->done ? 0 : 1 });
        V3 qp; bool marker = !q->done && questLog.tracked == q->id && QuestMarkerPos(qp);
        for (auto& o : objs) {
            ImVec2 dc = m.P(x0 + 7, cy);
            if (o.second == 0) { UiDiamond(dl, dc, 7 * s, col(pal::textMuted)); struck(this, dl, 22 * s, m.P(x0 + 28, cy), col(pal::textMuted), o.first.c_str(), 0.01f); }
            else if (o.second == 1) {
                UiDiamond(dl, dc, 7 * s, 0, col(pal::textBright), 1.4f * s); SpacedText(dl, 22 * s, m.P(x0 + 28, cy), col(pal::textBright), o.first.c_str(), 0.01f, 0);
                if (marker) { char t[32]; std::snprintf(t, sizeof t, "%.0f m", std::sqrt((qp.x - player.feet.x) * (qp.x - player.feet.x) + (qp.z - player.feet.z) * (qp.z - player.feet.z))); SpacedText(dl, 18 * s, m.P(x0 + 28 + SpacedWidth(22 * s, o.first.c_str(), 0.01f) / s + 8, cy + 1), col(pal::textMuted), t, 0.02f, 0); }
            }
            else { UiDiamond(dl, dc, 7 * s, 0, col(pal::textMuted), 1.f * s); SpacedText(dl, 22 * s, m.P(x0 + 28, cy), col(pal::textMuted), o.first.c_str(), 0.01f, 0); }
            cy += 30 + 14;
        }
        if (d && (d->xp > 0 || d->gold > 0 || !d->item.empty() || !d->rewardNote.empty())) {
            cy += 38 - 14;
            SpacedText(dl, 14 * s, m.P(x0, cy), col(pal::textMuted), "REWARD", 0.22f, 0); cy += 14 + 22;
            float rx = x0;
            if (d->xp > 0) { std::string t = std::to_string(d->xp) + " XP"; SpacedText(dl, 21 * s, m.P(rx, cy), col(pal::text), t.c_str(), 0.02f, 0); rx += SpacedWidth(21 * s, t.c_str(), 0.02f) / s + 34; }
            if (d->gold > 0) { dl->AddCircle(m.P(rx + 8, cy), 6.5f * s, col(0xBCA86E), 20, 1.6f * s); dl->AddCircleFilled(m.P(rx + 8, cy), 2.2f * s, col(0xBCA86E)); std::string t = std::to_string(d->gold) + " gold"; SpacedText(dl, 21 * s, m.P(rx + 24, cy), col(pal::text), t.c_str(), 0.02f, 0); rx += 24 + SpacedWidth(21 * s, t.c_str(), 0.02f) / s + 34; }
            if (!d->item.empty()) if (const ItemDef* it = items.find(d->item)) { std::string t = (d->itemCount > 1 ? std::to_string(d->itemCount) + " x " : std::string()) + it->name; MenuItemIcon(dl, *it, m.P(rx, cy - 13), m.P(rx + 26, cy + 13)); SpacedText(dl, 21 * s, m.P(rx + 32, cy), col(pal::text), t.c_str(), 0.02f, 0); rx += 32 + SpacedWidth(21 * s, t.c_str(), 0.02f) / s + 34; }
            if (!d->rewardNote.empty()) SpacedText(dl, 21 * s, m.P(rx, cy), col(pal::metalHi), d->rewardNote.c_str(), 0.02f, 0);
        }
        if (!q->done) {   // the keys
            float kx = x0; const char* tr = questLog.tracked == q->id ? "Tracked" : "Track this quest";
            float kw = UiKeyCap(dl, m.P(kx, 946), "F", s, 15) / s; SpacedText(dl, 19 * s, m.P(kx + kw + 8, 946), col(pal::text), tr, 0.02f, 0); kx += kw + 8 + SpacedWidth(19 * s, tr, 0.02f) / s + 30;
            kw = UiKeyCap(dl, m.P(kx, 946), "M", s, 15) / s; SpacedText(dl, 19 * s, m.P(kx + kw + 8, 946), col(pal::text), "Show on map", 0.02f, 0);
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
