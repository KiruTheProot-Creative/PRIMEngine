#include "deathfin.h"
#include "../core/json.h"
#include "meshmodel.h"
#include <algorithm>
#include <cmath>

namespace mc {

float DeathFinisher::blackAt(float f) const {
    if (blackTo <= 0 || f < blackFrom) return 0;
    return blackTo <= blackFrom ? 1.f : std::min(1.f, (f - blackFrom) / (blackTo - blackFrom));
}

bool loadDeathFinishers(const std::string& text, const std::vector<FinisherDef>& own, std::vector<DeathFinisher>& list, std::string* error) {
    Json j; if (!parseJson(text, j, error)) return false;
    const Json& fs = j["finishers"]; if (fs.type != Json::Object) { if (error) *error = "no \"finishers\" in it"; return false; }
    // the parts it shares with the hero's finishers are read by their reader: the same file with the names it knows
    std::vector<DeathFinisher> out;
    for (const auto& kv : fs.o) {
        const Json& f = kv.second; DeathFinisher d; const std::string foe = f["attacker_clip"].str(), hero = f["hero_clip"].str(); if (foe.empty() || hero.empty()) continue;
        const Json& ev = f["events"]; const float frames = std::max(1.f, (float)f["frames"].num(72)); const bool made = f["hero_start"].has("position");
        if (made) {
            Json one = f; one.o.erase("attacker_clip"); auto text2 = [](const std::string& s) { Json q; q.type = Json::String; q.s = s; return q; };
            one.o["hero_clip"] = text2(foe); one.o["victim_clip"] = text2(hero); one.o["victim_start"] = f["hero_start"];
            Json all; all.type = Json::Object; all.o["finishers"].type = Json::Object; all.o["finishers"].o[kv.first] = one;
            std::vector<FinisherDef> got; if (!loadFinishers(all, got) || got.empty()) continue; static_cast<FinisherDef&>(d) = got[0];
        } else {   // "the hero's own finisher with the roles swapped"
            auto o = std::find_if(own.begin(), own.end(), [&](const FinisherDef& x) { return x.hero == foe; }); if (o == own.end()) continue;
            static_cast<FinisherDef&>(d) = *o; d.victim = hero; d.weapon.clear();
        }
        d.name = kv.first; for (char& c : d.name) if (c == '_') c = ' ';
        d.enemy = f["enemy"].str(); d.size = (float)f["attacker_px_to_hero_px"].num(1);
        d.drop = ev.has("drop_weapons") ? (int)ev["drop_weapons"].num() : -1; d.lightOut = ev.has("light_out") ? (int)ev["light_out"].num() : (int)(frames * 0.7f); d.glows = ev.has("killer_glows") ? (int)ev["killer_glows"].num() : -1;
        if (ev["black"].size() >= 2) { d.blackFrom = (float)ev["black"][0].num(); d.blackTo = (float)ev["black"][1].num(); } else { d.blackFrom = std::max(1.f, frames - 16); d.blackTo = std::max(2.f, frames - 3); }
        // the room it needs (Lorey's list; blocks ahead of the attacker and behind him)
        d.room = { 4.5, 0.6, 2 }; d.behind = 0;
        struct Room { const char* clip; double ahead; float behind; }; static const Room R[] = { { "die_skel_look", 5, 0 }, { "die_skel_nail", 4, 0 }, { "die_lord_hang", 5, 0 }, { "die_lord_judge", 3, 2 }, { "die_wolf_throat", 4, 1 } };
        for (const Room& r : R) if (hero == r.clip) { d.room.x = r.ahead; d.behind = r.behind; }
        out.push_back(d);
    }
    if (out.empty()) { if (error) *error = "no finisher in it"; return false; }
    list = std::move(out); return true;
}

int borrowClips(MeshModel& m, const MeshModel& from, const std::vector<std::string>& names) {
    if (&m == &from || m.parts.empty() || m.parts.size() != from.parts.size()) return 0; int n = 0;
    for (size_t i = 0; i < m.parts.size(); i++) if (m.parts[i].name != from.parts[i].name) return 0;
    for (const std::string& c : names) if (m.findClip(c) < 0) if (const int k = from.findClip(c); k >= 0) { m.clips.push_back(from.clips[k]); n++; }
    return n;
}

std::string deathClip(const DeathFinisher& d, const std::vector<std::string>& fc, const std::string& prefix) {
    const size_t u = d.hero.find('_'); if (prefix.empty() || prefix.rfind("skel", 0) != 0 || d.hero.rfind("skel_", 0) != 0) return d.hero;
    const std::string own = prefix + d.hero.substr(u + 1); return std::find(fc.begin(), fc.end(), own) != fc.end() ? own : d.hero;
}

std::vector<int> deathFinishersFor(const std::vector<DeathFinisher>& list, const std::vector<std::string>& hc, const std::vector<std::string>& fc, double size, bool shifter, const std::string& prefix) {
    std::vector<int> v; auto in = [](const std::vector<std::string>& l, const std::string& s) { return std::find(l.begin(), l.end(), s) != l.end(); };
    for (int i = 0; i < (int)list.size(); i++) { const DeathFinisher& d = list[i]; if ((d.enemy == "shifter") == shifter && in(hc, d.victim) && in(fc, deathClip(d, fc, prefix)) && std::fabs(size / std::max(0.01f, d.size) - 1) < 0.08) v.push_back(i); }
    return v;
}

}
