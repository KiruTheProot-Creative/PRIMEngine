// talk.cpp : see talk.h
#include "talk.h"

namespace mc {

bool npcQuestFits(const std::string& quest, int step, const QuestLog& log) {
    if (quest.empty()) return true;
    const QuestState* q = log.find(quest);
    if (step == kQuestNotStarted) return !q;
    if (!q) return false;
    if (step == kQuestDone) return q->done;
    if (q->done) return false;
    return step == kQuestAnyStep || q->step == step;
}

bool npcLineFits(const NpcLine& l, int minute, const QuestLog& log, bool met) {
    if (l.firstMeeting && met) return false;
    if (l.text.find_first_not_of(" *\t\r\n") == std::string::npos) return false;   // (no words: just added, or only stars)
    int m = ((minute % 1440) + 1440) % 1440;
    bool hour = l.fromMinute <= l.toMinute ? (m >= l.fromMinute && m < l.toMinute) : (m >= l.fromMinute || m < l.toMinute);
    return hour && npcQuestFits(l.quest, l.questStep, log);
}

int npcPickLine(const NpcDef& n, int minute, const QuestLog& log, bool met, int lastSaid) {
    if (!met) for (size_t i = 0; i < n.lines.size(); i++) if (n.lines[i].firstMeeting && npcLineFits(n.lines[i], minute, log, false)) return (int)i;
    int first = -1;
    for (size_t i = 0; i < n.lines.size(); i++) {
        if (n.lines[i].firstMeeting || !npcLineFits(n.lines[i], minute, log, true)) continue;
        if ((int)i > lastSaid) return (int)i;
        if (first < 0) first = (int)i;
    }
    return first;
}

namespace {
struct TChar { std::string s; bool key; };
using TWord = std::vector<TChar>;
TalkRow runsOf(const TWord& w) {
    TalkRow r;
    for (const TChar& c : w) { if (r.empty() || r.back().key != c.key) r.push_back({ "", c.key }); r.back().text += c.s; }
    return r;
}
float widthOf(const TWord& w, const std::function<float(const std::string&, bool)>& width) { float x = 0; for (const TalkRun& u : runsOf(w)) x += width(u.text, u.key); return x; }
}

std::vector<TalkPage> talkLayout(const std::string& text, const std::function<float(const std::string&, bool)>& width, float maxWidth, int rows) {
    // the letters, stars taken out
    std::vector<TChar> cs; bool key = false;
    for (size_t i = 0; i < text.size();) {
        unsigned char c = (unsigned char)text[i];
        if (c == '*') { key = !key; i++; continue; }
        size_t n = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        cs.push_back({ text.substr(i, n), key }); i += n;
    }
    // words, each with the space before it (its key: the space's own)
    struct W { TWord w; TChar space{ " ", false }; };
    std::vector<W> words; W cur;
    for (const TChar& c : cs) {
        if (c.s == " " || c.s == "\n") { if (!cur.w.empty()) { words.push_back(cur); cur = W{}; } cur.space = { " ", c.key }; continue; }
        cur.w.push_back(c);
    }
    if (!cur.w.empty()) words.push_back(cur);
    std::vector<TWord> lines; TWord row;
    auto fits = [&](const TWord& t) { return widthOf(t, width) <= maxWidth; };
    for (const W& w : words) {
        if (!row.empty()) {
            TWord cand = row; cand.push_back(w.space); cand.insert(cand.end(), w.w.begin(), w.w.end());
            if (fits(cand)) { row = cand; continue; }
            lines.push_back(row); row.clear();
        }
        if (fits(w.w)) { row = w.w; continue; }
        for (const TChar& c : w.w) {   // (wider than a row: between letters)
            TWord cand = row; cand.push_back(c);
            if (!row.empty() && !fits(cand)) { lines.push_back(row); row.clear(); cand = { c }; }
            row = cand;
        }
    }
    if (!row.empty()) lines.push_back(row);
    std::vector<TalkPage> pages;
    int per = rows < 1 ? 1 : rows;
    for (size_t i = 0; i < lines.size(); i++) { if (i % per == 0) pages.push_back({}); pages.back().push_back(runsOf(lines[i])); }
    if (pages.empty()) pages.push_back({});
    return pages;
}

int talkLetters(const TalkPage& p) {
    int n = 0;
    for (const TalkRow& r : p) for (const TalkRun& u : r) for (unsigned char c : u.text) if ((c & 0xC0) != 0x80) n++;
    return n;
}

TalkPage talkTyped(const TalkPage& p, int letters) {
    TalkPage out; int left = letters;
    for (const TalkRow& r : p) {
        if (left <= 0) break;
        out.push_back({});
        for (const TalkRun& u : r) {
            if (left <= 0) break;
            TalkRun part{ "", u.key };
            for (size_t i = 0; i < u.text.size(); i++) {
                unsigned char c = (unsigned char)u.text[i];
                if ((c & 0xC0) != 0x80) { if (left == 0) break; left--; }
                part.text += u.text[i];
            }
            out.back().push_back(part);
        }
    }
    return out;
}

bool talkLetterSounds(uint32_t c) {
    if (c < 0x80) return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    if (c < 0xC0) return false;                          // (Latin-1's punctuation and signs)
    if (c == 0xD7 || c == 0xF7) return false;            // (times, divide)
    if (c >= 0x2000 && c <= 0x206F) return false;        // (general punctuation: dashes, quotes, ellipsis)
    if (c >= 0x3000 && c <= 0x303F) return false;        // (CJK punctuation)
    return true;
}

bool npcAnswerShown(const NpcAnswer& a, const QuestLog& log) {
    if (a.act == NpcAnswerDo::None) return true;
    const QuestState* q = a.quest.empty() ? nullptr : log.find(a.quest);
    if (a.act == NpcAnswerDo::StartQuest) return !a.quest.empty() && !q;
    return q && !q->done && q->step == a.step;
}

}
