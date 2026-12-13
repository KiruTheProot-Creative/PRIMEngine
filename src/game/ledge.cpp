// ledge.cpp : ledges the hero can grab (ledge.h).
#include "ledge.h"
#include <cmath>

namespace mc {

LedgeSpot findLedge(const World& w, V3 feet, V3 dir, double halfW, double height, const LedgeReach& r) {
    LedgeSpot s;
    double dl = std::sqrt(dir.x * dir.x + dir.z * dir.z); if (dl < 1e-6) return s;
    V3 d{ dir.x / dl, 0, dir.z / dl };
    // the wall: straight ahead at his waist, close in front of him
    V3 waist = feet + V3{ 0, height * 0.5, 0 };
    Hit h; if (!w.raycast(waist, d, halfW + r.reach, h) || h.ny != 0 || (h.nx == 0 && h.nz == 0)) return s;
    V3 n{ (double)h.nx, 0, (double)h.nz };
    if (d.x * n.x + d.z * n.z > -0.5) return s;   // (only a wall he is going toward, not one he glances along)
    V3 wall{ h.px, h.py, h.pz };
    // its top: straight down just inside the wall, from above his reach (that spot must be air: else the wall goes on up)
    double top0 = feet.y + height + r.above + 0.05;
    V3 col = wall - n * 0.05;
    if (w.solidAt((int)std::floor(col.x), (int)std::floor(top0), (int)std::floor(col.z))) return s;
    Hit t; if (!w.raycast({ col.x, top0, col.z }, { 0, -1, 0 }, r.above + r.below + 0.1, t) || t.ny != 1) return s;
    double topY = t.py, dy = topY - (feet.y + height);
    if (dy > r.above || dy < -r.below) return s;
    // room for him: standing on top, a little back from the edge; and hanging below it, in front of the wall
    V3 edge{ wall.x, topY, wall.z };
    double back = std::max(r.standBack, halfW + 0.02);
    V3 topFeet = edge - n * back; topFeet.y = topY;
    if (!w.boxFree(topFeet, halfW, height)) return s;
    V3 hangFeet = edge + n * (halfW + 0.02); hangFeet.y = topY - height;
    if (!w.boxFree(hangFeet, halfW * 0.9, height * 0.98)) return s;
    s.found = true; s.edge = edge; s.normal = n; s.yaw = std::atan2(-n.x, -n.z); s.hangFeet = hangFeet; s.topFeet = topFeet;
    return s;
}

} // namespace mc
