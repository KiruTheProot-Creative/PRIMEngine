// ledge.cpp : ledges the hero can grab (ledge.h).
#include "ledge.h"
#include <cmath>

namespace mc {

LedgeSpot findLedge(const World& w, V3 feet, V3 dir, double halfW, double height, const LedgeReach& r) {
    LedgeSpot s;
    double dl = std::sqrt(dir.x * dir.x + dir.z * dir.z); if (dl < 1e-6) return s;
    V3 d{ dir.x / dl, 0, dir.z / dl };
    // what is in front of him, as it really is (blocks in any shape): from above his reach, down - the nearest top he can stand on
    const double top0 = feet.y + height + r.above + 0.05;
    for (double k = halfW + 0.06; k <= halfW + r.reach + 0.0501; k += 0.05) {
        V3 col = feet + d * k; col.y = top0;
        if (!w.boxFree(col, 0.02, 0.03)) return s;   // (the wall goes on up)
        Hit t; if (!w.raycast(col, { 0, -1, 0 }, r.above + r.below + 0.1, t) || hitNormal(t).y < 0.6) continue;
        double topY = t.py, dy = topY - (feet.y + height); if (dy > r.above || dy < -r.below) continue;
        // its front, a little under the top: a wall he is going toward (not a slope he could walk up, nor one he glances along)
        Hit h; if (!w.raycast({ feet.x, topY - 0.06, feet.z }, d, k + 0.1, h)) continue;
        V3 hn = hitNormal(h); double nl = std::sqrt(hn.x * hn.x + hn.z * hn.z); if (hn.y > 0.42 || nl < 0.3) continue;
        V3 n{ hn.x / nl, 0, hn.z / nl }; if (d.x * n.x + d.z * n.z > -0.5) return s;
        V3 edge{ h.px, topY, h.pz };
        // room for him: standing on top, a little back from the edge (on a slope: as high as it is there); and hanging below it, in front of the wall
        const double fit = halfW * (std::fabs(n.x) + std::fabs(n.z)), back = std::max(r.standBack, fit + 0.02);
        V3 topFeet = edge - n * back; bool room = false;
        for (int i = 0; i <= 12 && !room; i++) { topFeet.y = topY + i * 0.05; room = w.boxFree(topFeet, halfW, height); }
        if (!room) return s;
        V3 hangFeet = edge + n * (fit + 0.02); hangFeet.y = topY - height;
        if (r.hang && !w.boxFree(hangFeet, halfW * 0.9, height * 0.98)) return s;
        s.found = true; s.edge = edge; s.normal = n; s.yaw = std::atan2(-n.x, -n.z); s.hangFeet = hangFeet; s.topFeet = topFeet;
        return s;
    }
    return s;
}

} // namespace mc
