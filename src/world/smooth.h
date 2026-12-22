// smooth.h : smooth terrain (blocks ticked "Smooth": dirt, rock, sand ...). The world keeps plain blocks; only their surface
// is rounded off, like 7 Days to Die or the NoCubes mod.
//
// How: Surface Nets sampled at the block centres. That draws exactly the faces the cube mesher draws anyway (each face between a
// smooth block and an open one), only every corner moves - to the average of where the surface crosses the 12 edges of the little
// box between the 8 block centres around that corner. A corner touching any other solid block (a wall, glass, a slab, an unloaded
// chunk) stays where it is, so built things stay square and the ground meets them without gaps.
#pragma once
#include "blocks.h"
#include "../core/math.h"
#include <vector>

namespace mc {

enum SmoothCls : uint8_t { SC_OPEN = 0, SC_SMOOTH = 1, SC_FIXED = 2, SC_CUBE = 3 };
// SC_CUBE: a plain opaque cube that isn't smooth (a wall, a floor): it shares its corners with smooth ground - such a corner only slides up or down
// (the ground goes on into the wall as if it weren't there; the block stays square, its side only reaches further down where the ground sinks below its foot: no gaps). SC_FIXED (glass, slabs, shapes, not loaded): corners touching it stay put
constexpr BlockId SMOOTH_UNKNOWN = 0xFFFFFFFFu;   // (not loaded: like a solid block, nothing moves)

// open: air, liquids, plants, ladders...; smooth: a plain opaque cube ticked Smooth; cube: a plain opaque cube; fixed: anything else solid
SmoothCls smoothClass(const BlockRegistry& reg, BlockId b);

// one corner from the classes of the 8 blocks around it: index dx + 2 dy + 4 dz (d = 0: the block at corner - 1, 1: at corner).
// false: it stays put. off: where it moves to (from the corner, each axis -0.5..0.5); n: the surface's direction there (outward)
bool smoothCornerFrom(const uint8_t cls[8], float off[3], float n[3]);
// the same, softer: from the 4 x 4 x 4 blocks around it (index x + 4 y + 16 z, the corner between 1 and 2 on each axis). The ground is
// softened (blurred) first and the corner slides along each crossing edge to where the softened ground is half solid - so gentle
// slopes come out as slopes, not flat steps with rounded edges; its direction is the softened ground's too (rounder shading)
bool smoothCornerSoft(const uint8_t cls[64], float off[3], float n[3]);
template <class ClassAt> bool smoothCorner(ClassAt cls, int cx, int cy, int cz, float off[3], float n[3]) {
    int sm = 0, op = 0;   // (quick no from the 8 around it: nothing smooth, nothing open, or something that pins it)
    for (int i = 0; i < 8; i++) { uint8_t k = (uint8_t)cls(cx - 1 + (i & 1), cy - 1 + ((i >> 1) & 1), cz - 1 + ((i >> 2) & 1)); if (k == SC_FIXED) return false; sm += k == SC_SMOOTH; op += k == SC_OPEN; }
    if (!sm || !op) return false;
    uint8_t c[64];
    for (int i = 0; i < 64; i++) c[i] = (uint8_t)cls(cx - 2 + (i & 3), cy - 2 + ((i >> 2) & 3), cz - 2 + ((i >> 4) & 3));
    return smoothCornerSoft(c, off, n);
}
// (blocks it reads: 2 on each side of a corner - so 2 around a block's own corners as well)

// how smooth ground is shaded: faceted (flat triangles, the Prime Hunters look) or smooth (rounded, the 7 Days to Die look)
void setSmoothFaceted(bool on);
bool smoothFaceted();

// the surface of the smooth blocks in a region as triangles (collision, aiming): every face between a smooth block and an open one,
// its corners moved. Blocks come from cls(x, y, z). Also reports smooth blocks with no open side ("buried": solid all through).
struct SmoothTri { V3 a, b, c; int bx, by, bz, face; };   // the block it belongs to and which of its sides
template <class ClassAt> void smoothSurface(ClassAt clsWorld, int x0, int y0, int z0, int x1, int y1, int z1, std::vector<SmoothTri>& out, std::vector<I3>* buried = nullptr) {
    static const int N[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    // the blocks it reads (up to 3 past the region: a face's corners read 2 around them), fetched once into a little grid
    const int M = 3, gx = x0 - M, gy = y0 - M, gz = z0 - M, sx = x1 - x0 + 1 + 2 * M, sy = y1 - y0 + 1 + 2 * M, sz = z1 - z0 + 1 + 2 * M;
    std::vector<uint8_t> grid((size_t)sx * sy * sz);
    for (int y = 0; y < sy; y++) for (int z = 0; z < sz; z++) for (int x = 0; x < sx; x++) grid[((size_t)y * sz + z) * sx + x] = (uint8_t)clsWorld(gx + x, gy + y, gz + z);
    auto cls = [&](int x, int y, int z) -> uint8_t {
        x -= gx; y -= gy; z -= gz; if (x < 0 || y < 0 || z < 0 || x >= sx || y >= sy || z >= sz) return (uint8_t)clsWorld(x + gx, y + gy, z + gz);
        return grid[((size_t)y * sz + z) * sx + x];
    };
    for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
        if (cls(x, y, z) != SC_SMOOTH) continue;
        bool open = false;
        for (int f = 0; f < 6; f++) {
            if (cls(x + N[f][0], y + N[f][1], z + N[f][2]) != SC_OPEN) continue;
            open = true;
            int a = f / 2, ua = (a + 1) % 3, va = (a + 2) % 3;
            V3 p[4];
            const int du[4] = { 0, 1, 1, 0 }, dv[4] = { 0, 0, 1, 1 };
            for (int k = 0; k < 4; k++) {
                int c[3] = { x, y, z }; c[a] += (f % 2 == 0) ? 1 : 0; c[ua] += du[k]; c[va] += dv[k];
                float off[3] = { 0, 0, 0 }, n[3];
                smoothCorner(cls, c[0], c[1], c[2], off, n);
                p[k] = { c[0] + (double)off[0], c[1] + (double)off[1], c[2] + (double)off[2] };
            }
            out.push_back({ p[0], p[1], p[2], x, y, z, f });
            out.push_back({ p[0], p[2], p[3], x, y, z, f });
        }
        if (!open && buried) buried->push_back({ x, y, z });
    }
}

// does a triangle touch a box (exact)?
bool triTouchesBox(const V3& a, const V3& b, const V3& c, const double lo[3], const double hi[3]);
// where a ray first meets a triangle (t >= 0; false: it doesn't)
bool rayTri(const V3& o, const V3& d, const V3& a, const V3& b, const V3& c, double& t);

} // namespace mc
