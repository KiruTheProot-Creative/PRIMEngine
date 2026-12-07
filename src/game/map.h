#pragma once
// The map: built from the rooms you have been in. Walking into a room (Room Manager) puts its walls, floor and ceiling on
// the map at once; Map Stations put the rooms they are set to on it (downloaded: not visited yet). The map is drawn from
// those blocks' open faces, merged into big panels. Plain C++, tested on Linux.
#include "../world/world.h"
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace mc {

struct MapQuad {          // one panel of the map (a merged rectangle of block faces)
    float p[4][3];        // corners (world), around the rectangle
    float n[3];           // which way it faces (out of the block, into the open)
    float w, h;           // its size in blocks (for the grid lines)
    float born;           // when this part of the map was seen (for the fade-in)
    bool mine;            // seen with your own eyes (false: only downloaded at a Map Station, not visited yet)
};

struct SeenMap {
    struct ChunkBits { uint64_t bits[CS3 / 64] = {}; uint64_t mine[CS3 / 64] = {}; double changed = 0; int count = 0, mineCount = 0; };
    std::unordered_map<I3, ChunkBits, I3Hash> chunks;
    std::unordered_set<I3, I3Hash> dirty;     // chunks whose panels need building again
    std::unordered_set<uint32_t> doors;       // doors (by object id) that have been seen: drawn in their colour and size
    size_t total = 0;                         // blocks seen

    size_t mineTotal = 0;                     // of those, seen with your own eyes

    bool seen(int x, int y, int z) const;                 // on the map (seen or downloaded)
    bool mine(int x, int y, int z) const;                 // seen with your own eyes
    bool mark(int x, int y, int z, double now, bool own = true);   // true if the map changed (new, or now seen yourself)
    void clear() { chunks.clear(); dirty.clear(); doors.clear(); total = mineTotal = 0; }

};

// looking: rays from the eye put the first solid block each one meets on the map (shut doors stop them). fwd + coneCos: only rays
// within that cone (coneCos -1: all around). The rays come from a fixed spread over the whole sphere; `seq` moves on each call so
// that, frame after frame, every direction gets looked along. Returns how many blocks were new (or newly yours).
int mapSight(const World& w, SeenMap& m, V3 eye, V3 fwd, double coneCos, double range, int rays, uint32_t& seq, double now, bool own, uint32_t dirs = 8192);   // dirs: how fine the spread (a power of two)

// entering a chunk: all of it goes on the map at once - every block that shows on the map and has an open face (seen or not: no holes)
int mapChunk(const World& w, SeenMap& m, I3 cp, double now, bool own = true);   // returns the blocks put on the map that weren't on it

// the map pulse (like a radar): every few seconds a ring goes out from Samus, and every chunk it reaches goes on the map whole
// (like walking into it: mapChunk). Chunks are taken nearest first as the ring passes them, a few a frame; a chunk already put on the
// map is only done again once it has changed (a wall shot open), and one not loaded yet is tried again by the next pulse.
struct MapPulse {
    double every = 5, reach = 88, speed = 26;   // seconds between pulses; how far (blocks, ~5.5 chunks); how fast the ring runs (blocks a second)
    V3 eye{ 0, 0, 0 }; I3 at{ 0, 0, 0 }; double t0 = -1e9; size_t next = 0; bool started = false;   // the pulse now: where, its chunk, when, how far through its chunks; started: a new one this step
    std::vector<I3> order; double orderReach = -1;          // the chunks around (offsets), nearest first
    std::unordered_map<I3, uint32_t, I3Hash> mapped;         // chunks put on the map whole, and their version then
    double duration() const { return reach / speed; }
};
int mapPulseStep(const World& w, SeenMap& m, MapPulse& p, V3 eye, double now, int cap = 12);   // each frame in play; returns the chunks put on the map
bool mapChunkOnce(const World& w, SeenMap& m, MapPulse& p, I3 cp, double now);   // a chunk whole, unless it's on the map already as it is now (walking into it uses this too)

// nothing solid between the eye and that point (within range): it can be seen (doors are checked this way)
bool canSee(const World& w, V3 eye, V3 target, double range);

// the hologram (since 6 Dec): one chunk's seen faces as triangles - smooth ground's corners moved as the game draws them - and lines only
// where the surface bends more than ~60 degrees (a floor meeting a wall, a cliff's edge, a ledge); blocks not "Show on map" (trees) left out
struct MapTri { float p[3][3]; float n[3]; bool mine; };
struct MapLine { float a[3], b[3]; bool mine; };
struct MapSurface { std::vector<MapTri> tris; std::vector<MapLine> lines; float born = 0; };
MapSurface mapSurface(const World& w, const SeenMap& m, I3 chunk);

// the panels of one chunk's seen blocks: their faces that open into air, merged into rectangles (yours and downloaded apart)
std::vector<MapQuad> mapPanels(const World& w, const SeenMap& m, I3 chunk);

bool saveSeenMap(const std::string& path, const SeenMap& m);
bool loadSeenMap(const std::string& path, SeenMap& m);

} // namespace mc
