#include "cutscene.h"
#include "../core/json.h"
#include <algorithm>
#include <cmath>

namespace mc {

static bool ends(const std::string& s, const char* e) { const std::string q = e; return s.size() >= q.size() && !s.compare(s.size() - q.size(), q.size(), q); }

bool Cutscene::load(const std::string& text) {
    *this = Cutscene{}; if (text.find("\"camera\"") == std::string::npos || text.find("\"clips\"") == std::string::npos) return false;
    Json j; if (!parseJson(text, j) || j["camera"].type != Json::Array) return false;
    for (const auto& kv : j.o) {   // who is who: the one with clips, the one who walks
        const Json& q = kv.second; if (q.type != Json::Object) continue;
        if (q["clips"].type == Json::Array) { z = q["z"].num(z); turnAfter = ""; for (const auto& w : q.o) if (w.first.find("turn") != std::string::npos) turnAfter = w.second.str(); for (const Json& c : q["clips"].a) clips.push_back({ c["frame"].num(), c["clip"].str() }); }
        if (q.has("walks_from_z")) { from = q["walks_from_z"].num(from); to = q["stops_at_z"].num(to); walk = q["frames"].num(walk); }
    }
    if (clips.empty()) return false; { const size_t u = clips[0].name.find('_'); if (u == std::string::npos) return false; prefix = clips[0].name.substr(0, u + 1); }
    for (const Json& c : j["camera"].a) { std::vector<Key> v; for (const Json& k : c["keys"].a) { Key q; q.frame = k["frame"].num(); const Json& e = k["eye"]; const Json& a = k["looks_at"]; q.eye = { e[0].num(), e[1].num(), e[2].num() }; q.at = { a[0].num(), a[1].num(), a[2].num() }; q.fov = k["fov"].num(40); v.push_back(q); } if (!v.empty()) cuts.push_back(v); }
    if (cuts.empty()) return false;
    for (const Json& l : j["text"].a) {
        Line q; q.opens = l["opens"].num(); q.text = l["text"].str(); for (char& ch : q.text) if (ch == '\n') ch = ' ';
        for (const Json& w : l["key_words"].a) { const size_t p = q.text.find(w.str()); if (p != std::string::npos && !w.str().empty()) q.text = q.text.substr(0, p) + "*" + w.str() + "*" + q.text.substr(p + w.str().size()); }
        q.holds = 1e18; for (const Clip& c : clips) if (c.frame > q.opens && !ends(c.name, "_loop") && !ends(c.name, "_idle")) q.holds = std::min(q.holds, c.frame - 1);   // (until something new happens: a clip that isn't just waiting, or a cut)
        for (const auto& v : cuts) if (v[0].frame > q.opens) q.holds = std::min(q.holds, v[0].frame - 1); lines.push_back(q);
    }
    tag = j["name_tag"].str(); title = j["title"]["frame"].num(); small_ = j["title"]["small"].str(); big = j["title"]["big"].str(); end = j["end"].num(cuts.back().back().frame);
    const Json& r = j["reveal"]; starts = r["starts"].num(end); slam = r["slam"].num(); relight = r["torches_come_back_red"].num(slam); outNear = 1e9; outFar = 0; for (const auto& kv : r["torches_go_out"].o) { outNear = std::min(outNear, kv.second.num()); outFar = std::max(outFar, kv.second.num()); } if (outNear > outFar) outNear = outFar;
    const Json& f = r["fire_along_the_blade_px"]; fireAt = f["starts_at"].num(6); for (size_t i = 0; i < f["frames"].size() && i < f["reached"].size(); i++) fire.push_back({ (float)f["frames"][i].num(), (float)f["reached"][i].num() });
    return true;
}
int Cutscene::clipAt(double f) const { int k = 0; for (int i = 0; i < (int)clips.size(); i++) if (clips[i].frame <= f + 1e-9) k = i; return k; }
int Cutscene::cutAt(double f) const { int k = 0; for (int i = 0; i < (int)cuts.size(); i++) if (cuts[i][0].frame <= f + 1e-9) k = i; return k; }
void Cutscene::camera(double f, V3& eye, V3& at, double& fov) const {
    const std::vector<Key>& v = cuts[cutAt(f)]; if (f <= v[0].frame || v.size() < 2) { eye = v[0].eye; at = v[0].at; fov = v[0].fov; return; } size_t i = 0; while (i + 2 < v.size() && f > v[i + 1].frame) i++;
    const double w = std::max(1e-6, v[i + 1].frame - v[i].frame), t = std::clamp((f - v[i].frame) / w, 0.0, 1.0);
    // through the keys without stopping at each: a curve whose speed at a key is that of its neighbours (none at the cut's ends)
    auto slope = [&](size_t k, auto get) { if (k == 0 || k + 1 >= v.size()) return get(v[k]) * 0.0; return (get(v[k + 1]) - get(v[k - 1])) * (1 / (v[k + 1].frame - v[k - 1].frame)); };
    auto run = [&](auto get) { const double a = t * t * (3 - 2 * t), b = t * (1 - t) * (1 - t), c = t * t * (t - 1); return get(v[i]) * (1 - a) + get(v[i + 1]) * a + slope(i, get) * (b * w) + slope(i + 1, get) * (c * w); };
    eye = run([](const Key& k) { return k.eye; }); at = run([](const Key& k) { return k.at; }); fov = run([](const Key& k) { return k.fov; });
}
double Cutscene::fireTo(double f) const { f -= starts; if (fire.empty() || f < fire[0].first) return 0; for (size_t i = 1; i < fire.size(); i++) if (f <= fire[i].first) return fire[i - 1].second + (fire[i].second - fire[i - 1].second) * (f - fire[i - 1].first) / std::max(1e-6f, fire[i].first - fire[i - 1].first); return fire.back().second; }

int CutsceneRun::step(const Cutscene& c, double dt) {
    if (!on || over) return 0; double to = t + dt * 24; int did = 0;
    if (open && line >= 0 && line < (int)c.lines.size()) to = std::min(to, std::max(t, c.lines[line].holds));   // (still talking: the clock waits)
    if (!open && line + 1 < (int)c.lines.size() && to >= c.lines[line + 1].opens) { to = std::max(t, c.lines[line + 1].opens); line++; open = true; did |= Opens; }
    t = to; if (t >= c.end) { t = c.end; over = true; did |= Over; } return did;
}
int CutsceneRun::read(const Cutscene& c) { if (!open || line < 0 || line >= (int)c.lines.size()) return 0; open = false; if (t < c.lines[line].holds - 1) { t = c.lines[line].holds; return Jumped; } return 0; }

static double edge(double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); }
double CutsceneStage::fit(double full, double free) { const double lo = 0.32 * stop * std::max(1.0, size), hi = 0.66 * stop; gap = std::clamp(full - free, 0.0, std::max(0.0, (hi - lo) * 0.8)); k = std::min(1.0, free / (full - gap)); return k; }
double CutsceneStage::along(double z_) const { double a = z_ - z; const double lo = 0.32 * stop * std::max(1.0, size), hi = 0.66 * stop; if (gap > 0 && hi > lo) a -= gap * std::clamp((a - lo) / (hi - lo), 0.0, 1.0); return a > 0 ? a * k : a; }
V3 CutsceneStage::view(V3 p) const { const double w = 1 - edge(((p.z - z) / stop - 0.34) / 0.36), s = 1 + (size - 1) * w; return { p.x * s, p.y * s, z + (p.z - z) * s }; }
V3 CutsceneStage::world(V3 p) const { const V3 rt{ -dir.z, 0, dir.x }; const double a = along(p.z); return at + (rt * p.x + V3{ 0, p.y + std::max(0.0, a) * lift, 0 } + dir * a) * px; }   // (right of the hero, who looks against dir)

}
