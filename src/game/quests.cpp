// quests.cpp : the quest book and a journey's quest log (quests.h)
#include "quests.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace mc {

static std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
static std::string idFrom(const std::string& name) {
    std::string b; for (char c : name) { if (std::isalnum((unsigned char)c)) b += (char)std::tolower((unsigned char)c); else if (!b.empty() && b.back() != '_') b += '_'; }
    while (!b.empty() && b.back() == '_') b.pop_back();
    return b.empty() ? "quest" : b;
}
static std::string oneLine(std::string s) { for (char& c : s) if (c == '\n' || c == '\r') c = ' '; return s; }
static std::string esc(const std::string& s) { std::string o; for (char c : s) { if (c == '\n') o += "\\n"; else if (c == '\\') o += "\\\\"; else if (c != '\r') o += c; } return o; }
static std::string unesc(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '\\' && i + 1 < s.size()) { o += s[i + 1] == 'n' ? '\n' : s[i + 1]; i++; } else o += s[i]; } return o; }

const QuestDef* QuestBook::find(const std::string& k) const { std::string l = lower(k); for (const QuestDef& d : defs) if (d.id == k || lower(d.name) == l) return &d; return nullptr; }
QuestDef* QuestBook::find(const std::string& k) { std::string l = lower(k); for (QuestDef& d : defs) if (d.id == k || lower(d.name) == l) return &d; return nullptr; }
std::string QuestBook::uniqueId(const std::string& name) const { std::string b = idFrom(name), id = b; for (int n = 2; find(id); n++) id = b + "_" + std::to_string(n); return id; }
std::string questIdOf(const QuestBook& book, const std::string& k) { const QuestDef* d = book.find(k); return d ? d->id : "q_" + idFrom(k); }

std::string QuestBook::text() const {
    std::ostringstream f; f << "# the game's quests (the engine's Quests window writes this)\n";
    for (const QuestDef& d : defs) {
        f << "quest " << d.id << "\n name " << oneLine(d.name) << "\n main " << (d.main ? 1 : 0) << "\n starts " << (d.startsNewGame ? 1 : 0) << "\n";
        if (!d.chapter.empty()) f << " chapter " << oneLine(d.chapter) << "\n";
        f << " story " << esc(d.story) << "\n reward " << d.xp << " " << d.gold << " " << (d.item.empty() ? "-" : d.item) << " " << d.itemCount << "\n";
        if (!d.rewardNote.empty()) f << " reward_note " << oneLine(d.rewardNote) << "\n";
        for (const QuestObjective& o : d.objectives) f << " objective " << (o.hidden ? 1 : 0) << " " << (o.marker.empty() ? "-" : esc(o.marker)) << " " << oneLine(o.text) << "\n";
        f << "end\n";
    }
    return f.str();
}
bool QuestBook::parse(const std::string& text) {
    defs.clear(); std::istringstream f(text); std::string k; QuestDef* d = nullptr;
    auto rest = [&]() { std::string v; f >> std::ws; std::getline(f, v); while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back(); return v; };
    while (f >> k) {
        if (k[0] == '#') { std::string skip; std::getline(f, skip); }
        else if (k == "quest") { defs.emplace_back(); d = &defs.back(); f >> d->id; d->name = d->id; }
        else if (k == "end") d = nullptr;
        else if (!d) { std::string skip; std::getline(f, skip); }
        else if (k == "name") d->name = rest(); else if (k == "chapter") d->chapter = rest(); else if (k == "story") d->story = unesc(rest()); else if (k == "reward_note") d->rewardNote = rest();
        else if (k == "main") { int v = 0; f >> v; d->main = v != 0; } else if (k == "starts") { int v = 0; f >> v; d->startsNewGame = v != 0; }
        else if (k == "reward") { std::string it; f >> d->xp >> d->gold >> it >> d->itemCount; d->item = it == "-" ? "" : it; }
        else if (k == "objective") { QuestObjective o; int h = 0; std::string m; f >> h >> m; o.hidden = h != 0; o.marker = m == "-" ? "" : unesc(m); o.text = rest(); d->objectives.push_back(o); }
        else { std::string skip; std::getline(f, skip); }
        if (!f && !f.eof()) f.clear();
    }
    return true;
}
bool QuestBook::load(const std::string& path) { VIn f(path); if (!f) return false; return parse(f.str()); }
bool QuestBook::save(const std::string& path) const { SafeOut f(path); if (!f) return false; f << text(); return f.done(); }

QuestBook QuestBook::examples() {   // Lorey's (Quests.dc.html): examples to show the layout
    QuestBook b;
    { QuestDef d; d.id = "the_last_lantern"; d.name = "The Last Lantern"; d.main = true; d.chapter = "Chapter I"; d.startsNewGame = true;
      d.story = "The keeper of the lowland chapel has not lit the lantern in three nights, and the fog is creeping up the old road. Brother Aldric asked you to find out why, before the road is swallowed.";
      d.objectives = { { "Speak with Brother Aldric at the smithy", "", false }, { "Follow the old road north", "", false }, { "Reach the ruined chapel", "", false }, { "Light the chapel's lantern", "", true } };
      d.xp = 450; d.gold = 120; d.rewardNote = "and something the keeper left behind"; b.defs.push_back(d); }
    { QuestDef d; d.id = "a_smith_without_iron"; d.name = "A Smith Without Iron"; d.story = "The smith's forge has gone cold for want of ore. The old mine above the village still holds some, they say, for anyone brave enough to dig.";
      d.objectives = { { "Bring the smith 5 Iron Ore", "", false } }; d.xp = 120; d.gold = 40; b.defs.push_back(d); }
    { QuestDef d; d.id = "wolves_at_the_mill"; d.name = "Wolves at the Mill"; d.story = "Something has been taking the miller's sheep at night. He swears they are wolves, but no wolf walks out of the fog.";
      d.objectives = { { "Watch the mill at night", "", false }, { "Follow the tracks", "", true } }; d.xp = 200; d.item = "silver_ring"; b.defs.push_back(d); }
    { QuestDef d; d.id = "the_pilgrims_bell"; d.name = "The Pilgrim's Bell"; d.story = "A pilgrim lost her bell on the road. Without it, she says, the fog cannot hear her coming.";
      d.objectives = { { "Find the pilgrim's bell", "", false } }; d.xp = 80; d.gold = 25; b.defs.push_back(d); }
    return b;
}

// ---------------------------------------------------------------- the log
QuestState* QuestLog::find(const std::string& id) { for (QuestState& q : quests) if (q.id == id) return &q; return nullptr; }
const QuestState* QuestLog::find(const std::string& id) const { for (const QuestState& q : quests) if (q.id == id) return &q; return nullptr; }
bool QuestLog::set(const QuestBook& book, const std::string& k, const std::string& objective) {
    if (k.empty()) return false;
    const QuestDef* d = book.find(k); std::string id = questIdOf(book, k);
    QuestState* q = find(id); bool fresh = !q;
    if (q && q->done) return false;   // (finished: it stays finished - its reward was given)
    if (!q) { QuestState s; s.id = id; s.name = d ? d->name : k; quests.push_back(s); q = &quests.back(); }
    if (!d) q->objective = objective;   // (a made-up one: the event says what to do; an event can change it)
    else if (!objective.empty()) q->objective = objective;   // (the book's: an event's text stands in for the objective's own)
    bool mainNow = d && d->main;
    if (fresh && (tracked.empty() || !find(tracked) || find(tracked)->done || mainNow)) tracked = id;
    if (!fresh && tracked.empty()) tracked = id;
    return fresh;
}
bool QuestLog::next(const QuestBook& book, const std::string& k) {
    QuestState* q = find(questIdOf(book, k)); if (!q || q->done) return false;
    const QuestDef* d = book.find(q->id); q->objective.clear(); q->marker.clear();
    int n = d ? (int)d->objectives.size() : 1;
    if (++q->step >= n) { q->done = true; if (tracked == q->id) tracked.clear(); }
    if (tracked.empty()) for (const QuestState& o : quests) if (!o.done) { tracked = o.id; break; }
    return q->done;
}
bool QuestLog::finish(const std::string& id) {
    QuestState* q = find(id); if (!q || q->done) return false;
    q->done = true; if (tracked == id) { tracked.clear(); for (const QuestState& o : quests) if (!o.done) { tracked = o.id; break; } }
    return true;
}
void QuestLog::startNewGame(const QuestBook& book) { quests.clear(); tracked.clear(); for (const QuestDef& d : book.defs) if (d.startsNewGame) { set(book, d.id, ""); find(d.id)->seen = false; } }
std::string QuestLog::title(const QuestBook& book, const QuestState& q) const { const QuestDef* d = book.find(q.id); return d ? d->name : q.name; }
bool QuestLog::shown(const QuestBook& book, std::string& name, std::string& objective, std::string& marker) const {
    const QuestState* q = find(tracked); if (!q || q->done) return false;
    const QuestDef* d = book.find(q->id); name = d ? d->name : q->name;
    objective = q->objective; marker = q->marker;
    if (d && q->step < (int)d->objectives.size()) { if (objective.empty()) objective = d->objectives[q->step].text; if (marker.empty()) marker = d->objectives[q->step].marker; }
    return true;
}
std::string QuestLog::text() const {
    std::ostringstream f; f << "tracked " << (tracked.empty() ? "-" : tracked) << "\n";
    for (const QuestState& q : quests) f << "q " << q.id << " " << q.step << " " << (q.done ? 1 : 0) << " " << (q.seen ? 1 : 0) << " " << (q.marker.empty() ? "-" : esc(q.marker)) << " " << (q.name.empty() ? "-" : esc(q.name)) << "\n o " << esc(q.objective) << "\n";
    return f.str();
}
bool QuestLog::parse(const std::string& text) {
    *this = QuestLog{}; std::istringstream f(text); std::string k;
    while (f >> k) {
        if (k == "tracked") { f >> tracked; if (tracked == "-") tracked.clear(); }
        else if (k == "q") { QuestState q; int dn = 0, sn = 0; std::string m, nm; f >> q.id >> q.step >> dn >> sn >> m; f >> std::ws; std::getline(f, nm); q.done = dn; q.seen = sn; q.marker = m == "-" ? "" : unesc(m); while (!nm.empty() && nm.back() == '\r') nm.pop_back(); q.name = nm == "-" ? "" : unesc(nm); quests.push_back(q); }
        else if (k == "o") { std::string o; std::getline(f, o); if (!o.empty() && o[0] == ' ') o.erase(0, 1); if (!quests.empty()) quests.back().objective = unesc(o); }
        else { std::string skip; std::getline(f, skip); }
    }
    return true;
}

}
