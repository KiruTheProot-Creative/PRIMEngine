// app_talk.cpp : part of App (app.h) - talking to NPCs (talk.h; the designer's dialogue boxes, 2026-12-17): TALK in front of someone,
// their line in the box (typing, pages, NEXT), answers that start or tick off a quest; who has been met is saved with the game
#include "app.h"

void App::QuestStartBy(const std::string& id, const std::string& objective) {
        if (questLog.set(questBook, id, objective)) { const QuestDef* qd = questBook.find(id); Toast("New quest: " + (qd ? qd->name : id)); }
        QuestSync();
    }
void App::QuestNextBy(const std::string& id) {
        const QuestState* q = questLog.find(id);
        if (q && !q->done) { bool fin = questLog.next(questBook, id); const QuestDef* qd = questBook.find(id); Toast((fin ? "Quest done: " : "Quest updated: ") + questLog.title(questBook, *questLog.find(id))); if (fin && qd) QuestReward(*qd); }
        QuestSync();
    }

float App::TalkTextWidth(const std::string& s, bool key) const {   // (1080p pixels: the game font at 40 px; a key word drawn twice, 1 px apart)
        ImFont* f = fontGame ? fontGame : ImGui::GetFont();
        if (!f) { float n = 0; for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++; return n * 20 + (key ? 1 : 0); }
        return f->CalcTextSizeA(40.f, FLT_MAX, 0, s.c_str(), s.c_str() + s.size()).x + (key ? 1.f : 0.f);
    }

int App::NpcTalkInReach() const {   // the NPC in front of him (2 blocks, within 60 degrees of where he faces) with something to say now
        if (!playMode || talk.on || menuOn || paused || heroResting || heroLedge || heroSwim || !player.onGround) return -1;
        V3 fwd{ std::sin(heroYaw), 0, std::cos(heroYaw) }; int best = -1; double bd = 1e9; int minute = NpcMinuteNow();
        for (size_t i = 0; i < npcRt.size() && i < npcs.npcs.size(); i++) {
            const NpcRt& r = npcRt[i]; if (!r.placed || r.at.lying) continue;   // (asleep in bed: not now)
            V3 d = r.pos - player.feet; if (std::fabs(d.y) > 1.5) continue;
            double h = std::sqrt(d.x * d.x + d.z * d.z); if (h > 2.0 || h >= bd) continue;
            if (h > 0.05 && (d.x * fwd.x + d.z * fwd.z) / h < 0.5) continue;   // (cos 60)
            const NpcDef& n = npcs.npcs[i]; auto ls = npcLastSaid.find(n.id);
            if (npcPickLine(n, minute, questLog, npcMet.count(n.id) > 0, ls == npcLastSaid.end() ? -1 : ls->second) < 0) continue;
            best = (int)i; bd = h;
        }
        return best;
    }

void App::TalkStart(int i) {
        if (i < 0 || i >= (int)npcs.npcs.size() || i >= (int)npcRt.size()) return;
        const NpcDef& n = npcs.npcs[i]; auto ls = npcLastSaid.find(n.id);
        int ln = npcPickLine(n, NpcMinuteNow(), questLog, npcMet.count(n.id) > 0, ls == npcLastSaid.end() ? -1 : ls->second); if (ln < 0) return;
        float fade = talk.fade; talk = TalkState{}; talk.fade = fade;
        talk.on = true; talk.npc = i; talk.line = ln; npcMet.insert(n.id); npcLastSaid[n.id] = ln;
        player.vel.x = player.vel.z = 0;   // (he stops where he stands)
        TalkSay(n.lines[ln].text);
    }

void App::TalkSay(const std::string& text) {
        talk.pages = talkLayout(text, [this](const std::string& s, bool key) { return TalkTextWidth(s, key); }, 1260.f - 2 * 84.f);
        talk.page = 0; talk.typed = 0; talk.sounded = -9; talk.choosing = false; talk.answers.clear(); talk.choice = 0;
    }

void App::TalkEnd() {
        bool wasOn = talk.on; talk.on = false; talk.choosing = false;
        if (wasOn && playMode && screen == Screen::Game && !paused && !menuOn) Capture(true);
    }

void App::TalkStep(double dt) {
        talk.fade = std::clamp(talk.fade + (float)dt / 0.25f * (talk.on ? 1.f : -1.f), 0.f, 1.f);
        talk.pulse = std::fmod(talk.pulse + (float)dt, 1.2f);
        if (!talk.on) return;
        if (!playMode || talk.npc < 0 || talk.npc >= (int)npcRt.size() || talk.npc >= (int)npcs.npcs.size() || !npcRt[talk.npc].placed || talk.pages.empty()) { TalkEnd(); return; }
        const NpcDef& n = npcs.npcs[talk.npc];
        if (talk.line < 0 || talk.line >= (int)n.lines.size()) { TalkEnd(); return; }
        talk.page = std::clamp(talk.page, 0, (int)talk.pages.size() - 1);
        int total = talkLetters(talk.pages[talk.page]);
        if (talk.typed < total) talk.typed = std::min((float)total, talk.typed + 45.f * (float)dt);
        bool last = talk.page + 1 >= (int)talk.pages.size();
        if (talk.typed >= total && last && !talk.reply && !talk.choosing) {   // the line said: its answers (those that can still happen)
            const NpcLine& l = n.lines[talk.line]; talk.answers.clear();
            for (size_t a = 0; a < l.answers.size() && talk.answers.size() < 4; a++) if (npcAnswerShown(l.answers[a], questLog)) talk.answers.push_back((int)a);
            if (!talk.answers.empty()) { talk.choosing = true; talk.choice = 0; Capture(false); }
        }
        if (talk.choosing) {   // the mouse wheel moves between them
            float w = ImGui::GetIO().MouseWheel;
            if (w != 0) { int c = std::clamp(talk.choice + (w > 0 ? -1 : 1), 0, (int)talk.answers.size() - 1); if (c != talk.choice) { talk.choice = c; UiSnd(&PlayerSounds::uiHover); } }
        }
    }

void App::TalkUse() {
        if (!talk.on || talk.pages.empty()) return;
        int total = talkLetters(talk.pages[talk.page]);
        if (talk.typed < total) { talk.typed = (float)total; return; }   // (still typing: all of it now)
        if (talk.choosing) { TalkPick(talk.choice); return; }
        if (talk.page + 1 < (int)talk.pages.size()) { talk.page++; talk.typed = 0; talk.sounded = -9; return; }
        TalkEnd();   // (the last page of a reply, or of a line with no answers to give)
    }

void App::TalkPick(int shown) {
        if (!talk.choosing || shown < 0 || shown >= (int)talk.answers.size() || talk.npc < 0 || talk.npc >= (int)npcs.npcs.size()) return;
        const NpcDef& n = npcs.npcs[talk.npc]; if (talk.line < 0 || talk.line >= (int)n.lines.size()) { TalkEnd(); return; }
        const NpcLine& l = n.lines[talk.line]; int ai = talk.answers[shown]; if (ai < 0 || ai >= (int)l.answers.size()) { TalkEnd(); return; }
        NpcAnswer a = l.answers[ai];   // (a copy: the quest actions below can't change it, but keep it safe)
        talk.choosing = false; Capture(true);
        if (a.act == NpcAnswerDo::StartQuest && !a.quest.empty()) QuestStartBy(a.quest);
        else if (a.act == NpcAnswerDo::NextStep && !a.quest.empty()) QuestNextBy(a.quest);
        if (!a.reply.empty()) { talk.reply = true; TalkSay(a.reply); }
        else TalkEnd();
    }

bool App::TalkKey(WPARAM k, bool repeat) {   // (true: the key was the box's - every key but stopping play and the replay key)
        if (!talk.on) return false;
        if (k == VK_F5 || k == VK_F8) return false;
        if (k == VK_ESCAPE && !repeat) { TalkEnd(); return true; }
        if (talk.choosing && !talk.answers.empty()) {
            int c = talk.choice;
            if (k == 'W' || k == VK_UP) c = std::max(0, c - 1);
            if (k == 'S' || k == VK_DOWN) c = std::min((int)talk.answers.size() - 1, c + 1);
            if (c != talk.choice) { talk.choice = c; UiSnd(&PlayerSounds::uiHover); }
        }
        return true;
    }
