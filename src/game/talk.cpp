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

bool npcAnswerShown(const NpcAnswer& a, const QuestLog& log) {
    if (a.act == NpcAnswerDo::None) return true;
    const QuestState* q = a.quest.empty() ? nullptr : log.find(a.quest);
    if (a.act == NpcAnswerDo::StartQuest) return !a.quest.empty() && !q;
    return q && !q->done && q->step == a.step;
}

}
