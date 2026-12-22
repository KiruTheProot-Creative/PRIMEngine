// heropicture.cpp : the hero in the Inventory tab (heropicture.h)
#include "heropicture.h"
#include <cmath>

namespace mc {

HeroClips heroPictureClips(const MeshModel& m, const HeroClips& base, int main, bool shield, bool twoHanded) {
    std::string set;
    if (main == (int)WeaponKind::Sword) set = twoHanded ? "gs_" : shield ? "ss_" : "sw_";
    else if (main == (int)WeaponKind::Staff) set = "st_"; else if (main == (int)WeaponKind::Wand) set = "wd_"; else if (main == (int)WeaponKind::Bow) set = "bow_";
    if (set.empty() || !heroHasWeaponMoves(m, set)) return base;
    HeroClips c = heroClipSet(m, base, set, false);
    if (m.findClip(set + "idle") < 0 && m.findClip(set + "guard") >= 0) c.idle = set + "guard";
    return c;
}

PictureCamera heroPictureCamera(double bodyH, double fill) {
    PictureCamera c; bodyH = std::max(0.05, bodyH); fill = std::min(1.0, std::max(0.05, fill));
    c.eye = { 0, bodyH * 0.5, bodyH / fill * 0.5 / std::tan(c.fovY * 0.5) };
    return c;
}

void heroPicturePoint(const PictureCamera& c, double aspect, V3 p, double& u, double& v) {
    double d = std::max(1e-6, c.eye.z - p.z), h = std::tan(c.fovY * 0.5) * d;
    u = 0.5 - (p.x - c.eye.x) / (h * aspect) * 0.5; v = 0.5 - (p.y - c.eye.y) / h * 0.5;   // (seen from the front: +x is on the left)
}

}
