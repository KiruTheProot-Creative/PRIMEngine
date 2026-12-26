#pragma once
// Game logic (G3): event cards. "When <something happens> - only if <conditions> - do <actions, in order>".
// Objects are named in the cards (all objects with that name are meant). Plain C++, tested on Linux.
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mc {

enum class When { GameStarts, EnterZone, LeaveZone, Touch, Shot, Pickup, DoorOpens, DoorCloses, Dies, Every, After, CountReaches, Defeated, ZoneCleared,
                  FightStarts, BossPhase, CountdownOver, Scanned, Broken, ChestOpened, LeverPulled, LeverBack, BeaconLit, Pressed, Released, GetsTo, COUNT };   // Pressed, Released: a button or a floor plate; GetsTo: a contraption stops at a place (number: which, 0 any)
                    // Scanned: the player finished scanning an object (after its text is closed)   // bosses: the fight of an enemy starts, it reaches a phase (number: which, 0 any); the countdown runs out   // Defeated: an enemy (by name, or its type); ZoneCleared: every enemy in a zone
enum class If { HasKey, NoKey, CountAtLeast, FlagOn, FlagOff, HealthBelow, IsAt, COUNT };   // IsAt: a contraption stands at a place; a plate, lever, door: 1 up / back / shut, 2 down / pulled / open
enum class Do { Message, OpenDoor, CloseDoor, LockDoor, UnlockDoor, MovePlatform, Show, Hide, LightOn, LightOff, Particles, Teleport,
                Heal, Hurt, Kill, Checkpoint, GiveKey, TakeKey, AddCount, FlagOn, FlagOff, Wait, Win,
                HudShow, HudHide, HudFlash,
                StartFight, Shake, Countdown, StopCountdown, PlayMusic, StopMusic, VisorEffect, PlayCutscene, UnlockSite, LockSite,
                SetQuest, QuestMarker, QuestDone, QuestNext, GiveItem, GiveGold, TurnTo, COUNT };   // QuestNext: the quest's current objective done (name: the quest); GiveItem: name its id, number how many   // the quest under the minimap: its name and objective, its marker (an object), finished   // UnlockSite / LockSite: a landing site on the gunship's travel map (name: the site's name)   // VisorEffect: something on the visor's glass (text: which, glassHitNames(); number: how strong)   // HUD: an element on the player's HUD, by name; StartFight: a boss

// kinds kept only so older event files keep their numbers: the Metroid parts are gone (shots, scans, enemies and bosses, the HUD, visors,
// cutscenes, the gunship's landing sites). The editor doesn't offer them and the game does nothing for them (enemies, the HUD and
// cutscenes come back rebuilt)
inline bool retiredWhen(When w) { return w == When::Shot || w == When::FightStarts || w == When::BossPhase || w == When::Scanned; }
inline bool retired(If) { return false; }
inline bool retired(When w);
inline bool retired(Do d);
inline bool retiredDo(Do d) { return d == Do::HudShow || d == Do::HudHide || d == Do::HudFlash || d == Do::StartFight || d == Do::VisorEffect || d == Do::PlayCutscene || d == Do::UnlockSite || d == Do::LockSite; }
inline bool retired(When w) { return retiredWhen(w); }
inline bool retired(Do d) { return retiredDo(d); }

// what each kind needs: an object (and which kind of object), a name, a text, a number
struct Need { const char* label; bool object = false, name = false, text = false, number = false; const char* objectKind = ""; const char* numberLabel = ""; };
const Need& needOf(When w);
const Need& needOf(If c);
const Need& needOf(Do d);

struct EventWhen { When kind = When::EnterZone; std::string target; float number = 1; };
struct EventIf { If kind = If::HasKey; std::string name; float number = 1; };
struct EventDo { Do kind = Do::Message; std::string target, text; float number = 1; };
struct EventCard {
    std::string name = "New event";
    bool enabled = true, once = false;
    EventWhen when; std::vector<EventIf> ifs; std::vector<EventDo> dos;
};

// the card as one sentence: "When the player walks into Hall, only if ...: open Gate, wait 2 s, show \"Hi\"."
std::string describe(const EventCard& c);

bool saveEvents(const std::string& path, const std::vector<EventCard>& cards);
bool loadEvents(const std::string& path, std::vector<EventCard>& cards);

// something that happened in the game (subject: the object's name, or a pickup / key / counter name)
struct EventSignal { When kind; std::string subject, also; float number = 0; };   // number: a boss phase   // also: a second name that may match (a pickup's "Gem" besides its object name)

// what the game answers and does for the cards
struct EventHost {
    virtual ~EventHost() = default;
    virtual bool hasKey(const std::string& name) = 0;
    virtual int count(const std::string& name) = 0;
    virtual float health() = 0;
    virtual int place(const std::string&) { return 0; }   // which place it stands at (1 ...; 0: on its way, or there is no such thing)
    virtual void run(const EventDo& action) = 0;
};

class EventRunner {
public:
    std::set<std::string> flags;
    void start(const std::vector<EventCard>& cards, EventHost& host);   // Play begins: "game starts" cards run
    // ... coming back to a world: what had run there before is remembered first (an "only once" card stays done; a counter stays counted)
    void start(const std::vector<EventCard>& cards, EventHost& host, const std::map<int, int>& firedBefore, const std::set<int>& countedBefore);
    const std::map<int, int>& firedCounts() const { return fires; }
    const std::set<int>& countersDone() const { return countDone; }
    void signal(const std::vector<EventCard>& cards, const EventSignal& s, EventHost& host);
    void tick(const std::vector<EventCard>& cards, double dt, EventHost& host);   // timers, waiting actions, counters
    int firedCount(int card) const { auto it = fires.find(card); return it == fires.end() ? 0 : it->second; }
private:
    double time = 0;
    std::map<int, int> fires; std::map<int, double> lastEvery; std::set<int> countDone;
    struct Waiting { double at; int card; size_t next; };
    std::vector<Waiting> waiting;
    bool conditions(const EventCard& c, EventHost& host);
    void fire(const std::vector<EventCard>& cards, int i, EventHost& host);
    void runFrom(const std::vector<EventCard>& cards, int card, size_t from, EventHost& host);
};

} // namespace mc
