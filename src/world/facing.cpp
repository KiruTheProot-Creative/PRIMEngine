#include "facing.h"
#include "mesher.h"
#include <atomic>
#include <cmath>
#include <cstring>

namespace mc {

// side per slot (F_PX 0, F_NX 1, F_PY 2, F_NY 3, F_PZ 4, F_NZ 5). The first six are all sides once; every run of three holds one side of
// each axis, and all eight combinations come up (12 is the shortest list that can do it)
static const uint8_t FACE_SLOT[FaceSort::SLOTS] = { 0, 2, 5, 1, 3, 4, 1, 2, 4, 0, 3, 5 };

struct SlotTable {   // for every set of sides: the runs of slots that hold it (none holds a smaller such run)
    struct Run { uint8_t a, b; }; std::vector<Run> runs[64];
    SlotTable() {
        for (int s = 1; s < 64; s++) {
            std::vector<Run> all;
            for (int a = 0; a < FaceSort::SLOTS; a++) { int got = 0; for (int b = a; b < FaceSort::SLOTS; b++) { got |= 1 << FACE_SLOT[b]; if ((got & s) == s) { all.push_back({ (uint8_t)a, (uint8_t)(b + 1) }); break; } } }
            for (size_t i = 0; i < all.size(); i++) {
                bool inner = false; for (size_t j = 0; j < all.size(); j++) if (j != i && all[j].a >= all[i].a && all[j].b <= all[i].b) inner = true;
                if (!inner) runs[s].push_back(all[i]);
            }
        }
    }
};
static std::atomic<bool> gSort{ true };
void setFaceSorting(bool on) { gSort = on; }
bool faceSorting() { return gSort; }
static const SlotTable& slots() { static const SlotTable t; return t; }

// which side a triangle faces exactly (its corners in one plane across an axis), else 6
static int sideOf(const Vtx& a, const Vtx& b, const Vtx& c) {
    const float e1[3] = { b.x - a.x, b.y - a.y, b.z - a.z }, e2[3] = { c.x - a.x, c.y - a.y, c.z - a.z };
    const float n[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
    for (int k = 0; k < 3; k++) if (e1[k] == 0 && e2[k] == 0 && n[k] != 0) return k * 2 + (n[k] > 0 ? 0 : 1);
    return 6;
}

void sortByFacing(MeshData& m, FaceSort& out) {
    out = FaceSort{}; const size_t tris = m.i.size() / 3; if (!tris) return;
    std::vector<uint8_t> side(tris); uint32_t count[7] = {};
    for (int f = 0; f < 6; f++) out.edge[f] = f % 2 == 0 ? 1e30f : -1e30f;
    for (size_t t = 0; t < tris; t++) {
        const Vtx &a = m.v[m.i[t * 3]], &b = m.v[m.i[t * 3 + 1]], &c = m.v[m.i[t * 3 + 2]];
        int f = sideOf(a, b, c); const float kind = std::floor(a.layer / 16384.f);
        if (kind > 1.5f && kind < 2.5f) f = 6;   // plants: only their tops sway, they lean too far to say
        if (kind == 1.f && f < 6) out.sways = true;
        side[t] = (uint8_t)f; count[f]++;
        if (f < 6) { const float p = f < 2 ? a.x : f < 4 ? a.y : a.z; out.edge[f] = f % 2 == 0 ? std::min(out.edge[f], p) : std::max(out.edge[f], p); out.have |= (uint8_t)(1 << f); }
    }
    // the corners in the order they are first used, side by side
    std::vector<Vtx> v; v.reserve(m.v.size()); std::vector<uint32_t> to(m.v.size(), 0xFFFFFFFFu); std::vector<uint32_t> part[7];
    for (int k = 0; k < 7; k++) part[k].reserve((size_t)count[k] * 3);
    for (int g = 0; g < 7; g++) {
        const int f = g == 0 ? 6 : FACE_SLOT[g - 1];
        for (size_t t = 0; t < tris; t++) if (side[t] == f) for (int k = 0; k < 3; k++) {
            uint32_t i = m.i[t * 3 + k]; if (to[i] == 0xFFFFFFFFu) { to[i] = (uint32_t)v.size(); v.push_back(m.v[i]); } part[f].push_back(to[i]); }
    }
    std::vector<uint32_t> ix; ix.reserve(m.i.size() * 2); ix.insert(ix.end(), part[6].begin(), part[6].end());
    for (int s = 0; s < FaceSort::SLOTS; s++) { out.at[s] = (uint32_t)ix.size(); const auto& p = part[FACE_SLOT[s]]; ix.insert(ix.end(), p.begin(), p.end()); }
    out.at[FaceSort::SLOTS] = (uint32_t)ix.size();
    m.v.swap(v); m.i.swap(ix); out.on = true;
}

int facingSides(const FaceSort& s, const float eye[3], float size, float sway) {
    int r = 0; float far2 = 0, room = 1e-3f;
    if (s.sways && sway > 0) {   // block.hlsl's sway(): a corner moves by at most 0.05 x sway, and that changes by less than 0.055 x sway a block: a side tilts by no more
        for (int k = 0; k < 3; k++) { float d = std::max(std::fabs(eye[k]), std::fabs(eye[k] - size)); far2 += d * d; }
        room += (0.055f * std::sqrt(far2) + 0.06f) * sway;
    }
    for (int f = 0; f < 6; f++) if (s.have >> f & 1) if (f % 2 == 0 ? eye[f / 2] > s.edge[f] - room : eye[f / 2] < s.edge[f] + room) r |= 1 << f;
    return r;
}

int facingRanges(const FaceSort& s, int sides, FaceRange out[2]) {
    int n = 0; const uint32_t always = s.at[0];
    if (!(sides & 63)) { if (always) out[n++] = { 0, always }; return n; }
    uint32_t best = 0xFFFFFFFFu, a = 0, b = 0;
    for (const auto& r : slots().runs[sides & 63]) { uint32_t len = s.at[r.b] - s.at[r.a]; if (len < best) { best = len; a = s.at[r.a]; b = s.at[r.b]; } }
    if (always && a == always) { out[n++] = { 0, b }; return n; }   // (they start right after what always goes: in one)
    if (always) out[n++] = { 0, always };
    if (b > a) out[n++] = { a, b - a };
    return n;
}

int leftOutRanges(const FaceSort& s, int sides, FaceRange out[6]) {
    FaceRange r[2]; const int k = facingRanges(s, sides, r); int in = 0, n = 0;
    for (int q = 0; q < FaceSort::SLOTS; q++) for (int i = 0; i < k; i++) if (s.at[q + 1] > s.at[q] && s.at[q] >= r[i].first && s.at[q + 1] <= r[i].first + r[i].count) in |= 1 << FACE_SLOT[q];
    for (int q = 0; q < 6; q++) if (!(in >> FACE_SLOT[q] & 1) && s.at[q + 1] > s.at[q]) out[n++] = { s.at[q], s.at[q + 1] - s.at[q] };
    return n;
}

bool eyeOf(const float m[16], float eye[3]) {   // the one point that lands nowhere on the picture: x, y and w all 0 there
    double A[3][3], r[3]; const int col[3] = { 0, 1, 3 };
    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) A[i][j] = m[j * 4 + col[i]]; r[i] = -(double)m[12 + col[i]]; }
    if (std::fabs(A[2][0]) + std::fabs(A[2][1]) + std::fabs(A[2][2]) < 1e-9) return false;   // (w the same everywhere: a parallel view)
    auto det = [](const double M[3][3]) { return M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]); };
    const double d = det(A); if (std::fabs(d) < 1e-12) return false;
    for (int k = 0; k < 3; k++) { double B[3][3]; std::memcpy(B, A, sizeof B); for (int i = 0; i < 3; i++) B[i][k] = r[i]; eye[k] = (float)(det(B) / d); }
    return true;
}

} // namespace mc
