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

static uint32_t talkLetterAt(const TalkPage& p, int k) {   // the k-th letter's code point (0: past the end)
        int n = 0;
        for (const TalkRow& r : p) for (const TalkRun& u : r)
            for (size_t i = 0; i < u.text.size();) {
                unsigned char c = (unsigned char)u.text[i]; size_t len = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
                if (n++ == k) { uint32_t cp = len == 1 ? c : len == 2 ? (c & 0x1F) : len == 3 ? (c & 0x0F) : (c & 0x07);
                                for (size_t j = 1; j < len && i + j < u.text.size(); j++) cp = (cp << 6) | ((unsigned char)u.text[i + j] & 0x3F); return cp; }
                i += len;
            }
        return 0;
}

float App::TalkTextWidth(const std::string& s, bool key) const {   // (1080p pixels: the game font at 40 px; a key word drawn twice, 1 px apart)
        ImFont* f = fontGame ? fontGame : ImGui::GetFont();
        if (!f) { float n = 0; for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++; return n * 20 + (key ? 1 : 0); }
        return f->CalcTextSizeA(40.f, FLT_MAX, 0, s.c_str(), s.c_str() + s.size()).x + (key ? 1.f : 0.f);
    }

int App::NpcTalkInReach() const {   // the NPC in front of him (2 blocks, within 60 degrees of where he faces) with something to say now
        if (!playMode || zoneRun.stage || SceneOn() || talk.on || menuOn || paused || heroResting || heroLedge || heroSwim || !player.onGround || play.dead()) return -1;
        V3 fwd{ std::sin(heroYaw), 0, std::cos(heroYaw) }; int best = -1; double bd = 1e9; int minute = NpcMinuteNow();
        for (size_t i = 0; i < npcRt.size() && i < npcs.npcs.size(); i++) {
            const NpcRt& r = npcRt[i]; if (!r.placed || r.at.lying || r.dark.on) continue;   // (asleep in bed: not now)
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
        if (talk.scene) {   // (a scene's line: nobody to stand by)
            if (!playMode || !scene.on || talk.pages.empty()) { talk.on = false; return; }
        } else if (!playMode || talk.npc < 0 || talk.npc >= (int)npcRt.size() || talk.npc >= (int)npcs.npcs.size() || !npcRt[talk.npc].placed || talk.pages.empty()) { TalkEnd(); return; }
        if (!talk.scene) {
        const NpcDef& n = npcs.npcs[talk.npc];
        if (talk.line < 0 || talk.line >= (int)n.lines.size()) { TalkEnd(); return; }
        V3 d = npcRt[talk.npc].pos - player.feet; if (play.dead() || d.x * d.x + d.z * d.z > 16) { TalkEnd(); return; } }   // (dead, or taken away by a teleporter or an event: it ends)
        talk.page = std::clamp(talk.page, 0, (int)talk.pages.size() - 1);
        int total = talkLetters(talk.pages[talk.page]);
        if (talk.typed < total) {   // typing: a sound for the letters that make one, at most every second letter
            int before = (int)talk.typed; talk.typed = std::min((float)total, talk.typed + 45.f * (float)dt);
            for (int k = before; k < (int)talk.typed; k++) if (talkLetterSounds(talkLetterAt(talk.pages[talk.page], k)) && k - talk.sounded >= 2) { GameSnd(&PlayerSounds::talkLetter); talk.sounded = k; }
        }
        if (talk.scene) return; const NpcDef& n = npcs.npcs[talk.npc];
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
        GameSnd(&PlayerSounds::talkNext);
        if (talk.page + 1 < (int)talk.pages.size()) { talk.page++; talk.typed = 0; talk.sounded = -9; return; }
        TalkEnd();   // (the last page of a reply, or of a line with no answers to give)
    }

void App::TalkPick(int shown) {
        if (!talk.choosing || shown < 0 || shown >= (int)talk.answers.size() || talk.npc < 0 || talk.npc >= (int)npcs.npcs.size()) return;
        const NpcDef& n = npcs.npcs[talk.npc]; if (talk.line < 0 || talk.line >= (int)n.lines.size()) { TalkEnd(); return; }
        const NpcLine& l = n.lines[talk.line]; int ai = talk.answers[shown]; if (ai < 0 || ai >= (int)l.answers.size()) { TalkEnd(); return; }
        NpcAnswer a = l.answers[ai];   // (a copy: the quest actions below can't change it, but keep it safe)
        talk.choosing = false; Capture(true); GameSnd(&PlayerSounds::talkChoose);
        if (a.act == NpcAnswerDo::StartQuest && !a.quest.empty()) QuestStartBy(a.quest);
        else if (a.act == NpcAnswerDo::NextStep && !a.quest.empty()) QuestNextBy(a.quest);
        if (!a.reply.empty()) { talk.reply = true; TalkSay(a.reply); }
        else TalkEnd();
    }

bool App::TalkKey(WPARAM k, bool repeat) {   // (true: the key was the box's - every key but stopping play and the replay key)
        if (!talk.on) return false;
        if (k == VK_F5 || k == VK_F8 || (k == VK_ESCAPE && talk.scene)) return false;
        if (k == VK_ESCAPE && !repeat) { TalkEnd(); return true; }
        if (talk.choosing && !talk.answers.empty()) {
            int c = talk.choice;
            if (k == 'W' || k == VK_UP) c = std::max(0, c - 1);
            if (k == 'S' || k == VK_DOWN) c = std::min((int)talk.answers.size() - 1, c + 1);
            if (c != talk.choice) { talk.choice = c; UiSnd(&PlayerSounds::uiHover); }
        }
        return true;
    }

void App::HudFade(ImDrawList* dl, int fromVtx, float alpha) {
        alpha = std::clamp(alpha, 0.f, 1.f);
        for (int i = std::max(0, fromVtx); i < dl->VtxBuffer.Size; i++) {
            ImU32& c = dl->VtxBuffer[i].col; ImU32 a = (ImU32)std::lround(((c >> IM_COL32_A_SHIFT) & 0xFF) * alpha);
            c = (c & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
        }
    }

// the designer's box (1920 x 1080, scaled with the height): a dark rounded box with an inner line and side diamonds, the name on an iron
// plate on its top edge, the typed text (key words bright and bold), NEXT with a pulsing diamond, or the answers stacked on the right
void App::TalkDraw(ImDrawList* dl) {
        if ((!talk.scene && (talk.npc < 0 || talk.npc >= (int)npcs.npcs.size())) || talk.pages.empty()) return;
        const float s = rh / 1080.f, W = (float)rw, H = (float)rh;
        int from = dl->VtxBuffer.Size;   // (all of it fades with talk.fade)
        ImFont* f = fontGame ? fontGame : ImGui::GetFont();
        auto C = [](uint32_t rgb, float a) { return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, (int)std::lround(std::clamp(a, 0.f, 1.f) * 255)); };
        float bw = std::min(1260 * s, W - 80 * s), bh = 236 * s;
        ImVec2 a(vx + (W - bw) * 0.5f, vy + H - 66 * s - bh), b(a.x + bw, a.y + bh);
        for (int i = 6; i >= 1; i--) { float g = i * 3 * s; dl->AddRectFilled(ImVec2(a.x - g, a.y - g + 8 * s), ImVec2(b.x + g, b.y + g + 8 * s), C(0x000000, 0.045f), 22 * s + g); }   // (the soft shadow)
        dl->AddRectFilled(a, b, IM_COL32(9, 9, 11, 199), 22 * s);
        float in = 9 * s; dl->AddRect(ImVec2(a.x + in, a.y + in), ImVec2(b.x - in, b.y - in), C(0xACACAC, 0.38f), 14 * s, 0, 1 * s);
        UiDiamond(dl, ImVec2(a.x + in, (a.y + b.y) * 0.5f), 6 * s, C(0x6E6E6E, 1), C(0xACACAC, 0.8f), 1 * s);
        UiDiamond(dl, ImVec2(b.x - in, (a.y + b.y) * 0.5f), 6 * s, C(0x6E6E6E, 1), C(0xACACAC, 0.8f), 1 * s);
        {   // the name tag: an iron plate with pointed ends, half above the box, 50 px from its left end
            std::string name = talk.scene ? talk.who : npcs.npcs[talk.npc].name; for (char& ch : name) ch = (char)std::toupper((unsigned char)ch);
            float th = 44 * s, nw = SpacedWidth(22 * s, name.c_str(), 0.16f), L = a.x + 50 * s, R = L + nw + 2 * 40 * s, cy = a.y, p = th * 0.5f;
            ImVec2 pts[6] = { ImVec2(L, cy), ImVec2(L + p, cy - p), ImVec2(R - p, cy - p), ImVec2(R, cy), ImVec2(R - p, cy + p), ImVec2(L + p, cy + p) };
            dl->AddConvexPolyFilled(pts, 6, C(0x222224, 1));
            dl->AddRectFilledMultiColor(ImVec2(L + p, cy - p), ImVec2(R - p, cy + p), C(0x2F2F31, 1), C(0x2F2F31, 1), C(0x151517, 1), C(0x151517, 1));
            dl->AddTriangleFilled(pts[0], pts[1], pts[5], C(0x252527, 1)); dl->AddTriangleFilled(pts[3], pts[2], pts[4], C(0x252527, 1));
            dl->AddPolyline(pts, 6, C(0xACACAC, 1), ImDrawFlags_Closed, 1 * s);
            SpacedText(dl, 22 * s, ImVec2((L + R) * 0.5f, cy), C(0xECECEC, 1), name.c_str(), 0.16f, 0.5f);
        }
        {   // the text, as far as it has typed
            TalkPage typed = talkTyped(talk.pages[std::clamp(talk.page, 0, (int)talk.pages.size() - 1)], (int)talk.typed);
            float size = 40 * s, lh = size * 1.36f, y = a.y + (bh - 3 * lh) * 0.5f + (lh - size) * 0.5f;
            for (const TalkRow& r : typed) {
                float x = a.x + 84 * s;
                for (const TalkRun& u : r) {
                    const char* t0 = u.text.c_str(); const char* t1 = t0 + u.text.size();
                    if (u.key) { dl->AddText(f, size, ImVec2(x, y), C(0xFFFFFF, 1), t0, t1); dl->AddText(f, size, ImVec2(x + 1 * s, y), C(0xFFFFFF, 1), t0, t1); }
                    else dl->AddText(f, size, ImVec2(x, y), C(0xD4D4D4, 1), t0, t1);
                    x += f->CalcTextSizeA(size, FLT_MAX, 0, t0, t1).x + (u.key ? 1 * s : 0);
                }
                y += lh;
            }
        }
        bool done = talk.typed >= talkLetters(talk.pages[std::clamp(talk.page, 0, (int)talk.pages.size() - 1)]);
        if (done) {   // NEXT (or CHOOSE) with the Use key at the lower right; the pulsing diamond on the bottom edge
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            const char* word = talk.choosing ? "CHOOSE" : "NEXT";
            float ww = SpacedWidth(18 * s, word, 0.16f), cw = std::max(SpacedWidth(15 * s, key.c_str(), 0.05f) + 16 * s, 30 * s), ry = b.y - 34 * s, rx = b.x - 44 * s;
            UiKeyCap(dl, ImVec2(rx - ww - 10 * s - cw, ry), key.c_str(), s, 15);
            SpacedText(dl, 18 * s, ImVec2(rx, ry), C(0xD4D4D4, 1), word, 0.16f, 1.f);
            if (!talk.choosing) {
                float pl = 0.5f + 0.5f * std::sin(talk.pulse / 1.2f * 6.2831853f); ImVec2 c((a.x + b.x) * 0.5f, b.y);
                UiGlow(dl, c, 24 * s, 0xFFFFFF, 0.18f + 0.22f * pl);
                UiDiamond(dl, c, (8 + 1.5f * pl) * s, C(0xFFFFFF, 0.25f + 0.35f * pl), C(0xFFFFFF, 1), 1.5f * s);
            }
        }
        if (talk.choosing && talk.npc >= 0) {   // the answers, stacked on the right: the picked one white and glowing, with a diamond each side
            const NpcDef& n = npcs.npcs[talk.npc];
            ImVec2 m = ImGui::GetIO().MousePos; bool moved = ImGui::GetIO().MouseDelta.x != 0 || ImGui::GetIO().MouseDelta.y != 0, mouseOk = !paused && !menuOn;   // (a menu over the box: its clicks are the menu's)
            for (int i = 0; i < (int)talk.answers.size(); i++) {
                if (talk.line < 0 || talk.line >= (int)n.lines.size()) break;
                int ai = talk.answers[i]; if (ai < 0 || ai >= (int)n.lines[talk.line].answers.size()) continue;
                const std::string& txt = n.lines[talk.line].answers[ai].text;
                ImVec2 p0(vx + W - 150 * s - 500 * s, vy + (330 + i * (70 + 18)) * s), p1(p0.x + 500 * s, p0.y + 70 * s);
                bool over = mouseOk && m.x >= p0.x && m.x < p1.x && m.y >= p0.y && m.y < p1.y;
                if (over && moved && talk.choice != i) { talk.choice = i; UiSnd(&PlayerSounds::uiHover); }
                bool pick = talk.choice == i;
                dl->AddRectFilled(p0, p1, IM_COL32(9, 9, 11, 190), 6 * s);
                if (pick) { for (int g = 3; g >= 1; g--) dl->AddRect(ImVec2(p0.x - g * 2 * s, p0.y - g * 2 * s), ImVec2(p1.x + g * 2 * s, p1.y + g * 2 * s), C(0xFFFFFF, 0.07f), (6 + g * 2) * s, 0, 2 * s);
                            dl->AddRect(p0, p1, C(0xFFFFFF, 1), 6 * s, 0, 1.5f * s);
                            UiDiamond(dl, ImVec2(p0.x - 16 * s, (p0.y + p1.y) * 0.5f), 6 * s, C(0xFFFFFF, 1)); UiDiamond(dl, ImVec2(p1.x + 16 * s, (p0.y + p1.y) * 0.5f), 6 * s, C(0xFFFFFF, 1)); }
                else dl->AddRect(p0, p1, C(0xACACAC, 0.45f), 6 * s, 0, 1 * s);
                float size = 30 * s, ty = (p0.y + p1.y) * 0.5f - size * 0.5f; const char* t0 = txt.c_str(); const char* t1 = t0 + txt.size();
                dl->PushClipRect(p0, p1, true);
                if (pick) { dl->AddText(f, size, ImVec2(p0.x + 34 * s, ty), C(0xFFFFFF, 1), t0, t1); dl->AddText(f, size, ImVec2(p0.x + 34 * s + 1 * s, ty), C(0xFFFFFF, 1), t0, t1); }
                else dl->AddText(f, size, ImVec2(p0.x + 34 * s, ty), C(0xA6A6A6, 1), t0, t1);
                dl->PopClipRect();
                if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && talk.on) { HudFade(dl, from, talk.fade); talkClickHold = true; TalkPick(i); return; }
            }
        }
        HudFade(dl, from, talk.fade);
    }
