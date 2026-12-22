// npcmove.cpp : see npcmove.h
#include "npcmove.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const double PATH_COST = 0.4, UP = 1.05, DOWN = 1.3;   // a path block costs this much of plain ground; how far they step up and down (blocks)

void NpcWay::start(V3 from, V3 to, double reach) {
    nodes.clear(); seen.clear(); open = {}; pts.clear(); looked = 0; a = from; b = to; near2 = reach * reach; st = Looking; begun = false;
}
const NpcCell& NpcWay::at(const NpcCells& cells, const Key& k) { auto it = seen.find(k); if (it == seen.end()) it = seen.emplace(k, cells(k.x, k.y, k.z)).first; return it->second; }
double NpcWay::guess(const Key& k) const {   // (never more than a way all along path blocks, but a bit greedy: found much sooner, hardly longer)
    double dx = std::fabs(k.x + 0.5 - b.x), dz = std::fabs(k.z + 0.5 - b.z), lo = std::min(dx, dz), hi = std::max(dx, dz);
    return (hi + lo * 0.4142) * 0.62 + std::fabs(k.y - b.y) * 0.3;
}
NpcWay::State NpcWay::step(const NpcCells& cells, int count) {
    if (st != Looking) return st;
    if (!begun) {
        begun = true; V3 s; if (!npcStandNear(cells, a, 2, s)) return st = None;
        Key k{ (int)std::floor(s.x), (int)std::floor(s.y + 0.01), (int)std::floor(s.z) }; Node& n = nodes[k]; n.g = 0; n.floor = s.y; n.first = true; open.push({ guess(k), k });
    }
    while (count-- > 0) {
        if (open.empty() || looked > MOST) return st = None;
        Key k = open.top().k; open.pop(); Node& n = nodes[k]; if (n.closed) { count++; continue; } n.closed = true; looked++;
        const double g = n.g, fl = n.floor, ex = k.x + 0.5 - b.x, ez = k.z + 0.5 - b.z;
        if (ex * ex + ez * ez <= near2 && std::fabs(fl - b.y) < 1.6) {   // there: back along where each came from
            for (Key q = k;;) { const Node& m = nodes[q]; pts.push_back({ q.x + 0.5, m.floor, q.z + 0.5 }); if (m.first) break; q = m.from; }
            std::reverse(pts.begin(), pts.end()); return st = Found;
        }
        auto reachable = [&](int dx, int dz, Key& to, double& floor, NpcCell& cell) {
            for (int dy : { 0, 1, -1, -2 }) {
                Key q{ k.x + dx, k.y + dy, k.z + dz }; const NpcCell& c = at(cells, q); if (!c.ok || c.floor - fl > UP || fl - c.floor > DOWN) continue;
                to = q; floor = c.floor; cell = c; return true;
            }
            return false;
        };
        bool side[4]; double sf[4]; static const int D[8][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { -1, -1 }, { 1, -1 } };
        for (int i = 0; i < 8; i++) {
            Key q{ 0, 0, 0 }; double f = 0; NpcCell c;
            if (i >= 4) {   // (across a corner: only over open, level ground on both sides)
                int s0 = i - 4, s1 = (i - 3) % 4; if (!side[s0] || !side[s1] || std::fabs(sf[s0] - fl) > 0.6 || std::fabs(sf[s1] - fl) > 0.6) continue;
            }
            bool ok = reachable(D[i][0], D[i][1], q, f, c); if (i < 4) { side[i] = ok; sf[i] = f; } if (!ok) continue;
            double len = i < 4 ? 1.0 : 1.4142, cost = len * (c.path ? PATH_COST : 1.0) + (std::fabs(f - fl) > 0.6 ? 0.8 : 0) + (c.door ? 2 : 0);
            Node& m = nodes[q]; if (m.closed || g + cost >= m.g) continue;
            m.g = g + cost; m.floor = f; m.from = k; open.push({ m.g + guess(q), q });
        }
    }
    return st;
}

bool npcStandNear(const NpcCells& cells, V3 p, int r, V3& out) {
    int x = (int)std::floor(p.x), y = (int)std::floor(p.y + 0.01), z = (int)std::floor(p.z); double best = 1e300;
    for (int dx = -r; dx <= r; dx++) for (int dz = -r; dz <= r; dz++) for (int dy : { 0, -1, 1, -2, 2 }) {
        double ex = x + dx + 0.5 - p.x, ez = z + dz + 0.5 - p.z, d = ex * ex + ez * ez + dy * dy * 1.5; if (d >= best) continue;
        NpcCell c = cells(x + dx, y + dy, z + dz); if (!c.ok) continue;
        best = d; out = { x + dx + 0.5, c.floor, z + dz + 0.5 };
    }
    return best < 1e300;
}

bool bodiesApart(V3 a, double ra, V3 b, double rb, double height, double share, V3& da, V3& db) {
    da = db = { 0, 0, 0 }; double x = a.x - b.x, z = a.z - b.z, d = std::sqrt(x * x + z * z), in = ra + rb - d;
    if (in <= 0 || std::fabs(a.y - b.y) > height) return false;
    if (d < 1e-4) { x = 1; z = 0; d = 1; }
    double nx = x / d, nz = z / d, sx = nx - nz * 0.35, sz = nz + nx * 0.35, l = std::sqrt(sx * sx + sz * sz); sx /= l; sz /= l;   // (a little round each other)
    in /= sx * nx + sz * nz;
    da = V3{ sx, 0, sz } * (in * share); db = V3{ -sx, 0, -sz } * (in * (1 - share)); return true;
}

void headTurn(double* part, double yawDeg, double pitchDeg, double bodyTurn) {
    part[4] += yawDeg; const double b = bodyTurn * 3.14159265358979 / 180, c = std::cos(b), s = std::sin(b);   // (nodding is round the axis across the face, whichever way it looks)
    part[3] -= pitchDeg * c; part[5] -= pitchDeg * -s;
}

} // namespace mc
