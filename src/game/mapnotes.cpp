// mapnotes.cpp : see mapnotes.h
#include "mapnotes.h"
#include "game.h"
#include "../core/vfs.h"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace mc {

const char* areaKindName(AreaKind k) {
    static const char* n[] = { "House", "Shop", "Inn", "Plaza", "Field", "Forest", "Water", "Other" };
    int i = (int)k; return i >= 0 && i < (int)AreaKind::COUNT ? n[i] : "Other";
}
uint32_t areaKindColor(AreaKind k) {   // ochre, rust, wine, stone, wheat, moss, slate, ink
    static const uint32_t c[] = { 0x3A78B0, 0x2A4A9A, 0x3A2A7A, 0x7A8890, 0x4AA8C8, 0x3A7A4A, 0x8A6A4A, 0x50504A };
    int i = (int)k; return i >= 0 && i < (int)AreaKind::COUNT ? c[i] : c[7];
}

bool areaContains(const MapArea& a, double x, double z) { return outlineContains(a.pts, x, z); }
bool outlineContains(const std::vector<MapPt>& pts, double x, double z) {
    bool in = false; size_t n = pts.size(); if (n < 3) return false;
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const MapPt& p = pts[i]; const MapPt& q = pts[j];
        if ((p.z > z) != (q.z > z) && x < (q.x - p.x) * (z - p.z) / (q.z - p.z) + p.x) in = !in;
    }
    return in;
}

static void putPts(std::ostream& f, const std::vector<MapPt>& v) { f << v.size(); for (const MapPt& p : v) f << " " << p.x << " " << p.z; }
static bool getPts(std::istream& l, std::vector<MapPt>& v) {
    size_t n = 0; if (!(l >> n) || n > 100000) return false; v.resize(n);
    for (MapPt& p : v) if (!(l >> p.x >> p.z)) return false;
    return true;
}

bool MapNotes::save(const std::string& path) const {
    SafeOut f(path); if (!f) return false;
    f.precision(10);
    f << "mapnotes 1\nnext " << nextId << "\n";
    for (const MapArea& a : areas) if (a.pts.size() >= 3) { f << "area " << a.id << " " << (int)a.kind << " " << (a.onMap ? 1 : 0) << " " << escText(a.name) << " "; putPts(f, a.pts); f << "\n"; }
    for (const MapPath& p : paths) if (p.pts.size() >= 2) { f << "path " << p.id << " " << p.width << " " << escText(p.name) << " "; putPts(f, p.pts); f << "\n"; }
    for (const MapLabel& l : labels) f << "label " << l.id << " " << (int)l.size << " " << l.at.x << " " << l.at.z << " " << escText(l.text) << "\n";
    return f.done();
}

bool MapNotes::load(const std::string& path) {
    areas.clear(); paths.clear(); labels.clear(); nextId = 1;
    VIn f(path); if (!f) return true;   // (through the VFS: a built game reads its worlds from the pak)
    std::string line; int top = 0;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream l(line); std::string k; l >> k;
        if (k == "next") l >> nextId;
        else if (k == "area") { MapArea a; int kind = 0, on = 1; std::string nm; if (l >> a.id >> kind >> on >> nm && getPts(l, a.pts) && a.pts.size() >= 3) { a.kind = (AreaKind)std::clamp(kind, 0, (int)AreaKind::COUNT - 1); a.onMap = on != 0; a.name = unescText(nm); top = std::max(top, a.id); areas.push_back(a); } }
        else if (k == "path") { MapPath p; std::string nm; if (l >> p.id >> p.width >> nm && getPts(l, p.pts) && p.pts.size() >= 2) { p.name = unescText(nm); p.width = std::clamp(p.width, 0.5f, 64.f); top = std::max(top, p.id); paths.push_back(p); } }
        else if (k == "label") { MapLabel b; int sz = 1; std::string tx; if (l >> b.id >> sz >> b.at.x >> b.at.z >> tx) { b.size = (LabelSize)std::clamp(sz, 0, 2); b.text = unescText(tx); top = std::max(top, b.id); labels.push_back(b); } }
    }
    nextId = std::max(nextId, top + 1);
    return true;
}

}
