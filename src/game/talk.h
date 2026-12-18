// talk.h : talking to NPCs (the designer's dialogue boxes, 2026-12-17): which line an NPC says, which answers show, and the box's text
// (key words between stars, rows and pages, typing letter by letter). The drawing is the app's (app_talk.cpp).
#pragma once
#include "npcs.h"
#include "quests.h"
#include <functional>

namespace mc {

// "" fits always; kQuestNotStarted: not in the log; kQuestAnyStep: in it, not done; kQuestDone: done; N: in it, not done, at step N
bool npcQuestFits(const std::string& quest, int step, const QuestLog& log);
// the hour inside [from, to) (to before from: past midnight), the quest fits, first-meeting lines only before the first talk
bool npcLineFits(const NpcLine& l, int minute, const QuestLog& log, bool met);
// the line to say (an index into n.lines, -1: none): before the first talk, the first fitting first-meeting line; else the fitting lines
// take turns: the first after lastSaid, wrapping
int npcPickLine(const NpcDef& n, int minute, const QuestLog& log, bool met, int lastSaid);
// None: always; StartQuest: the quest isn't in the log; NextStep: in it, not done, at a.step (so an answer acts once)
bool npcAnswerShown(const NpcAnswer& a, const QuestLog& log);

// the box's text
struct TalkRun { std::string text; bool key = false; };   // key: written *between stars* (shown bright and bold; the stars aren't shown)
using TalkRow = std::vector<TalkRun>; using TalkPage = std::vector<TalkRow>;
// the text in rows no wider than maxWidth (width(run text, key): pixels), split between words (a word wider than a row: between letters),
// `rows` rows a page. A star never closed makes the rest key. Empty text (or only stars): one empty page.
std::vector<TalkPage> talkLayout(const std::string& text, const std::function<float(const std::string&, bool)>& width, float maxWidth, int rows = 3);
int talkLetters(const TalkPage& p);                    // its letters (UTF-8 code points; spaces count)
TalkPage talkTyped(const TalkPage& p, int letters);    // only its first `letters` letters
bool talkLetterSounds(uint32_t codepoint);             // letters and digits (any script) make the letter sound; spaces and punctuation don't

}
