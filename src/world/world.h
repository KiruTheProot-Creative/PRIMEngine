// world.h : an unlimited world of chunks. Chunks are loaded around the player, generated if new,
// and saved to region files when changed. Coordinates are plain ints (about +-2 billion blocks).
#pragma once
#include <set>
#include "chunk.h"
#include "storage.h"
#include "terrain.h"
#include "smooth.h"
#include <functional>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace mc {

struct Generator {
    enum Kind { Flat = 0, Void = 1, Terrain = 2 };
    int kind = Flat;
    std::vector<std::pair<BlockId, int>> layers;   // flat world: (block, thickness) from the bottom up, ending at y = -1
    std::shared_ptr<const TerrainGen> terrain;     // Terrain: hills, cliffs, caves ... (terrain.h)
    void fill(Chunk& c) const;
    bool uniform() const { return kind != Terrain || !terrain; }   // every chunk at one height is the same (flat, void)
};

// the flat surface of a mirror: points p with p[axis] == coord; sign = which way it faces (+1 / -1)
struct MirrorPlane { bool valid = false; int axis = 0, sign = 1; double coord = 0; V3 center{ 0, 0, 0 }; double dist = 0; };

struct Box3 { V3 lo, hi; };   // an axis-aligned box in world coordinates (blocks)

struct Hit { int x, y, z; int nx, ny, nz; double t; double px, py, pz; float fx = 0, fy = 0, fz = 0; };   // block, side hit (outward), distance, exact point; fx..fz: the surface's real direction (a slope's; all 0: the side's)
inline V3 hitNormal(const Hit& h) { return h.fx != 0 || h.fy != 0 || h.fz != 0 ? V3{ h.fx, h.fy, h.fz } : V3{ (double)h.nx, (double)h.ny, (double)h.nz }; }

class World {
public:
    explicit World(const BlockRegistry& r) : reg(r) {}
    BlockId find(const std::string& name) const { return reg.find(name); }
    const BlockRegistry& reg;
    Generator gen;
    std::unique_ptr<RegionStore> store;               // null = nothing is saved (tests, previews)

    // chunks
    Chunk* chunk(I3 c) const { auto it = chunks.find(c); return it == chunks.end() ? nullptr : it->second.get(); }
    Chunk& loadChunk(I3 c);                           // from disk, else generated
    void unloadChunk(I3 c);                           // saves it first if you changed it
    std::vector<std::unique_ptr<Chunk>> spare; static constexpr size_t kSpare = 4096;   // chunks let go, for the next ones to come: giving back 16 KB each took Windows up to a millisecond - a second for a jump across the map
    void peekChunk(I3 c, Chunk& out);                 // a copy of a chunk (loaded, saved or generated) without loading it (far copies)
    bool untouched(I3 c) { return !chunk(c) && !(store && store->has(c)); }   // never changed: exactly what the generator makes (the same at every x, z)
    size_t loadedCount() const { return chunks.size(); }
    uint64_t unloads = 0;                             // counts every chunk let go (anything keeping per-chunk data: tidy up only when it changed)

    // blocks (world coordinates)
    BlockId get(int x, int y, int z) const { const Chunk* c = chunk(chunkOf(x, y, z)); return c ? c->get(floorMod(x, CS), floorMod(y, CS), floorMod(z, CS)) : AIR; }
    bool loaded(int x, int y, int z) const { return chunk(chunkOf(x, y, z)) != nullptr; }
    void set(int x, int y, int z, BlockId id);       // loads the chunk if needed, marks meshes to rebuild
    // a placed block's overlay, turned by hand (Ctrl+R): quarter turns 0..3 on one of its faces (gone when the block changes)
    int overlayTurns(int x, int y, int z, int face) const;
    void setOverlayTurns(int x, int y, int z, int face, int turns);
    static constexpr int MULTI_REACH = 64;            // a multi-block picture lines up with the corner of its group: counted this far at most

    // loads missing chunks near `center` (nearest first, at most maxLoads per call) and unloads far ones
    bool streamed = false; I3 streamAt{ 0, 0, 0 }; int streamRH = 0, streamRV = 0; size_t streamPos = 0; uint64_t streamUnloads = 0;   // (stream: how far through its list it is, and for where)
    void stream(I3 center, int radiusH, int radiusV, int maxLoads, double maxMs = 1e9);   // maxMs: stop loading after this long (a frame's share)
    void saveAll();                                   // every changed chunk + region files
    std::vector<I3> savedChunks() { return store ? store->savedChunks() : std::vector<I3>{}; }   // (the map editor reads the whole saved world)
    bool loadSaved(I3 cpos, Chunk& out) { return store && store->load(cpos, out); }

    // chunks whose mesh must be rebuilt (filled by set / load)
    std::unordered_set<I3, I3Hash> dirty;
    // the chunk columns (x, z) edited since the map editor last read them (only while trackColumns: the map editor is open)
    bool trackColumns = false; std::set<std::pair<int, int>> columnsChanged;

    // queries
    bool raycast(V3 origin, V3 dir, double maxT, Hit& hit) const;
    // the same past the loaded chunks (shots, aiming: what is drawn far off as a simpler copy is hit too): a chunk in the way is loaded, unless `farAir`
    // knows there is nothing in it. maxLoads: no more than this many (then it ends there; the next look goes on)
    std::function<bool(I3)> farAir; bool rayFar(V3 origin, V3 dir, double maxT, Hit& hit, int maxLoads = 64);
    bool needBox(V3 lo, V3 hi, int maxLoads = 1 << 30);   // the chunks this box touches are loaded (true: all of them are now)
    struct Hold { I3 lo, hi; }; std::vector<Hold> holds;   // chunks kept though nobody is near them (around an enemy far off)
    bool solidAt(int x, int y, int z) const;          // unloaded chunks count as solid so you never fall through
    bool boxFree(V3 feet, double halfW, double height) const;   // also checks objectSolids
    bool groundBelow(V3 feet, double halfW, double down) const;   // something to stand on within `down` below (or half a block above: a slope) - blocks, objects, and smooth ground, which is only a surface
    // smooth ground's surface around a region, gathered once (a move checks many boxes close together)
    struct SmoothNear { bool any = false; std::vector<SmoothTri> tris; std::vector<I3> buried; };
    void smoothNear(const double lo[3], const double hi[3], SmoothNear& out) const;
    bool boxFreeWith(V3 feet, double halfW, double height, const SmoothNear* sn, bool objects = true) const;   // sn: from smoothNear over a region holding the box (null: gathered here)
    bool shapeSteep(V3 feet, double halfW, V3& n) const;   // is he held up only by a shaped block's side too steep to stand on (n: the way it faces)?
    std::vector<Box3> objectSolids;                   // collision boxes of the objects in the world (doors, props ...)
    std::vector<Box3> sightBlockers;                  // what you can't see (or light can't get) through besides blocks: shut doors
    double sightBlocked(V3 o, V3 d, double maxT, const V3* ignoreInside = nullptr) const;   // the nearest blocker along the ray (maxT: none); ignoreInside: not the box with this point in it
    // moves a box (feet position) with collision; stepUp > 0 lets a walker climb steps that low while on the ground
    V3 moveBox(V3 feet, V3& vel, double halfW, double height, double dt, bool& onGround, double stepUp = 0, double steepY = 0.6) const;   // steepY: smooth ground whose normal points up less than this (about 53 degrees) is too steep to stand on (0: any)
    // smooth ground (smooth.h) right under a point (within `reach` below it): which way it faces
    bool groundNormal(V3 feet, double reach, V3& n) const;

    std::unordered_map<I3, std::unique_ptr<Chunk>, I3Hash> chunks;
    void recountEmitters();                           // after blocks were edited (a block may glow or mirror now)
    // the nearest mirror surface that faces the camera and is in front of it (within maxDist blocks)
    MirrorPlane nearestMirror(V3 cam, V3 forward, double maxDist) const;

    // liquids: water and lava flow (fall first, then level out sideways); the amount of liquid never changes.
    // Only liquid near something that changed is looked at, so still pools cost nothing.
    std::unordered_set<I3, I3Hash> liquidActive;
    int tickLiquids();                                // one step (call 10 times a second); returns how many blocks changed
    int liquidAt(V3 p) const;                         // 0 = not in a liquid, 1 water, 2 lava (counts how full the block is; a block standing in water: all of it)
    bool canSoak(BlockId v) const;                    // a dry block that water can stand in (not a full cube, not a liquid)
    bool keepWet = false;                             // (the liquids themselves wetting / drying blocks: set() takes the value as it is)
    double liquidTimer = 0; uint64_t liquidTick = 0;
    bool emittersNear(I3 c) const;                    // any glowing block in this chunk or the 26 around it

private:
    void markAround(I3 c);
    void markAll27(I3 c);
    void touchLiquid(int x, int y, int z);
    int countEmitters(const Chunk& c) const;
    int countMirrors(const Chunk& c) const;
    std::vector<I3> offsets; int offH = -1, offV = -1;   // cached load order (nearest first)
};

} // namespace mc
