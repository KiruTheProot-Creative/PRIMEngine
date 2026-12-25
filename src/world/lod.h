// lod.h : far chunks as simpler copies (levels of detail). Each chunk is first boiled down to 8 x 8 x 8 cells of 2 x 2 x 2 blocks
// (its "summary": which block mostly fills each cell). A level-k group is 2^k chunks a side, drawn as 16 x 16 x 16 cells of 2^k
// blocks: level 1 = 2 x 2 x 2 chunks (cells of 2), level 2 = 4 x 4 x 4 chunks (cells of 4), level 3 = 8 x 8 x 8 chunks (cells of 8).
// A cell is solid when at least half of the cells it is made of are (level by level, so a floor one block thick stays a floor);
// its look is the block most common in its top half (grass on top of a hill, not the dirt under it).
#pragma once
#include "mesher.h"
#include <functional>

namespace mc {

// a cell's "fill" (thin-aware far copies): 0 = whole (a solid cell fills all of it; air is air); otherwise a solid cell that is only
// partly full - bits 0-7: how much of its volume (1..254 of 255), 8-11: where its contents start (in 16ths of the cell's height),
// 12-15: where they end (+1, in 16ths). Drawn as a smaller box: a tree's trunk stays a thin trunk, a crown a smaller blob.
inline float lodFillAmount(uint16_t f) { return f ? (f & 0xFF) / 255.f : 1.f; }
inline float lodFillLo(uint16_t f) { return f ? ((f >> 8) & 15) / 16.f : 0.f; }
inline float lodFillHi(uint16_t f) { return f ? (((f >> 12) & 15) + 1) / 16.f : 1.f; }

struct LodSummary {
    uint8_t kind = 0;               // 0 all air, 1 every cell is `uni` (whole), 2 `cells`
    uint16_t uni = 0;
    std::vector<uint16_t> cells;    // 8^3 block types (0 air), x fastest, then z, then y
    std::vector<uint16_t> mip4, mip2;   // the same boiled down again: 4^3 cells of 4 blocks, 2^3 cells of 8 (for the coarser far copies - made once here,
                                        // so building a far group reads a few thousand cells instead of halving hundreds of thousands each time)
    std::vector<uint16_t> fill, fill4, fill2;   // each cell's fill (above), the same sizes; empty: every cell whole
    uint16_t at(int x, int y, int z) const { return kind == 0 ? 0 : kind == 1 ? uni : cells[((size_t)y * 8 + z) * 8 + x]; }
    // level 1: 8 cells a side (cells of 2 blocks), level 2: 4 (of 4), level 3: 2 (of 8)
    uint16_t atLevel(int k, int x, int y, int z) const {
        if (kind != 2) return kind == 0 ? 0 : uni;
        if (k <= 1) return cells[((size_t)y * 8 + z) * 8 + x];
        if (k == 2) return mip4[((size_t)y * 4 + z) * 4 + x];
        return mip2[((size_t)y * 2 + z) * 2 + x];
    }
    uint16_t fillAtLevel(int k, int x, int y, int z) const {
        if (kind != 2 || fill.empty()) return 0;
        if (k <= 1) return fill[((size_t)y * 8 + z) * 8 + x];
        if (k == 2) return fill4[((size_t)y * 4 + z) * 4 + x];
        return fill2[((size_t)y * 2 + z) * 2 + x];
    }
    bool sameAs(const LodSummary& o) const { return kind == o.kind && uni == o.uni && cells == o.cells && fill == o.fill; }
};
constexpr uint16_t LOD_UNKNOWN = 0xFFFF;   // not summarized (yet)
LodSummary lodSummarize(const BlockRegistry& reg, const Chunk& c);

// the cells of a level-k group with a one-cell border round it: 18^3 (index ((y + 1) * 18 + (z + 1)) * 18 + (x + 1), x/y/z in -1..16).
// get(chunk position) -> its summary, or null when unknown (those cells: LOD_UNKNOWN)
// fillOut (if given): each cell's fill, the same layout
void lodGroupCells(const BlockRegistry& reg, int k, I3 group, const std::function<const LodSummary*(I3)>& get, std::vector<uint16_t>& out, std::vector<uint16_t>* fillOut = nullptr);
// its triangles (positions relative to the group's corner, in blocks); liquids show as their flat top; partly full cells as smaller boxes
// (fill: from lodGroupCells, or null: all whole). false: nothing to draw
bool lodMesh(const BlockRegistry& reg, int k, const std::vector<uint16_t>& cells, MeshData& out, const std::vector<uint16_t>* fill = nullptr);
// eight cells (index dy * 4 + dz * 2 + dx) into one: a whole solid cell when at least half are whole and solid (its look: the block most
// common in its top half), else a liquid when half are, else a partly full cell when anything solid is in it, else air
void lodMerge8(const BlockRegistry& reg, const uint16_t c[8], const uint16_t f[8], uint16_t& outType, uint16_t& outFill);

inline int lodCellIdx(int x, int y, int z) { return ((y + 1) * 18 + (z + 1)) * 18 + (x + 1); }

// ---- far copies, made in the background (the main thread only hands out jobs and takes the results in) ----
struct LodJob {
    int type = 0;                    // 0: boil a chunk down, 1: build a far group's mesh
    uint64_t epoch = 0;              // (the App's far-copy era: results from before a reset are dropped)
    I3 c{};                          // type 0: the chunk; type 1: the group
    int k = 0;                       // type 1: its level
    Generator gen;                   // type 0 without a copy: the chunk made by this generator (never edited)
    std::unique_ptr<Chunk> copy;     // type 0: a copy of an edited chunk (read on the main thread)
    I3 c0{}; int span = 0;           // type 1: the chunks it reads - span^3 from c0 - and their summaries (shared, never changed)
    std::vector<std::shared_ptr<const LodSummary>> sums;
};
struct LodResult { int type = 0; uint64_t epoch = 0; I3 c{}; int k = 0; LodSummary sum; MeshData mesh; FaceSort sort; };
class LodWorkers {
public:
    explicit LodWorkers(const BlockRegistry& r) : reg(r) {}
    ~LodWorkers() { stop(); }
    void start(int threads);
    void stop();
    void submit(LodJob&& j);         // (builds go before boiling down: what is ready to show first)
    void collect(std::vector<LodResult>& out);
    size_t pending() const { std::lock_guard<std::mutex> l(m); return builds.size() + sums.size() + busy; }
    void drop();                     // forget the jobs not started yet
private:
    void run();
    const BlockRegistry& reg;
    mutable std::mutex m; std::condition_variable cv;
    std::deque<LodJob> builds, sums; std::vector<LodResult> done; size_t busy = 0;
    std::vector<std::thread> threads; bool quit = false;
};
// one job, right here (what a worker does; also for tests)
LodResult lodRunJob(const BlockRegistry& reg, LodJob& j);

} // namespace mc
