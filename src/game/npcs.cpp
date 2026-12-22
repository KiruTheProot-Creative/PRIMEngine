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
    SafeOut f(path); if (!f) return false;
    f << "npcs 1\n";
    for (const NpcDef& n : npcs) {
        f << "npc " << tok(n.id) << "\n name " << tok(n.name) << "\n body " << tok(n.bodyModel) << "\n hair " << tok(n.hairStyle) << "\n outfit " << tok(n.outfit)
          << "\n size " << n.size << "\n hairhidden " << (n.hairHidden ? 1 : 0) << "\n home " << n.homeArea << " " << n.bedId << " " << (n.bedPicked ? 1 : 0) << "\n world " << tok(n.world) << "\n";
        std::vector<NpcRoutineEntry> r = n.routine; sortDay(r);
        for (const NpcRoutineEntry& e : r) f << " at " << e.minute << " " << (int)e.act << " " << e.place.areaId << " " << e.place.spotId << "\n";
        for (const NpcLine& l : n.lines) {
            f << " line " << l.fromMinute << " " << l.toMinute << " " << tok(l.quest) << " " << l.questStep << " " << (l.firstMeeting ? 1 : 0) << " " << tok(l.text) << "\n";
            for (const NpcAnswer& a : l.answers)
                f << " answer " << (a.act == NpcAnswerDo::StartQuest ? "start" : a.act == NpcAnswerDo::NextStep ? "next" : "none") << " " << tok(a.quest) << " " << a.step << " " << tok(a.text) << " " << tok(a.reply) << "\n";
        }
        f << " fear " << (int)n.fear << " " << tok(n.fearClip) << " " << n.fearAt << "\n swallowed " << (n.swallowed ? 1 : 0) << "\nend\n";
    }
    return f.done();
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
        else if (k == "size") { float v = 1; if (l >> v) n->size = std::clamp(v, 0.6f, 1.4f); }
        else if (k == "hairhidden") { int v = 0; l >> v; n->hairHidden = v != 0; }
        else if (k == "home") { l >> n->homeArea >> n->bedId; int pk = 0; n->bedPicked = (l >> pk) && pk != 0; }   // (older files: no third number - not picked)
        else if (k == "world") { std::string v; l >> v; n->world = untok(v); }
        else if (k == "at") { NpcRoutineEntry e; int act = 1; if (l >> e.minute >> act >> e.place.areaId >> e.place.spotId) { e.minute = std::clamp(e.minute, 0, 1439); e.act = (NpcActivity)std::clamp(act, 0, (int)NpcActivity::COUNT - 1); n->routine.push_back(e); } }
        else if (k == "answer") {   // (belongs to the line before it)
            NpcAnswer a; std::string act, q, tx, rp;
            if (!n->lines.empty() && l >> act >> q >> a.step >> tx >> rp) {
                a.act = act == "start" ? NpcAnswerDo::StartQuest : act == "next" ? NpcAnswerDo::NextStep : NpcAnswerDo::None; a.quest = untok(q); a.text = untok(tx); a.reply = untok(rp);
                n->lines.back().answers.push_back(a);
            }
        }
        else if (k == "line") { NpcLine t; int first = 0; std::string q, tx; if (l >> t.fromMinute >> t.toMinute >> q >> t.questStep >> first >> tx) { t.quest = untok(q); t.firstMeeting = first != 0; t.text = untok(tx); n->lines.push_back(t); } }
        else if (k == "swallowed") { int v = 0; l >> v; n->swallowed = v != 0; }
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

BedReport assignBeds(NpcBook& book, const MapNotes& notes, const std::vector<WorldObject>& objects, const std::string& world) {
    BedReport r; std::vector<uint32_t> taken;
    auto home = [&](int id) -> const MapArea* { for (const MapArea& a : notes.areas) if (a.id == id) return &a; return nullptr; };
    std::vector<int> counted;
    std::vector<NpcDef*> order;   // (picked beds first, then the rest; each in book order)
    for (NpcDef& n : book.npcs) if (n.bedPicked) order.push_back(&n);
    for (NpcDef& n : book.npcs) if (!n.bedPicked) order.push_back(&n);
    for (NpcDef* np : order) {
        NpcDef& n = *np;
        if (!world.empty() && !n.world.empty() && n.world != world) continue;   // (they live in another world: its areas and beds aren't these)
        const MapArea* h = n.homeArea ? home(n.homeArea) : nullptr;
        if (!h) { n.bedId = 0; continue; }
        r.residents++;
        std::vector<uint32_t> beds = bedsInArea(*h, objects);
        if (std::find(counted.begin(), counted.end(), h->id) == counted.end()) { counted.push_back(h->id); r.beds += (int)beds.size(); }
        auto free = [&](uint32_t b) { return std::find(taken.begin(), taken.end(), b) == taken.end(); };
        bool keep = n.bedId && std::find(beds.begin(), beds.end(), n.bedId) != beds.end() && free(n.bedId);
        if (!keep) { n.bedId = 0; n.bedPicked = false; for (uint32_t b : beds) if (free(b)) { n.bedId = b; break; } }   // (a picked bed that is gone or someone else's: back to the first free one)
        if (n.bedId) taken.push_back(n.bedId); else r.homeless.push_back(n.id);
    }
    return r;
}

MapPt areaPointFor(const MapArea& a, int slot) {
    if (a.pts.empty()) return {};
    double cx = 0, cz = 0, x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
    for (const MapPt& p : a.pts) { cx += p.x; cz += p.z; x0 = std::min(x0, p.x); z0 = std::min(z0, p.z); x1 = std::max(x1, p.x); z1 = std::max(z1, p.z); }
    MapPt c{ cx / a.pts.size(), cz / a.pts.size() };
    if (!areaContains(a, c.x, c.z)) {   // (an L shape: its middle is outside - the inside point nearest it, on a half-block grid)
        double best = 1e300; MapPt b = c;
        for (double x = x0 + 0.25; x < x1; x += 0.5) for (double z = z0 + 0.25; z < z1; z += 0.5)
            if (areaContains(a, x, z)) { double d = (x - c.x) * (x - c.x) + (z - c.z) * (z - c.z); if (d < best) { best = d; b = { x, z }; } }
        c = b;
    }
    if (slot <= 0) return c;
    int found = 0;   // (the slot-th inside point of a spiral around it, a block apart)
    for (int j = 1; j < 400; j++) {
        double r = 1.0 * std::sqrt((double)j), t = j * 2.39996322972865;
        MapPt p{ c.x + r * std::cos(t), c.z + r * std::sin(t) };
        if (areaContains(a, p.x, p.z) && ++found == slot) return p;
    }
    return c;
}

bool npcFloorNear(int x, int z, double refY, const std::function<bool(int, int, int)>& solid, int span, double& y) {
    int y0 = (int)std::floor(refY);
    for (int d = 0; d <= span; d++)
        for (int sgn : { -1, 1 }) {
            if (d == 0 && sgn > 0) continue;
            int t = y0 + d * sgn;
            if (solid(x, t - 1, z) && !solid(x, t, z) && !solid(x, t + 1, z)) { y = t; return true; }
        }
    return false;
}

MapPt npcWanderTarget(const MapArea& a, uint32_t seed) {
    if (a.pts.empty()) return {};
    double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
    for (const MapPt& p : a.pts) { x0 = std::min(x0, p.x); z0 = std::min(z0, p.z); x1 = std::max(x1, p.x); z1 = std::max(z1, p.z); }
    uint32_t h = seed * 2654435761u + 0x9E3779B9u;
    auto next = [&]() { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return (h & 0xFFFFFF) / double(0x1000000); };
    for (int t = 0; t < 64; t++) { MapPt p{ x0 + (x1 - x0) * next(), z0 + (z1 - z0) * next() }; if (areaContains(a, p.x, p.z)) return p; }
    return areaPointFor(a, 0);
}

bool npcStepOk(const MapArea& a, double x, double z, int floorY, const std::function<bool(int, int, int)>& solid, double radius) {
    if (!areaContains(a, x, z)) return false;
    int bx = (int)std::floor(x), bz = (int)std::floor(z);
    if (!solid(bx, floorY - 1, bz)) return false;   // (a floor under their middle)
    const double ox[5] = { 0, -radius, radius, -radius, radius }, oz[5] = { 0, -radius, -radius, radius, radius };
    for (int k = 0; k < 5; k++) {   // (their middle and corners: inside the outline, two free blocks)
        double px = x + ox[k], pz = z + oz[k]; if (k && !areaContains(a, px, pz)) return false;
        int cx = (int)std::floor(px), cz = (int)std::floor(pz);
        if (solid(cx, floorY, cz) || solid(cx, floorY + 1, cz)) return false;
    }
    return true;
}

NpcSpot npcPlaceAt(const NpcDef& n, int minute, const MapNotes& notes, const std::vector<WorldObject>& objects, int slot) {
    NpcSpot s; const NpcRoutineEntry* e = routineAt(n, minute);
    s.act = e ? e->act : NpcActivity::Stand;
    auto areaMid = [&](int id) {
        for (const MapArea& a : notes.areas) if (a.id == id && !a.pts.empty()) {
            MapPt p = areaPointFor(a, slot); s.ok = true; s.pos = { p.x, std::numeric_limits<double>::quiet_NaN(), p.z }; return true;
        }
        return false;
    };
    auto obj = [&](uint32_t id, ObjKind k) -> const WorldObject* { for (const WorldObject& o : objects) if (o.id == id && o.kind == k) return &o; return nullptr; };
    bool atHome = !e || (!e->place.spotId && (!e->place.areaId || e->place.areaId == n.homeArea));   // (home: "Home", or their house picked from the areas)
    if (s.act == NpcActivity::Sleep && n.bedId && atHome) if (const WorldObject* b = obj(n.bedId, ObjKind::Bed)) { s.ok = true; s.pos = bedLieWorld(*b); s.yawDeg = bedLieYawDeg(*b); s.lying = true; return s; }
    if (e && e->place.spotId) { if (const WorldObject* sp = obj(e->place.spotId, ObjKind::Spot)) { s.ok = true; s.pos = sp->pos; s.yawDeg = sp->yaw + sp->spot.faceYaw; return s; } }
    if (e && e->place.areaId) { if (areaMid(e->place.areaId)) return s; }
    if (n.homeArea) areaMid(n.homeArea);
    return s;
}

NpcDef npcNewVillager(const std::string& name) {
    NpcDef n; n.name = name;
    n.routine = { { 7 * 60, {}, NpcActivity::Stand }, { 22 * 60, {}, NpcActivity::Sleep } };
    return n;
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
