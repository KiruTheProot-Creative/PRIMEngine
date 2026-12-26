#include "events.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace mc {

const Need& needOf(When w) {
    static const Need n[] = {
        { "the game starts" },
        { "the player walks into", true, false, false, false, "zone" },
        { "the player walks out of", true, false, false, false, "zone" },
        { "the player touches", true, false, false, false, "any" },
        { "something is shot:", true, false, false, false, "any" },
        { "the player picks up", false, true },
        { "a door opens:", true, false, false, false, "door" },
        { "a door closes:", true, false, false, false, "door" },
        { "the player dies" },
        { "every few seconds", false, false, false, true, "", "seconds" },
        { "after some seconds", false, false, false, true, "", "seconds" },
        { "a counter reaches", false, true, false, true, "", "how many" },
        { "an enemy is defeated:", true, false, false, false, "enemy" },
        { "every enemy in a zone is defeated:", true, false, false, false, "zone" },
        { "a boss fight starts:", true, false, false, false, "enemy" },
        { "a boss reaches phase", true, false, false, true, "enemy", "phase" },
        { "the countdown runs out" },
        { "the player scans", true, false, false, false, "scannable" },
        { "something breaks:", true, false, false, false, "breakable" },
        { "a chest is opened:", true, false, false, false, "chest" },
        { "a lever is pulled:", true, false, false, false, "lever" },
        { "a lever is put back:", true, false, false, false, "lever" },
        { "a beacon is lit:", true, false, false, false, "beacon" },
        { "a button or plate is pressed:", true, false, false, false, "button" },
        { "a plate is let go:", true, false, false, false, "button" },
        { "a contraption gets to its place:", true, false, false, true, "contraption", "place" },
    };
    return n[std::clamp((int)w, 0, (int)When::COUNT - 1)];
}
const Need& needOf(If c) {
    static const Need n[] = {
        { "the player has the key", false, true }, { "the player has not got the key", false, true },
        { "a counter is at least", false, true, false, true, "", "how many" },
        { "a flag is on", false, true }, { "a flag is off", false, true },
        { "health is below", false, false, false, true, "", "health" },
        { "it stands at its place:", false, true, false, true, "", "place" },
    };
    return n[std::clamp((int)c, 0, (int)If::COUNT - 1)];
}
const Need& needOf(Do d) {
    static const Need n[] = {
        { "show a message", false, false, true, true, "", "seconds" },
        { "open the door", true, false, false, false, "door" }, { "close the door", true, false, false, false, "door" },
        { "lock the door", true, false, false, false, "door" }, { "unlock the door", true, false, false, false, "door" },
        { "move the platform", true, false, false, false, "platform" },
        { "show", true, false, false, false, "any" }, { "hide", true, false, false, false, "any" },
        { "switch on", true, false, false, false, "light" }, { "switch off", true, false, false, false, "light" },
        { "burst of particles at", true, false, true, false, "any" },
        { "teleport the player to", true },
        { "heal the player", false, false, false, true, "", "health" }, { "hurt the player", false, false, false, true, "", "health" },
        { "kill the player" }, { "set a checkpoint here" },
        { "give the key", false, true }, { "take the key", false, true },
        { "add to a counter", false, true, false, true, "", "how many" },
        { "turn a flag on", false, true }, { "turn a flag off", false, true },
        { "wait", false, false, false, true, "", "seconds" },
        { "win - the ending (its name: shown on the file) - and show", false, true, true },
        { "show HUD element", false, true }, { "hide HUD element", false, true }, { "flash HUD element", false, true },
        { "start the boss fight of", true, false, false, false, "enemy" },
        { "shake the screen", false, false, false, true, "", "how hard" },
        { "start a countdown", false, false, true, true, "", "seconds" },
        { "stop the countdown" },
        { "play music", false, false, true },
        { "stop the music" },
        { "on the visor:", false, false, true, true, "", "how strong" },
        { "play the cutscene", false, false, true },
        { "unlock the landing site", false, true }, { "lock the landing site", false, true },
        { "set the quest", false, false, true }, { "point the quest marker at", true, false, false, false, "any" }, { "finish the quest", false, true },
        { "move the quest on (its objective done)", false, true }, { "give the item", false, true, false, true, "", "how many" }, { "give gold", false, false, false, true, "", "how much" },
        { "send the contraption to its place", true, false, false, true, "contraption", "place" },
    };
    return n[std::clamp((int)d, 0, (int)Do::COUNT - 1)];
}

// ------------------------------------------------------------------ one sentence
static std::string num(float v) { char b[32]; snprintf(b, sizeof b, "%g", v); return b; }
static std::string orAny(const std::string& s, const char* any) { return s.empty() ? any : s; }
std::string describe(const EventCard& c) {
    const EventWhen& w = c.when; std::string s;
    switch (w.kind) {
    case When::GameStarts: s = "When the game starts"; break;
    case When::EnterZone: s = "When the player walks into " + orAny(w.target, "any zone"); break;
    case When::LeaveZone: s = "When the player walks out of " + orAny(w.target, "any zone"); break;
    case When::Touch: s = "When the player touches " + orAny(w.target, "anything"); break;
    case When::Shot: s = "When " + orAny(w.target, "anything") + " is shot"; break;
    case When::Pickup: s = "When the player picks up " + orAny(w.target, "anything"); break;
    case When::DoorOpens: s = "When " + orAny(w.target, "a door") + " opens"; break;
    case When::DoorCloses: s = "When " + orAny(w.target, "a door") + " closes"; break;
    case When::Dies: s = "When the player dies"; break;
    case When::Every: s = "Every " + num(w.number) + " s"; break;
    case When::After: s = "After " + num(w.number) + " s"; break;
    case When::CountReaches: s = "When " + orAny(w.target, "a counter") + " reaches " + num(w.number); break;
    case When::Defeated: s = "When " + orAny(w.target, "any enemy") + " is defeated"; break;
    case When::ZoneCleared: s = "When every enemy in " + orAny(w.target, "a zone") + " is defeated"; break;
    case When::FightStarts: s = "When the fight with " + orAny(w.target, "any boss") + " starts"; break;
    case When::BossPhase: s = "When " + orAny(w.target, "any boss") + (w.number > 0 ? " reaches phase " + num(w.number) : " reaches a new phase"); break;
    case When::CountdownOver: s = "When the countdown runs out"; break;
    case When::Scanned: s = "When the player scans " + orAny(w.target, "anything"); break;
    case When::Broken: s = "When " + orAny(w.target, "anything breakable") + " breaks"; break;
    case When::ChestOpened: s = "When " + orAny(w.target, "a chest") + " is opened"; break;
    case When::LeverPulled: s = "When " + orAny(w.target, "a lever") + " is pulled"; break;
    case When::LeverBack: s = "When " + orAny(w.target, "a lever") + " is put back"; break;
    case When::Pressed: s = "When " + orAny(w.target, "a button") + " is pressed"; break;
    case When::Released: s = "When " + orAny(w.target, "a floor plate") + " is let go"; break;
    case When::GetsTo: s = "When " + orAny(w.target, "a contraption") + (w.number > 0 ? " gets to place " + num(w.number) : " gets to a place"); break;
    case When::BeaconLit: s = "When " + orAny(w.target, "a beacon") + " is lit"; break;
    default: break;
    }
    for (size_t k = 0; k < c.ifs.size(); k++) {
        const EventIf& i = c.ifs[k]; s += k == 0 ? ", only if " : " and ";
        switch (i.kind) {
        case If::HasKey: s += "the player has the " + i.name; break;
        case If::NoKey: s += "the player has not got the " + i.name; break;
        case If::CountAtLeast: s += i.name + " is at least " + num(i.number); break;
        case If::FlagOn: s += i.name + " is on"; break;
        case If::FlagOff: s += i.name + " is off"; break;
        case If::IsAt: s += i.name + " stands at place " + num(i.number); break;
        case If::HealthBelow: s += "health is below " + num(i.number); break;
        default: break;
        }
    }
    s += ":";
    if (c.dos.empty()) return s + " nothing yet.";
    for (size_t k = 0; k < c.dos.size(); k++) {
        const EventDo& d = c.dos[k]; const std::string& t = d.target; std::string n = d.text.empty() ? d.target : d.text, a;
        switch (d.kind) {
        case Do::Message: a = "show \"" + d.text + "\""; break;
        case Do::OpenDoor: a = "open " + orAny(t, "?"); break;
        case Do::CloseDoor: a = "close " + orAny(t, "?"); break;
        case Do::LockDoor: a = "lock " + orAny(t, "?"); break;
        case Do::UnlockDoor: a = "unlock " + orAny(t, "?"); break;
        case Do::MovePlatform: a = "move " + orAny(t, "?"); break;
        case Do::Show: a = "show " + orAny(t, "?"); break;
        case Do::Hide: a = "hide " + orAny(t, "?"); break;
        case Do::LightOn: a = "switch on " + orAny(t, "?"); break;
        case Do::LightOff: a = "switch off " + orAny(t, "?"); break;
        case Do::Particles: a = orAny(d.text, "Sparks") + " at " + orAny(t, "?"); break;
        case Do::Teleport: a = "teleport to " + orAny(t, "?"); break;
        case Do::Heal: a = "heal " + num(d.number); break;
        case Do::Hurt: a = "hurt " + num(d.number); break;
        case Do::Kill: a = "kill the player"; break;
        case Do::Checkpoint: a = "set a checkpoint"; break;
        case Do::GiveKey: a = "give the " + n; break;
        case Do::TakeKey: a = "take the " + n; break;
        case Do::AddCount: a = "add " + num(d.number) + " to " + n; break;
        case Do::FlagOn: a = "turn " + n + " on"; break;
        case Do::FlagOff: a = "turn " + n + " off"; break;
        case Do::Wait: a = "wait " + num(d.number) + " s"; break;
        case Do::Win: a = "win"; break;
        case Do::HudShow: a = "show " + n + " on the HUD"; break;
        case Do::HudHide: a = "hide " + n + " on the HUD"; break;
        case Do::HudFlash: a = "flash " + n + " on the HUD"; break;
        case Do::StartFight: a = "start the fight with " + orAny(t, "?"); break;
        case Do::Shake: a = "shake the screen (" + num(d.number) + ")"; break;
        case Do::Countdown: a = "count down " + num(d.number) + " s" + (d.text.empty() ? "" : " (\"" + d.text + "\")"); break;
        case Do::StopCountdown: a = "stop the countdown"; break;
        case Do::PlayMusic: a = "play the music " + orAny(d.text, "?"); break;
        case Do::StopMusic: a = "stop the music"; break;
        case Do::VisorEffect: a = "on the visor: " + orAny(d.text, "Goo splat"); break;
        case Do::PlayCutscene: a = "play the cutscene " + orAny(d.text, "?"); break;
        case Do::UnlockSite: a = "give the coordinates of (unlock) the landing site " + orAny(n, "?"); break;
        case Do::LockSite: a = "lock the landing site " + orAny(n, "?"); break;
        case Do::SetQuest: a = "set the quest " + orAny(t, "?") + (d.text.empty() ? "" : " (\"" + d.text + "\")"); break;   // (target: its name; text: the objective)
        case Do::QuestMarker: a = "point the quest marker at " + orAny(t, "?"); break;
        case Do::QuestDone: a = "finish the quest" + (t.empty() ? std::string() : " " + t); break;
        case Do::QuestNext: a = "move the quest " + orAny(t, "?") + " on"; break;
        case Do::GiveItem: a = "give " + std::to_string((int)std::max(1.f, d.number)) + " " + orAny(t, "?"); break;
        case Do::TurnTo: a = "send " + orAny(t, "?") + (d.number > 0 ? " to place " + num(d.number) : " to its next place"); break;
        case Do::GiveGold: a = "give " + std::to_string((int)d.number) + " gold"; break;
        default: break;
        }
        s += (k == 0 ? " " : ", ") + a;
    }
    return s + (c.once ? " (once)." : ".");
}

// ------------------------------------------------------------------ saving (one line per part, names escaped)
static std::string esc(const std::string& s) { std::string o; for (char c : s) { if (c == '%') o += "%25"; else if (c == ' ') o += "%20"; else if (c == '\n') o += "%0A"; else o += c; } return o.empty() ? "-" : o; }
static std::string unesc(const std::string& s) {
    if (s == "-") return ""; std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size()) { std::string h = s.substr(i + 1, 2); o += (char)std::stoi(h, nullptr, 16); i += 2; } else o += s[i];
    }
    return o;
}
bool saveEvents(const std::string& path, const std::vector<EventCard>& cards) {
    SafeOut f(path); if (!f) return false;
    f << "events 1\n";
    for (const EventCard& c : cards) {
        f << "card " << esc(c.name) << " " << (c.enabled ? 1 : 0) << " " << (c.once ? 1 : 0) << "\n";
        f << "when " << (int)c.when.kind << " " << esc(c.when.target) << " " << c.when.number << "\n";
        for (const EventIf& i : c.ifs) f << "if " << (int)i.kind << " " << esc(i.name) << " " << i.number << "\n";
        for (const EventDo& d : c.dos) f << "do " << (int)d.kind << " " << esc(d.target) << " " << esc(d.text) << " " << d.number << "\n";
    }
    return f.done();
}
bool loadEvents(const std::string& path, std::vector<EventCard>& cards) {
    cards.clear(); VIn f(path); if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream l(line); std::string k; l >> k;
        if (k == "card") { EventCard c; std::string n; int e = 1, o = 0; l >> n >> e >> o; c.name = unesc(n); c.enabled = e != 0; c.once = o != 0; cards.push_back(c); }
        else if (cards.empty()) continue;
        else if (k == "when") { int t; std::string a; l >> t >> a >> cards.back().when.number; cards.back().when.kind = (When)std::clamp(t, 0, (int)When::COUNT - 1); cards.back().when.target = unesc(a); }
        else if (k == "if") { EventIf i; int t; std::string a; l >> t >> a >> i.number; i.kind = (If)std::clamp(t, 0, (int)If::COUNT - 1); i.name = unesc(a); cards.back().ifs.push_back(i); }
        else if (k == "do") { EventDo d; int t; std::string a, b; l >> t >> a >> b >> d.number; d.kind = (Do)std::clamp(t, 0, (int)Do::COUNT - 1); d.target = unesc(a); d.text = unesc(b); cards.back().dos.push_back(d); }
    }
    return true;
}

// ------------------------------------------------------------------ running them
bool EventRunner::conditions(const EventCard& c, EventHost& h) {
    for (const EventIf& i : c.ifs) {
        bool ok = true;
        switch (i.kind) {
        case If::HasKey: ok = h.hasKey(i.name); break;
        case If::NoKey: ok = !h.hasKey(i.name); break;
        case If::CountAtLeast: ok = h.count(i.name) >= (int)i.number; break;
        case If::FlagOn: ok = flags.count(i.name) > 0; break;
        case If::FlagOff: ok = flags.count(i.name) == 0; break;
        case If::IsAt: ok = h.place(i.name) == (int)std::lround(i.number); break;
        case If::HealthBelow: ok = h.health() < i.number; break;
        default: break;
        }
        if (!ok) return false;
    }
    return true;
}
void EventRunner::runFrom(const std::vector<EventCard>& cards, int ci, size_t from, EventHost& h) {
    const EventCard& c = cards[ci];
    for (size_t k = from; k < c.dos.size(); k++) {
        const EventDo& d = c.dos[k];
        switch (d.kind) {
        case Do::Wait: waiting.push_back({ time + std::max(0.f, d.number), ci, k + 1 }); return;   // the rest comes later
        case Do::FlagOn: flags.insert(d.text.empty() ? d.target : d.text); break;
        case Do::FlagOff: flags.erase(d.text.empty() ? d.target : d.text); break;
        default: h.run(d); break;
        }
    }
}
void EventRunner::fire(const std::vector<EventCard>& cards, int i, EventHost& h) {
    const EventCard& c = cards[i];
    if (!c.enabled || (c.once && fires[i] > 0) || !conditions(c, h)) return;
    fires[i]++;
    runFrom(cards, i, 0, h);
}
void EventRunner::start(const std::vector<EventCard>& cards, EventHost& h) { start(cards, h, {}, {}); }
void EventRunner::start(const std::vector<EventCard>& cards, EventHost& h, const std::map<int, int>& firedBefore, const std::set<int>& countedBefore) {
    time = 0; fires.clear(); lastEvery.clear(); waiting.clear(); flags.clear(); countDone.clear();
    for (auto& f : firedBefore) if (f.first >= 0 && f.first < (int)cards.size()) fires[f.first] = f.second;
    for (int c : countedBefore) if (c >= 0 && c < (int)cards.size()) countDone.insert(c);
    for (int i = 0; i < (int)cards.size(); i++) if (cards[i].when.kind == When::GameStarts) fire(cards, i, h);
}
void EventRunner::signal(const std::vector<EventCard>& cards, const EventSignal& s, EventHost& h) {
    for (int i = 0; i < (int)cards.size(); i++) {
        const EventWhen& w = cards[i].when;
        if (w.kind != s.kind) continue;
        bool any = w.target.empty();   // no object named: any one
        if (!any && w.target != s.subject && w.target != s.also) continue;
        if ((w.kind == When::BossPhase || w.kind == When::GetsTo) && w.number > 0 && std::lround(w.number) != std::lround(s.number)) continue;   // that phase only
        fire(cards, i, h);
    }
}
void EventRunner::tick(const std::vector<EventCard>& cards, double dt, EventHost& h) {
    time += dt;
    for (int i = 0; i < (int)cards.size(); i++) {
        const EventWhen& w = cards[i].when;
        if (w.kind == When::Every) {
            double every = std::max(0.1f, w.number), last = lastEvery.count(i) ? lastEvery[i] : 0;
            if (time - last >= every) { lastEvery[i] = time; fire(cards, i, h); }
        } else if (w.kind == When::After) {
            if (!lastEvery.count(i) && time >= w.number) { lastEvery[i] = time; fire(cards, i, h); }
        } else if (w.kind == When::CountReaches) {
            bool reached = h.count(w.target) >= (int)w.number;
            if (reached && !countDone.count(i)) { countDone.insert(i); fire(cards, i, h); }
            else if (!reached) countDone.erase(i);
        }
    }
    // actions that were waiting
    std::vector<Waiting> due, later;
    for (const Waiting& wt : waiting) (wt.at <= time ? due : later).push_back(wt);
    waiting = later;
    for (const Waiting& wt : due) if (wt.card < (int)cards.size()) runFrom(cards, wt.card, wt.next, h);
}

} // namespace mc
