// chunk.h : 16 x 16 x 16 blocks. The world is an unlimited sparse grid of these.
#pragma once
#include "../core/math.h"
#include "blocks.h"
#include <array>
#include <unordered_map>

namespace mc {

constexpr int CS = 16;                 // chunk size
constexpr int CS3 = CS * CS * CS;

inline I3 chunkOf(int x, int y, int z) { return { floorDiv(x, CS), floorDiv(y, CS), floorDiv(z, CS) }; }

struct Chunk {
    I3 pos;                            // chunk coordinates (block = pos * 16 + local)
    std::array<BlockId, CS3> b{};      // x fastest, then z, then y
    int nonAir = 0;
    bool modified = false;             // differs from what the generator makes: must be saved
    uint32_t version = 0;              // bumped on every change (stale meshes are thrown away)
    uint32_t serial = 0;               // which one it is of all ever loaded (with the version: the same blocks as before?)
    int emitters = 0;                  // glowing blocks in it (kept by World): light is only worked out near these
    int mirrors = 0;                   // mirror blocks in it (kept by World)
    std::unordered_map<uint16_t, uint16_t> extra;   // per block (its index): overlay quarter turns, 2 bits per face (Ctrl+R); gone when the block changes

    static int idx(int lx, int ly, int lz) { return (ly * CS + lz) * CS + lx; }
    BlockId get(int lx, int ly, int lz) const { return b[idx(lx, ly, lz)]; }
    void set(int lx, int ly, int lz, BlockId id) {
        BlockId& c = b[idx(lx, ly, lz)];
        if (c == id) return;
        if (!extra.empty() && (typeOf(c) != typeOf(id) || rotOf(c) != rotOf(id))) extra.erase((uint16_t)idx(lx, ly, lz));   // (another block: its overlays' turns go)
        nonAir += (id != AIR) - (c != AIR);
        c = id; version++;
    }
    void recount() { nonAir = 0; for (auto v : b) nonAir += v != AIR; }
};

} // namespace mc
