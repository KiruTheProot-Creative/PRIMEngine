// mesher.h : turns a chunk into triangles (only faces you can see, with Minecraft-style corner shading),
// on background threads so walking around never stutters.
#pragma once
#include "world.h"
#include "facing.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <array>

namespace mc {

// 32 bytes. Position relative to the chunk origin; layer = texture layer + 16384 x sway (0 none, 1 all, 2 top only);
// lit: corner darkening (bits 0-7, 255 = open), lamp light red / green / blue 0..15 (bits 8-11, 12-15, 16-19), glows itself (bit 20),
//      shininess 0..15 (bits 21-24), mirror (bit 25);
// normal: direction in 3 bytes (x, y, z; 0..255 = -1..1) + texture face (bits 24-26)
struct Vtx { float x, y, z, u, v, layer; uint32_t lit, normal; uint32_t conn[3] = { 0, 0, 0 }; uint32_t over = 0; };   // conn: connected textures (see below); over: an overlay texture (layer | quarter turns << 16 | mirrored << 18: how the face below was turned)
// connected textures, per cube face: its four neighbours on the same surface (edge 0 -u, 1 +u, 2 -v, 3 +v along the face's world axes
// (a+1)%3 and (a+2)%3). conn[0]: the texture layers of edges 0 and 1 (16 bits each), conn[1]: of 2 and 3; conn[2]: per edge 2 bits how
// (0 not at all, 1 the neighbour creeps over this face, 2 both creep: the border wanders either way), from bit 8 per edge 3 bits its width - 1
inline int connMode(const Vtx& v, int e) { return (int)(v.conn[2] >> (e * 2)) & 3; }
inline int connWidth(const Vtx& v, int e) { return (int)((v.conn[2] >> (8 + e * 3)) & 7) + 1; }
inline int connLayer(const Vtx& v, int e) { return (int)((e < 2 ? v.conn[0] : v.conn[1]) >> ((e & 1) * 16)) & 0xFFFF; }
// grass blades: where they grow (the mesher lists the chunk's grass tops; the app draws blades on the ones near you)
struct GrassTop { uint8_t x, y, z, edges; uint16_t layer; uint8_t height, density; uint32_t lit; uint32_t corners = 0; uint8_t face = 2; uint32_t quad[3] = { 0, 0, 0 }, flat = 0, uv[2] = { 0, 0 }; };   // (layer, uv: the texture picked for this block - Vary - and its u and v at the four corners, as it was turned: grassQuadByte)   // (smooth ground: any side that lies flat enough; quad: its four corners' x, y, z - grassQuadPack; flat: how much grass shows at each, 0..255 - 4 bytes)   corners: smooth ground's top corner heights (smoothTopPack), 0 = flat
// smooth ground: its 4 top corners' heights (corners x0z0, x1z0, x1z1, x0z1; each -0.5..0.5 from the block top) in 4 bytes (never 0)
inline uint32_t grassQuadByte(float v, int k) { int b = (int)std::lround((std::max(-0.5f, std::min(1.5f, v)) + 0.5f) * 0.5f * 255.f); return (uint32_t)b << (k * 8); }   // a corner's place in its block (-0.5..1.5) as a byte
inline float grassFlat(float ny) { float t = std::max(0.f, std::min(1.f, (ny - 0.42f) / 0.32f)); return t * t * (3 - 2 * t); }   // how much of the top texture shows on ground this flat (the block shader's withOverlay)
inline uint32_t smoothTopPack(const float dy[4]) {
    uint32_t r = 0;
    for (int k = 0; k < 4; k++) { int b = 1 + (int)std::lround((std::max(-0.5f, std::min(0.5f, dy[k])) + 0.5f) * 253.f); r |= (uint32_t)b << (k * 8); }
    return r;
}   // edges: bit per side (-x +x -z +z) with no grass beside it (the blades lean out); height: 0..255 = 0..1.5 blocks
inline uint32_t packNormal(float nx, float ny, float nz, int face) {
    auto b = [](float v) { int q = (int)((v * 0.5f + 0.5f) * 255.f + 0.5f); return (uint32_t)(q < 0 ? 0 : q > 255 ? 255 : q); };
    return b(nx) | (b(ny) << 8) | (b(nz) << 16) | ((uint32_t)(face & 7) << 24);
}
inline uint32_t packLit(float ao, const int rgb[3], bool emissive, float shine = 0, bool mirror = false, float rough = -1) {   // rough < 0: the textures' own
    int a = (int)(ao * 255 + 0.5f); a = a < 0 ? 0 : a > 255 ? 255 : a;
    int s = (int)(shine * 15 + 0.5f); s = s < 0 ? 0 : s > 15 ? 15 : s;
    return (uint32_t)a | ((uint32_t)(rgb[0] & 15) << 8) | ((uint32_t)(rgb[1] & 15) << 12) | ((uint32_t)(rgb[2] & 15) << 16) | ((emissive ? 1u : 0u) << 20)
         | ((uint32_t)s << 21) | ((mirror ? 1u : 0u) << 25)
         | (rough >= 0 ? (1u << 30) | ((uint32_t)(rough >= 1 ? 15 : (int)(rough * 15 + 0.5f)) << 26) : 0u);   // bits 26-29 the block's own roughness, bit 30: it has one
}
inline float shineOf(const Vtx& v) { return ((v.lit >> 21) & 15) / 15.f; }
inline int faceOf(const Vtx& v) { return (int)((v.normal >> 24) & 7); }
inline float aoOf(const Vtx& v) { return (v.lit & 255) / 255.f; }
inline int lightOf(const Vtx& v, int ch) { return (int)(v.lit >> (8 + 4 * ch)) & 15; }
inline int lightOf(const Vtx& v) { return std::max(lightOf(v, 0), std::max(lightOf(v, 1), lightOf(v, 2))); }
inline bool glowsOf(const Vtx& v) { return (v.lit >> 20) & 1; }
struct MeshData { std::vector<Vtx> v; std::vector<uint32_t> i; bool empty() const { return i.empty(); } };
struct ChunkMesh { I3 pos; uint32_t seq = 0; MeshData opaque, cutout, water; uint16_t see = 0x7FFF; std::vector<GrassTop> grass; FaceSort sortO, sortC; };   // sortO, sortC: opaque and cutout sorted by side (facing.h; the workers do it)   // water: see-through, drawn last; see: cave culling (visibility.h)

constexpr int PAD = CS + 2;                  // the chunk plus a one-block border from its neighbours
constexpr BlockId UNKNOWN = 0xFFFFFFFFu;         // neighbour not loaded: treated as solid so no wall of faces shows at the edge

// light sources around a chunk: 48^3 cells (the chunk +- 16), 0 = lets light through, 255 = blocks it,
// 1..254 = glows with lightColors[value] (red, green, blue levels 0..15)
constexpr int LPAD = 48;
inline int lpadIdx(int x, int y, int z) { return ((y + 16) * LPAD + (z + 16)) * LPAD + (x + 16); }
struct MeshInput {
    I3 pos; uint32_t seq = 0; std::vector<BlockId> blocks;            // PAD^3 ids
    std::vector<uint8_t> lightSrc; std::vector<std::array<uint8_t, 3>> lightColors;   // empty = no lamp nearby
    std::unordered_map<int, uint16_t> extra;                          // (padded index) blocks' overlay turns (Chunk::extra)
    std::unordered_map<int, std::array<uint16_t, 6>> multi;           // (padded index) a multi-block picture's tile per face: column | row << 8
    std::vector<uint8_t> smooth;                                      // smooth ground (smooth.h): each block's class two blocks out (20^3, smooth2Idx); empty: none near
};
// which tile of its picture a multi face shows at a block (column, row), lined up with the world grid or its group's corner
void multiTileAt(const World& w, int x, int y, int z, BlockId b, const BlockDef& d, int face, int& col, int& row);
static inline int padIdx(int x, int y, int z) { return ((y + 1) * PAD + (z + 1)) * PAD + (x + 1); }   // x,y,z in -1..16
constexpr int SPAD = CS + 4;
static inline int smooth2Idx(int x, int y, int z) { return ((y + 2) * SPAD + (z + 2)) * SPAD + (x + 2); }   // x,y,z in -2..17

bool gatherInput(const World& w, I3 pos, MeshInput& out);   // false if the chunk is not loaded
void setLampFillDrop(int levels);   // real lamp blocks: their spreading light this many levels lower (a soft fill; their real light does the rest)
int lampFillDrop();
void buildMesh(const BlockRegistry& reg, const MeshInput& in, ChunkMesh& out);

class MeshWorkers {
public:
    explicit MeshWorkers(const BlockRegistry& r) : reg(r) {}
    ~MeshWorkers() { stop(); }
    void start(int threads);
    void stop();
    void submit(MeshInput&& in);
    void collect(std::vector<ChunkMesh>& out);   // finished meshes (moved out)
    size_t pending() const { std::lock_guard<std::mutex> l(m); return jobs.size() + busy; }
private:
    void run();
    const BlockRegistry& reg;
    mutable std::mutex m; std::condition_variable cv;
    std::deque<MeshInput> jobs; std::vector<ChunkMesh> done; size_t busy = 0;
    std::vector<std::thread> threads; bool quit = false;
};

} // namespace mc
