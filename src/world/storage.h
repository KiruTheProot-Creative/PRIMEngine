// storage.h : saves chunks into region files (8 x 8 x 8 chunks per file), like Minecraft's region format.
// Only chunks you changed are saved; untouched chunks are simply generated again.
#pragma once
#include "chunk.h"
#include <bitset>
#include <string>
#include <unordered_map>
#include <vector>

namespace mc {

class RegionStore {
public:
    static constexpr int RS = 8;                 // chunks per region side
    explicit RegionStore(std::string dir);
    ~RegionStore() { flush(); }
    bool load(I3 cpos, Chunk& out);              // true if this chunk was saved before
    bool has(I3 cpos);                           // it was saved before (without reading it)
    std::vector<I3> savedChunks();               // every chunk saved here (its folder's region files and what is waiting to be written)
    void save(const Chunk& c);                   // into the region cache (written by flush)
    void flush();                                // write changed regions to disk
    size_t cachedRegions() const { return regions.size(); }
    uint64_t filesRead() const { return reads; }   // region files read whole so far

    static constexpr uint32_t FORMAT = 2;        // 1: 16-bit blocks (milestones 1-2), 2: 32-bit blocks with shape + rotation
    static std::vector<uint8_t> encode(const Chunk& c);   // run-length encoding of the block values
    static bool decode(const std::vector<uint8_t>& data, Chunk& out, int version = FORMAT);

private:
    struct Region { std::vector<std::vector<uint8_t>> blobs; bool dirty = false; uint64_t lastUse = 0; };
    Region& region(I3 rpos);
    std::string path(I3 rpos) const;
    void writeRegion(I3 rpos, const Region& r);
    std::string dir;
    std::unordered_map<I3, Region, I3Hash> regions;
    uint64_t useCounter = 0, reads = 0;
    // which chunks are saved, for every region with a file (found once, then kept up to date): asking about land never changed costs no disk
    using Saved = std::bitset<RS * RS * RS>;
    std::unordered_map<I3, Saved, I3Hash> saved; bool listed = false;
    const Saved* savedIn(I3 rpos);              // null: nothing saved in that region
};

} // namespace mc
