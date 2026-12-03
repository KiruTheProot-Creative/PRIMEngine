#include "shadowplan.h"

namespace mc {

std::vector<LshPlan> planLampShadows(const std::vector<LshNeed>& needs, int budget, bool loading) {
    std::vector<LshPlan> p(needs.size());
    auto bake = [&](size_t i) { int cost = needs[i].faces * 2; if (budget < cost) return; budget -= cost; p[i].render = p[i].bake = true; };
    for (size_t i = 0; i < needs.size(); i++) if (!needs[i].baked) bake(i);                        // never baked: first
    for (size_t i = 0; i < needs.size(); i++) if (needs[i].baked && needs[i].changed) bake(i);     // its blocks changed
    if (loading) return p;
    for (size_t i = 0; i < needs.size(); i++)                                                     // something moves near it: its copy
        if (!p[i].render && (needs[i].moving || needs[i].lastLook) && budget >= needs[i].faces) { budget -= needs[i].faces; p[i].render = true; }
    return p;
}

} // namespace mc
