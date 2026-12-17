// npcs.cpp : see npcs.h
#include "npcs.h"
#include "game.h"
#include "../core/vfs.h"
#include <algorithm>
#include <limits>
#include <cctype>
#include <fstream>
#include <sstream>

namespace mc {

const char* npcActivityName(NpcActivity a) {
    static const char* n[] = { "Sleep", "Stand", "Work", "Wander", "Sit" };
    int i = (int)a; return i >= 0 && i < (int)NpcActivity::COUNT ? n[i] : "Stand";
}
const char* npcFearName(NpcFear f) {
    static const char* n[] = { "Fleeing", "Looking back", "Flinching", "Their own" };
    int i = (int)f; return i >= 0 && i < (int)NpcFear::COUNT ? n[i] : "Fleeing";
}

static std::string tok(const std::string& s) { return s.empty() ? "-" : escText(s); }
static std::string untok(const std::string& s) { return s == "-" ? std::string() : unescText(s); }
static void sortDay(std::vector<NpcRoutineEntry>& r) { std::stable_sort(r.begin(), r.end(), [](const NpcRoutineEntry& a, const NpcRoutineEntry& b) { return a.minute < b.minute; }); }

bool NpcBook::save(const std::string& path) const {
    std::ofstream f(path); if (!f) return false;
    f << "npcs 1\n";
    for (const NpcDef& n : npcs) {
        f << "npc " << tok(n.id) << "\n name " << tok(n.name) << "\n body " << tok(n.bodyModel) << "\n hair " << tok(n.hairStyle) << "\n outfit " << tok(n.outfit)
          << "\n hairhidden " << (n.hairHidden ? 1 : 0) << "\n home " << n.homeArea << " " << n.bedId << "\n";
        std::vector<NpcRoutineEntry> r = n.routine; sortDay(r);
        for (const NpcRoutineEntry& e : r) f << " at " << e.minute << " " << (int)e.act << " " << e.place.areaId << " " << e.place.spotId << "\n";
        for (const NpcLine& l : n.lines) f << " line " << l.fromMinute << " " << l.toMinute << " " << tok(l.quest) << " " << l.questStep << " " << (l.firstMeeting ? 1 : 0) << " " << tok(l.text) << "\n";
        f << " fear " << (int)n.fear << " " << tok(n.fearClip) << " " << n.fearAt << "\nend\n";
    }
    return (bool)f;
}

bool NpcBook::load(const std::string& path) {
    npcs.clear();
    VIn f(path); if (!f) return true;
    std::string line; NpcDef* n = nullptr;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream l(line); std::string k; l >> k; std::string a;
        if (k == "npc") { l >> a; npcs.push_back(NpcDef{}); n = &npcs.back(); n->id = untok(a); continue; }
        if (k == "end") { if (n) sortDay(n->routine); n = nullptr; continue; }
        if (!n) continue;
        if (k == "name") { l >> a; n->name = untok(a); }
        else if (k == "body") { l >> a; n->bodyModel = untok(a); }
        else if (k == "hair") { l >> a; n->hairStyle = untok(a); }
        else if (k == "outfit") { l >> a; n->outfit = untok(a); }
        else if (k == "hairhidden") { int v = 0; l >> v; n->hairHidden = v != 0; }
        else if (k == "home") l >> n->homeArea >> n->bedId;
        else if (k == "at") { NpcRoutineEntry e; int act = 1; if (l >> e.minute >> act >> e.place.areaId >> e.place.spotId) { e.minute = std::clamp(e.minute, 0, 1439); e.act = (NpcActivity)std::clamp(act, 0, (int)NpcActivity::COUNT - 1); n->routine.push_back(e); } }
        else if (k == "line") { NpcLine t; int first = 0; std::string q, tx; if (l >> t.fromMinute >> t.toMinute >> q >> t.questStep >> first >> tx) { t.quest = untok(q); t.firstMeeting = first != 0; t.text = untok(tx); n->lines.push_back(t); } }
        else if (k == "fear") { int fk = 0; std::string c; if (l >> fk >> c >> n->fearAt) { n->fear = (NpcFear)std::clamp(fk, 0, (int)NpcFear::COUNT - 1); n->fearClip = untok(c); } }
    }
    for (NpcDef& d : npcs) sortDay(d.routine);
    return true;
}

NpcDef* NpcBook::find(const std::string& id) { for (NpcDef& n : npcs) if (n.id == id) return &n; return nullptr; }

std::string NpcBook::newId(const std::string& name) const {
    std::string b; for (char c : name) { unsigned char u = (unsigned char)c; if (std::isalnum(u)) b += (char)std::tolower(u); else if (!b.empty() && b.back() != '_') b += '_'; }
    while (!b.empty() && b.back() == '_') b.pop_back(); if (b.empty()) b = "npc";
    auto used = [&](const std::string& s) { for (const NpcDef& n : npcs) if (n.id == s) return true; return false; };
    if (!used(b)) return b;
    for (int i = 2;; i++) { std::string t = b + "_" + std::to_string(i); if (!used(t)) return t; }
}

std::vector<uint32_t> bedsInArea(const MapArea& a, const std::vector<WorldObject>& objects) {
    std::vector<uint32_t> v;
    for (const WorldObject& o : objects) if (o.kind == ObjKind::Bed && areaContains(a, o.pos.x, o.pos.z)) v.push_back(o.id);
    std::sort(v.begin(), v.end());
    return v;
}

BedReport assignBeds(NpcBook& book, const MapNotes& notes, const std::vector<WorldObject>& objects) {
    BedReport r; std::vector<uint32_t> taken;
    auto home = [&](int id) -> const MapArea* { for (const MapArea& a : notes.areas) if (a.id == id) return &a; return nullptr; };
    std::vector<int> counted;
    for (NpcDef& n : book.npcs) {
        const MapArea* h = n.homeArea ? home(n.homeArea) : nullptr;
        if (!h) { n.bedId = 0; continue; }
        r.residents++;
        std::vector<uint32_t> beds = bedsInArea(*h, objects);
        if (std::find(counted.begin(), counted.end(), h->id) == counted.end()) { counted.push_back(h->id); r.beds += (int)beds.size(); }
        auto free = [&](uint32_t b) { return std::find(taken.begin(), taken.end(), b) == taken.end(); };
        bool keep = n.bedId && std::find(beds.begin(), beds.end(), n.bedId) != beds.end() && free(n.bedId);
        if (!keep) { n.bedId = 0; for (uint32_t b : beds) if (free(b)) { n.bedId = b; break; } }
        if (n.bedId) taken.push_back(n.bedId); else r.homeless.push_back(n.id);
    }
    return r;
}

NpcSpot npcPlaceAt(const NpcDef& n, int minute, const MapNotes& notes, const std::vector<WorldObject>& objects) {
    NpcSpot s; const NpcRoutineEntry* e = routineAt(n, minute);
    s.act = e ? e->act : NpcActivity::Stand;
    auto areaMid = [&](int id) {
        for (const MapArea& a : notes.areas) if (a.id == id && !a.pts.empty()) {
            double x = 0, z = 0; for (const MapPt& p : a.pts) { x += p.x; z += p.z; }
            s.ok = true; s.pos = { x / a.pts.size(), std::numeric_limits<double>::quiet_NaN(), z / a.pts.size() }; return true;
        }
        return false;
    };
    auto obj = [&](uint32_t id, ObjKind k) -> const WorldObject* { for (const WorldObject& o : objects) if (o.id == id && o.kind == k) return &o; return nullptr; };
    if (e && e->place.spotId) { if (const WorldObject* sp = obj(e->place.spotId, ObjKind::Spot)) { s.ok = true; s.pos = sp->pos; s.yawDeg = sp->yaw + sp->spot.faceYaw; return s; } }
    if (e && e->place.areaId) { if (areaMid(e->place.areaId)) return s; }
    if (s.act == NpcActivity::Sleep && n.bedId) if (const WorldObject* b = obj(n.bedId, ObjKind::Bed)) { s.ok = true; s.pos = bedLieWorld(*b); s.yawDeg = bedLieYawDeg(*b); s.lying = true; return s; }
    if (n.homeArea) areaMid(n.homeArea);
    return s;
}

const NpcRoutineEntry* routineAt(const NpcDef& n, int m) {
    if (n.routine.empty()) return nullptr;
    const NpcRoutineEntry* best = nullptr;   // (the latest at or before m; none: the day's latest, from the night before)
    const NpcRoutineEntry* last = nullptr;
    for (const NpcRoutineEntry& e : n.routine) {
        if (!last || e.minute >= last->minute) last = &e;
        if (e.minute <= m && (!best || e.minute >= best->minute)) best = &e;
    }
    return best ? best : last;
}

}
