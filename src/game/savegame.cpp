// savegame.cpp : the game's saves (savegame.h)
#include "savegame.h"
#include "../core/vfs.h"
#include <cctype>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace mc {

static std::string slotBase(const std::string& dir, int slot) { return dir + "/saves/slot_" + std::to_string(slot + 1); }
std::string saveSlotPath(const std::string& dir, int slot) { return slotBase(dir, slot) + ".txt"; }
std::string saveSlotPicture(const std::string& dir, int slot) { return slotBase(dir, slot) + ".png"; }

static std::string oneLine(std::string s) { for (char& c : s) if (c == '\n' || c == '\r') c = ' '; return s.empty() ? "-" : s; }
static std::string fromLine(const std::string& s) { return s == "-" ? std::string() : s; }

static const std::pair<const char*, std::set<uint32_t> WorldMemory::*> kIdSets[] = { { "w_hidden", &WorldMemory::hidden }, { "w_off", &WorldMemory::off }, { "w_locked", &WorldMemory::locked },
    { "w_held", &WorldMemory::held }, { "w_kicked", &WorldMemory::kicked }, { "w_triggered", &WorldMemory::triggered }, { "w_slain", &WorldMemory::slain } };

bool writeSave(const std::string& path, const SaveGame& g) {
    std::error_code ec; std::filesystem::create_directories(std::filesystem::u8path(path).parent_path(), ec);
    std::ostringstream f;
    f << "save 1\nhero " << oneLine(g.hero) << "\ntalent " << oneLine(g.talent) << (g.look.empty() ? "" : "\nlook " + oneLine(g.look)) << "\ndifficulty " << g.difficulty << (g.fallen ? "\nfallen " + oneLine(g.fell) : "") << "\nlevel " << g.level << "\nworld " << oneLine(g.world) << "\nregion " << oneLine(g.region)
      << "\nplayed " << g.played << "\nsaved_at " << g.savedAt << "\npos " << g.pos.x << " " << g.pos.y << " " << g.pos.z << " " << g.yaw
      << "\nhealth " << g.health << "\nmana " << g.mana << "\nquest " << (g.questOn ? 1 : 0) << "\nquest_name " << oneLine(g.questName)
      << "\nquest_objective " << oneLine(g.questObjective) << "\nquest_marker " << oneLine(g.questMarker) << "\n";
    for (const std::string& k : g.keys) f << "key " << oneLine(k) << "\n";
    for (auto& kv : g.shifter) { if (kv.second.wave > 1) f << "shifterwave " << kv.second.wave << " " << oneLine(kv.first) << "\n"; if (kv.second.rest > 0) f << "shifterrest " << kv.second.rest << " " << oneLine(kv.first) << "\n"; } if (!g.habits.empty()) f << "habits " << oneLine(g.habits) << "\n";
    for (auto& kv : g.shifter) f << "shifter " << kv.second.phase << " " << kv.second.looks << " " << kv.second.need << " " << (kv.second.beaten ? 1 : 0) << " " << oneLine(kv.first) << "\n";
    for (auto& kv : g.frozen) f << "frozen " << kv.second.minute << " " << kv.second.pos.x << " " << kv.second.pos.y << " " << kv.second.pos.z << " " << kv.second.yaw << " " << oneLine(kv.first) << "\n";
    for (auto& q : g.shrines) f << "shrine " << q.id << " " << q.off.x << " " << q.off.y << " " << q.off.z << " " << q.yaw << " " << oneLine(q.world + "|" + q.region + "|" + q.name) << "\n";
    if (!g.codex.empty()) f << "codex " << oneLine(g.codex) << "\n";
    for (const std::string& k : g.met) f << "met " << oneLine(k) << "\n";
    for (auto& c : g.counts) f << "count " << c.second << " " << oneLine(c.first) << "\n";
    if (g.hour >= 0) f << "hour " << g.hour << "\n";
    for (const std::string& k : g.flags) f << "flag " << oneLine(k) << "\n";
    for (const std::string& k : g.gone) f << "gone " << oneLine(k) << "\n";
    for (auto& w : g.taken) for (auto& t : w.second) f << "taken " << t.first << " " << t.second << " " << oneLine(w.first) << "\n";
    for (auto& w : g.worlds) {   // (each line after "in_world" belongs to that world)
        const WorldMemory& m = w.second;
        f << "in_world " << oneLine(w.first) << "\n";
        for (auto& b : m.broken) f << "w_broken " << b[0] << " " << b[1] << " " << b[2] << " " << b[3] << "\n";
        for (auto& q : m.fired) f << "w_fired " << q.card << " " << q.count << " " << (q.counted ? 1 : 0) << " " << oneLine(q.name) << "\n";
        for (auto& i : kIdSets) for (uint32_t id : m.*(i.second)) f << i.first << " " << id << "\n";
        for (auto& p : m.places) f << "w_place " << p.first << " " << p.second << "\n";
    }
    f << "bag\n" << g.bag << "end_bag\n";
    f << "quest_log\n" << g.questLog << "end_quest_log\n";
    f << "spells\n" << g.spells << "end_spells\n";
    f << "skills\n" << g.skills << "end_skills\n";
    SafeOut o(std::filesystem::u8path(path), std::ios::binary); if (!o) return false; o << f.str(); return o.done();   // (written whole, then put in place: a crash while saving leaves the old save)
}
bool readSave(const std::string& path, SaveGame& g) {
    g = SaveGame{};
    VIn f(path); if (!f) return false;
    std::string k; auto rest = [&]() { std::string v; f >> std::ws; std::getline(f, v); while (!v.empty() && v.back() == '\r') v.pop_back(); return v; };
    WorldMemory* in = nullptr;
    auto idSet = [&]() { if (in) for (auto& i : kIdSets) if (k == i.first) { uint32_t id = 0; f >> id; (in->*(i.second)).insert(id); return true; } return false; };
    while (f >> k) {
        if (k == "save") { int v; f >> v; }
        else if (k == "difficulty") { f >> g.difficulty; if (g.difficulty < 0 || g.difficulty > 5) g.difficulty = 2; } else if (k == "fallen") { g.fallen = true; g.fell = fromLine(rest()); }
        else if (k == "look") g.look = fromLine(rest()); else if (k == "hero") g.hero = fromLine(rest()); else if (k == "talent") g.talent = fromLine(rest()); else if (k == "level") f >> g.level;
        else if (k == "world") g.world = fromLine(rest()); else if (k == "region") g.region = fromLine(rest());
        else if (k == "played") f >> g.played; else if (k == "saved_at") f >> g.savedAt;
        else if (k == "pos") f >> g.pos.x >> g.pos.y >> g.pos.z >> g.yaw;
        else if (k == "health") f >> g.health; else if (k == "mana") f >> g.mana;
        else if (k == "quest") { int v = 0; f >> v; g.questOn = v != 0; }
        else if (k == "quest_name") g.questName = fromLine(rest()); else if (k == "quest_objective") g.questObjective = fromLine(rest()); else if (k == "quest_marker") g.questMarker = fromLine(rest());
        else if (k == "key") g.keys.insert(fromLine(rest()));
        else if (k == "shifter") { SaveGame::Shifted z; int b = 0; f >> z.phase >> z.looks >> z.need >> b; z.beaten = b != 0; z.phase = z.phase < 1 ? 1 : z.phase > 4 ? 4 : z.phase; { SaveGame::Shifted& to = g.shifter[fromLine(rest())]; z.wave = to.wave; z.rest = to.rest; to = z; } }
        else if (k == "shifterwave") { int n = 1; f >> n; g.shifter[fromLine(rest())].wave = n < 1 ? 1 : n > 2 ? 2 : n; } else if (k == "shifterrest") { double n = 0; f >> n; g.shifter[fromLine(rest())].rest = n > 0 && n < 7200 ? n : 0; } else if (k == "habits") g.habits = fromLine(rest());
        else if (k == "frozen") { SaveGame::Frozen z; f >> z.minute >> z.pos.x >> z.pos.y >> z.pos.z >> z.yaw; g.frozen[fromLine(rest())] = z; }
        else if (k == "shrine") { SaveGame::Shrine q; f >> q.id >> q.off.x >> q.off.y >> q.off.z >> q.yaw; const std::string v = rest(); const size_t a = v.find('|'), b = a == std::string::npos ? a : v.find('|', a + 1); if (b != std::string::npos) { q.world = v.substr(0, a); q.region = v.substr(a + 1, b - a - 1); q.name = v.substr(b + 1); g.shrines.push_back(q); } }
        else if (k == "codex") g.codex = fromLine(rest());
        else if (k == "met") g.met.insert(fromLine(rest()));
        else if (k == "count") { int n = 0; f >> n; g.counts[fromLine(rest())] = n; }
        else if (k == "hour") f >> g.hour; else if (k == "flag") g.flags.insert(fromLine(rest())); else if (k == "gone") g.gone.insert(fromLine(rest()));
        else if (k == "taken") { uint32_t id = 0; float t = -1; f >> id >> t; g.taken[fromLine(rest())][id] = t; }
        else if (k == "in_world") in = &g.worlds[fromLine(rest())];
        else if (k == "w_broken" && in) { std::array<int, 4> b{}; for (int& v : b) f >> v; in->broken.push_back(b); }
        else if (k == "w_fired" && in) { WorldMemory::Fired q; int c = 0; f >> q.card >> q.count >> c; q.counted = c != 0; q.name = fromLine(rest()); in->fired.push_back(q); }
        else if (k == "w_place" && in) { uint32_t id = 0; int p = 0; f >> id >> p; in->places[id] = p; }
        else if (idSet()) {}
        else if (k == "skills") { std::string line, b; std::getline(f, line); while (std::getline(f, line) && line != "end_skills") b += line + "\n"; g.skills = b; }
        else if (k == "spells") { std::string line, b; std::getline(f, line); while (std::getline(f, line) && line != "end_spells") b += line + "\n"; g.spells = b; }
        else if (k == "quest_log") { std::string line, b; std::getline(f, line); while (std::getline(f, line) && line != "end_quest_log") b += line + "\n"; g.questLog = b; }
        else if (k == "bag") { std::string line, b; std::getline(f, line); while (std::getline(f, line) && line != "end_bag") b += line + "\n"; g.bag = b; }
        else { std::string skip; std::getline(f, skip); }
    }
    g.used = true;
    return true;
}
bool deleteSave(const std::string& dir, int slot) {
    std::error_code ec; bool a = std::filesystem::remove(std::filesystem::u8path(saveSlotPath(dir, slot)), ec); std::filesystem::remove(std::filesystem::u8path(saveSlotPicture(dir, slot)), ec); std::filesystem::remove(std::filesystem::u8path(slotBase(dir, slot) + ".map"), ec);
    return a;
}

std::string playedText(double s) {
    long m = (long)(s / 60); char t[48];
    if (m >= 60) std::snprintf(t, sizeof t, "%ld h %02ld min played", m / 60, m % 60); else std::snprintf(t, sizeof t, "%ld min played", m);
    return t;
}
std::string savedWhenText(int64_t at, int64_t now, int off) {
    if (at <= 0) return "";
    int64_t dayA = (at + off * 60) / 86400, dayN = (now + off * 60) / 86400, days = dayN - dayA;
    int64_t local = (at + off * 60) % 86400; if (local < 0) local += 86400;
    char t[48];
    if (days <= 0) std::snprintf(t, sizeof t, "Saved today, %02d:%02d", (int)(local / 3600), (int)(local / 60 % 60));
    else if (days == 1) std::snprintf(t, sizeof t, "Saved yesterday, %02d:%02d", (int)(local / 3600), (int)(local / 60 % 60));
    else if (days < 14) std::snprintf(t, sizeof t, "Saved %d days ago", (int)days);
    else std::snprintf(t, sizeof t, "Saved %d weeks ago", (int)(days / 7));
    return t;
}
std::string randomKeeperName(uint32_t seed) {
    static const char* a[] = { "Ar", "Mi", "Ser", "Tov", "El", "Ha", "Bren", "Cal", "Ys", "Dun", "Ro", "Fen", "Ila", "Kas", "Vel", "Or" };
    static const char* b[] = { "en", "ra", "ith", "a", "wyn", "dric", "ane", "is", "olt", "ia", "mar", "et", "un", "ver", "is", "ael" };
    uint32_t x = seed * 2654435761u + 12345; x ^= x >> 13; x *= 0x5bd1e995; x ^= x >> 15;
    return std::string(a[x % 16]) + b[(x >> 8) % 16];
}
std::string keeperNameTyped(const std::string& name, unsigned c, size_t maxLetters) {
    if (name.size() >= maxLetters || c >= 128) return name;
    bool ok = std::isalpha((int)c) || ((c == ' ' || c == '\'' || c == '-') && !name.empty() && name.back() != ' ');
    return ok ? name + (char)c : name;
}

}
