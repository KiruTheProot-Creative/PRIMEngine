#include "shadowplan.h"
#include <algorithm>
#include <unordered_map>

namespace mc {

std::vector<LshPlan> planLampShadows(const std::vector<LshNeed>& needs, int budget, bool loading) {
    std::vector<LshPlan> p(needs.size());
    auto bake = [&](size_t i) { int cost = needs[i].faces * 2; if (budget < cost) return; budget -= cost; p[i].render = p[i].bake = true; };
    for (size_t i = 0; i < needs.size(); i++) if (!needs[i].baked) bake(i);                        // never baked: first
    for (size_t i = 0; i < needs.size(); i++) if (needs[i].baked && needs[i].changed) bake(i);     // its blocks changed
    if (loading) return p;
    std::vector<size_t> by; for (size_t i = 0; i < needs.size(); i++) if (!p[i].render && (needs[i].moving || needs[i].lastLook)) by.push_back(i);   // something moves near it: its copy
    if (by.size() > 2) std::stable_sort(by.begin() + 1, by.end(), [&](size_t a, size_t b) { return needs[a].waited > needs[b].waited; });
    for (size_t i : by) if (budget >= needs[i].faces) { budget -= needs[i].faces; p[i].render = true; }
    return p;
}

std::vector<int> assignLampSlots(std::vector<LshSlot>& slots, const std::vector<uint64_t>& wanted, double now, double hold) {
    std::vector<int> out(wanted.size(), -1); std::vector<char> taken(slots.size(), 0);
    std::unordered_map<uint64_t, int> had; for (int s = 0; s < (int)slots.size(); s++) if (slots[s].key) had[slots[s].key] = s;
    for (size_t i = 0; i < wanted.size(); i++) { auto it = had.find(wanted[i]); if (it != had.end() && !taken[it->second]) { out[i] = it->second; taken[it->second] = 1; } }
    for (size_t i = 0; i < wanted.size(); i++) if (out[i] < 0) {
        int pick = -1;
        for (int s = 0; s < (int)slots.size(); s++) if (!taken[s]) {
            if (!slots[s].key) { pick = s; break; }
            if (pick < 0 || slots[s].seen < slots[pick].seen) pick = s;
        }
        if (pick < 0) break;
        taken[pick] = 1; out[i] = pick; slots[pick] = LshSlot{}; slots[pick].key = wanted[i];
    }
    for (int s = 0; s < (int)slots.size(); s++) {
        LshSlot& sl = slots[s]; sl.live = taken[s] != 0;
        if (sl.live) sl.seen = now;
        else if (sl.key && (!sl.valid || !sl.staticOk || now - sl.seen > hold)) sl = LshSlot{};
    }
    return out;
}
void lampShadowProgress(const std::vector<LshSlot>& slots, int& done, int& all) {
    done = all = 0; for (const LshSlot& s : slots) if (s.live) { all++; if (s.valid && s.staticOk) done++; }
}

double sunMapNeed(const SunMapState& m) { if (!m.ok) return 0; const double tall = 24; return std::max(m.off * tall / std::max(m.texel * 0.5, 0.01), m.moved / std::max(1.0, m.reach * 0.1)); }
int sunMapNext(const std::vector<SunMapState>& maps) { int best = -1; double most = 1; for (int i = 0; i < (int)maps.size(); i++) { const double n = sunMapNeed(maps[i]); if (n >= most) { most = n; best = i; } } return best; }
double sunMapReach(double wanted, int renderDistance, int chunk) { return std::min(wanted, std::max(96.0, (renderDistance + 2.5) * chunk)); }

} // namespace mc
