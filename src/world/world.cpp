#include "world.h"
#include "shapes.h"
#include "smooth.h"
#include <chrono>
#include <climits>
#include <algorithm>
#include <atomic>
#include <unordered_map>

namespace mc {

void Generator::fill(Chunk& c) const {
    c.b.fill(AIR); c.nonAir = 0; c.modified = false;
    if (kind == Terrain && terrain) { terrain->fill(c); c.recount(); return; }
    if (kind != Flat || layers.empty()) return;
    int total = 0; for (auto& l : layers) total += l.second;
    int y0 = c.pos.y * CS, bottom = -total;
    if (y0 + CS <= bottom || y0 >= 0) return;
    for (int ly = 0; ly < CS; ly++) {
        int y = y0 + ly; if (y < bottom || y >= 0) continue;
        int acc = bottom; BlockId id = AIR;
        for (auto& l : layers) { if (y < acc + l.second) { id = l.first; break; } acc += l.second; }
        for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) c.b[Chunk::idx(lx, ly, lz)] = id;
    }
    c.recount();
}

void World::markAround(I3 c) {
    for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        I3 n{ c.x + dx, c.y + dy, c.z + dz }; if (chunk(n)) dirty.insert(n);
    }
}

Chunk& World::loadChunk(I3 c) {
    if (Chunk* e = chunk(c)) return *e;
    std::unique_ptr<Chunk> ch; if (spare.empty()) ch = std::make_unique<Chunk>(); else { ch = std::move(spare.back()); spare.pop_back(); ch->b.fill(AIR); ch->extra.clear(); ch->nonAir = 0; ch->modified = false; ch->version = 0; ch->emitters = ch->mirrors = 0; } ch->pos = c;
    if (!(store && store->load(c, *ch))) gen.fill(*ch);
    else ch->modified = false;   // matches what is on disk
    Chunk& ref = *ch; ref.emitters = countEmitters(ref); ref.mirrors = countMirrors(ref); { static std::atomic<uint32_t> loads{ 0 }; ref.serial = ++loads; } chunks.emplace(c, std::move(ch));
    if (store) {   // (saved before blocks could stand in water: water beside one wakes up and fills it)
        BlockId wt = reg.liquidBlock(1); bool any = false;
        if (wt) for (BlockId v : ref.b) if (v != AIR && typeOf(v) == typeOf(wt)) { any = true; break; }
        if (any) for (int y = 0; y < CS; y++) for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) {
            BlockId v = ref.get(x, y, z); if (v == AIR || reg.get(v).liquid != 1) continue;
            static const int d[5][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, -1, 0 } };
            for (auto& o : d) { int nx = x + o[0], ny = y + o[1], nz = z + o[2]; if (nx < 0 || ny < 0 || nz < 0 || nx >= CS || ny >= CS || nz >= CS) continue;
                if (canSoak(ref.get(nx, ny, nz))) { liquidActive.insert({ c.x * CS + x, c.y * CS + y, c.z * CS + z }); break; } }
        }
    }
    markAround(c);               // its neighbours can now hide the faces they share with it
    if (ref.emitters) markAll27(c);   // and its lamps light them up
    return ref;
}

void World::peekChunk(I3 c, Chunk& out) {
    if (const Chunk* e = chunk(c)) { out = *e; return; }
    out = Chunk{}; out.pos = c;
    if (!(store && store->load(c, out))) gen.fill(out);
}

void World::unloadChunk(I3 c) {
    auto it = chunks.find(c); if (it == chunks.end()) return;
    if (it->second->modified && store) store->save(*it->second);
    if (spare.size() < kSpare) spare.push_back(std::move(it->second)); chunks.erase(it); dirty.erase(c); unloads++;
}

static bool glowsIn(const BlockRegistry& reg, BlockId v) {   // a glowing block, or one standing in (glowing) lava
    if (v == AIR) return false; if (reg.get(v).lightOf()) return true;
    if (soakOf(v) == 2) { BlockId l = reg.liquidBlock(2); return l && reg.get(l).lightOf(); }
    return false;
}
void World::set(int x, int y, int z, BlockId id) {
    I3 cp = chunkOf(x, y, z); Chunk& c = loadChunk(cp);
    if (trackColumns) columnsChanged.insert({ cp.x, cp.z });
    int lx = floorMod(x, CS), ly = floorMod(y, CS), lz = floorMod(z, CS);
    if (!keepWet) {   // water and blocks that are not full cubes: placed into water they stand in it, taken out of it the water stays
        BlockId was = c.get(lx, ly, lz); int wasLiq = was != AIR ? reg.get(was).liquid : 0, wasSoak = soakOf(was);
        if (id != AIR && (id & WET) && !wasSoak && !wasLiq) id &= ~SOAK;
        else if (id != AIR && !(id & WET) && canSoak(id)) {   // into water it stands in water, into lava in lava
            int k = wasSoak ? wasSoak : (wasLiq && liquidLevel(was) >= 8 ? wasLiq : 0);
            if (k) id = (id & ~HOT) | WET | (k == 2 ? HOT : 0);
        }
        if (id == AIR && wasSoak) { BlockId w = reg.liquidBlock(wasSoak); if (w) id = makeLiquid(w, 16); }
    }
    if (c.get(lx, ly, lz) == id) return;
    BlockId old = c.get(lx, ly, lz);
    c.set(lx, ly, lz, id); c.modified = true;
    if (glowsIn(reg, old)) c.emitters--;
    if (glowsIn(reg, id)) c.emitters++;
    if (old != AIR && reg.get(old).mirror) c.mirrors--;
    if (id != AIR && reg.get(id).mirror) c.mirrors++;
    touchLiquid(x, y, z);
    // light reaches up to 15 blocks: near a lamp, every chunk around has to be redrawn
    if (glowsIn(reg, old) || glowsIn(reg, id) || emittersNear(cp)) markAll27(cp);
    // a picture over a group of blocks (lined up with the group's corner): every block along its rows may show another tile now
    if ((old != AIR && reg.get(old).hasMulti() && !reg.get(old).multiWorld) || (id != AIR && reg.get(id).hasMulti() && !reg.get(id).multiWorld)) {
        int reach = (MULTI_REACH + CS - 1) / CS;
        for (int k = -reach; k <= reach; k++) for (int a = 0; a < 3; a++) { I3 n = cp; (a == 0 ? n.x : a == 1 ? n.y : n.z) += k; if (chunk(n)) dirty.insert(n); }
    }
    // this chunk, plus every neighbour whose border (and corner shading) touches the block - with smooth ground, two blocks in: its corners read
    // two blocks out, so a block one in from the border moves the corners the two chunks share (only this one was drawn again: a crack along the border)
    const int m = reg.smoothUsed ? 2 : 1;
    int ax[2] = { 0, lx < m ? -1 : lx >= CS - m ? 1 : 0 }, ay[2] = { 0, ly < m ? -1 : ly >= CS - m ? 1 : 0 }, az[2] = { 0, lz < m ? -1 : lz >= CS - m ? 1 : 0 };
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) for (int k = 0; k < 2; k++) {
        I3 n{ cp.x + ax[i], cp.y + ay[j], cp.z + az[k] }; if (chunk(n)) dirty.insert(n);
    }
}

int World::overlayTurns(int x, int y, int z, int face) const {
    const Chunk* c = chunk(chunkOf(x, y, z)); if (!c || c->extra.empty() || face < 0 || face > 5) return 0;
    auto it = c->extra.find((uint16_t)Chunk::idx(floorMod(x, CS), floorMod(y, CS), floorMod(z, CS)));
    return it == c->extra.end() ? 0 : (it->second >> (face * 2)) & 3;
}
void World::setOverlayTurns(int x, int y, int z, int face, int turns) {
    if (face < 0 || face > 5) return;
    I3 cp = chunkOf(x, y, z); Chunk* c = chunk(cp); if (!c) return;
    uint16_t at = (uint16_t)Chunk::idx(floorMod(x, CS), floorMod(y, CS), floorMod(z, CS));
    uint16_t was = 0; auto it = c->extra.find(at); if (it != c->extra.end()) was = it->second;
    uint16_t v = (uint16_t)((was & ~(3u << (face * 2))) | ((uint32_t)(turns & 3) << (face * 2)));
    if (v == was) return;
    if (v) c->extra[at] = v; else c->extra.erase(at);
    c->modified = true; c->version++; markAround(cp);
}

// ------------------------------------------------------------------ liquids
void World::touchLiquid(int x, int y, int z) {
    static const int d[7][3] = { { 0, 0, 0 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    for (auto& o : d) {
        int px = x + o[0], py = y + o[1], pz = z + o[2];
        BlockId v = get(px, py, pz);
        if (v != AIR && (reg.get(v).liquid || (v & WET))) liquidActive.insert({ px, py, pz });
    }
}

int World::liquidAt(V3 p) const {
    int x = ifloor(p.x), y = ifloor(p.y), z = ifloor(p.z);
    BlockId v = get(x, y, z); if (v == AIR) return 0;
    if (v & WET) return soakOf(v);   // standing in water / lava: the whole block
    const BlockDef& d = reg.get(v); if (!d.liquid) return 0;
    BlockId above = get(x, y + 1, z);
    double h = (above != AIR && (reg.get(above).liquid == d.liquid || soakOf(above) == d.liquid)) ? 1.0 : liquidLevel(v) / 16.0;
    return p.y - y <= h ? d.liquid : 0;
}

bool World::canSoak(BlockId v) const {
    if (v == AIR || (v & WET)) return false;
    const BlockDef& d = reg.get(v); if (d.liquid || d.render == Render::Air) return false;
    return resolveShape(v, d) != Shapes::FULL || d.smooth;   // (smooth ground: its surface pulls back from the water inside its block - the water fills the rest)
}
int World::tickLiquids() {
    liquidTick++;
    std::vector<I3> cells(liquidActive.begin(), liquidActive.end());
    liquidActive.clear();
    std::sort(cells.begin(), cells.end(), [](const I3& a, const I3& b) { return a.y < b.y; });   // lowest first: falls settle in one step
    if (cells.size() > 6000) { for (size_t i = 6000; i < cells.size(); i++) liquidActive.insert(cells[i]); cells.resize(6000); }
    int changed = 0;
    BlockId stone = find("stone"), cobble = find("cobblestone");
    for (const I3& p : cells) {
        BlockId v = get(p.x, p.y, p.z); if (v == AIR || !loaded(p.x, p.y, p.z)) continue;
        if (v & WET) {   // a block standing in water (lava): it dries when none is left beside it or above it (lava: or water touches it)
            int sk = soakOf(v); bool water = false;
            I3 nb[5] = { { p.x + 1, p.y, p.z }, { p.x - 1, p.y, p.z }, { p.x, p.y, p.z + 1 }, { p.x, p.y, p.z - 1 }, { p.x, p.y + 1, p.z } };
            for (int k = 0; k < 5 && !water; k++) { if (!loaded(nb[k].x, nb[k].y, nb[k].z)) { water = true; break; } BlockId n = get(nb[k].x, nb[k].y, nb[k].z); water = (n != AIR && reg.get(n).liquid == sk) || (k == 4 && soakOf(n) == sk); }
            if (!water && reg.get(v).smooth)   // (smooth ground: water touching it at a corner too - its surface sinks toward that corner)
                for (int k = 0; k < 4 && !water; k++) { int ox = k & 1 ? 1 : -1, oz = k & 2 ? 1 : -1; if (!loaded(p.x + ox, p.y, p.z + oz)) { water = true; break; } BlockId n = get(p.x + ox, p.y, p.z + oz); water = n != AIR && reg.get(n).liquid == sk; }
            if (water && sk == 2) for (int k = 0; k < 6; k++) { int o[3] = { 0, 0, 0 }; o[k / 2] = k % 2 ? -1 : 1; BlockId n = get(p.x + o[0], p.y + o[1], p.z + o[2]); if ((n != AIR && reg.get(n).liquid == 1) || soakOf(n) == 1) { water = false; break; } }
            if (!water) { keepWet = true; set(p.x, p.y, p.z, v & ~SOAK); keepWet = false; changed++; }
            continue;
        }
        const BlockDef& d = reg.get(v); if (!d.liquid) continue;
        int kind = d.liquid; bool spring = d.spring;
        if (kind == 2 && liquidTick % 5) { liquidActive.insert(p); continue; }   // lava is thick: moves 5 times slower
        BlockId flow = reg.liquidBlock(kind); if (!flow) continue;
        int L = spring ? 16 : liquidLevel(v), start = L;

        // lava touching water hardens: stone where it was deep, cobblestone at thin edges
        if (kind == 2) {
            bool water = false;
            for (int k = 0; k < 6 && !water; k++) { int o[3] = { 0, 0, 0 }; o[k / 2] = k % 2 ? -1 : 1; BlockId n = get(p.x + o[0], p.y + o[1], p.z + o[2]); water = (n != AIR && reg.get(n).liquid == 1) || soakOf(n) == 1; }
            if (water) { set(p.x, p.y, p.z, (spring || L >= 12) ? (stone ? stone : cobble) : (cobble ? cobble : stone)); changed++; continue; }
        }
        // fall
        if (loaded(p.x, p.y - 1, p.z)) {
            BlockId b = get(p.x, p.y - 1, p.z);
            if (b == AIR) { set(p.x, p.y - 1, p.z, makeLiquid(flow, L)); L = 0; changed++; }
            else if (reg.get(b).liquid == kind && !reg.get(b).spring && liquidLevel(b) < 16) {
                int m = std::min(L, 16 - liquidLevel(b)); set(p.x, p.y - 1, p.z, makeLiquid(flow, liquidLevel(b) + m)); L -= m; changed++;
            }
        }
        if (L > 0) {   // water (and lava) fills the blocks around that are not full cubes (below it, and beside it once it is half full)
            I3 nb[5] = { { p.x, p.y - 1, p.z }, { p.x + 1, p.y, p.z }, { p.x - 1, p.y, p.z }, { p.x, p.y, p.z + 1 }, { p.x, p.y, p.z - 1 } };
            for (int k = 0; k < 5 && L > 0; k++) {
                if (k > 0 && L < 8) break;
                if (!loaded(nb[k].x, nb[k].y, nb[k].z)) continue;
                BlockId nv = get(nb[k].x, nb[k].y, nb[k].z); if (!canSoak(nv)) continue;
                keepWet = true; set(nb[k].x, nb[k].y, nb[k].z, nv | WET | (kind == 2 ? HOT : 0)); keepWet = false; changed++;
                if (!spring && !reg.get(nv).smooth) L -= std::min(L, 2);   // (smooth ground's shore and floor: free - a lake would sink and stir all over)
            }
            if (L >= 8) for (int k = 0; k < 4; k++) {   // smooth ground touching it at a corner (free, like its shore)
                int ox = k & 1 ? 1 : -1, oz = k & 2 ? 1 : -1; if (!loaded(p.x + ox, p.y, p.z + oz)) continue;
                BlockId nv = get(p.x + ox, p.y, p.z + oz); if (!canSoak(nv) || !reg.get(nv).smooth) continue;
                keepWet = true; set(p.x + ox, p.y, p.z + oz, nv | WET | (kind == 2 ? HOT : 0)); keepWet = false; changed++;
            }
        }
        if (spring) L = 16;
        // level out sideways: give each lower neighbour half the difference (water needs a step of 2, thick lava a step of 4)
        if (L > 0) {
            int need = kind == 2 ? 4 : 2;
            I3 nb[4] = { { p.x + 1, p.y, p.z }, { p.x, p.y, p.z + 1 }, { p.x - 1, p.y, p.z }, { p.x, p.y, p.z - 1 } };
            int first = (int)((liquidTick + (uint64_t)(p.x * 7 + p.z * 13)) & 3);   // a different neighbour first each time: no drift to one side
            for (int j = 0; j < 4 && L > 0; j++) {
                const I3& n = nb[(first + j) & 3];
                if (!loaded(n.x, n.y, n.z)) continue;
                BlockId nv = get(n.x, n.y, n.z); int ln;
                if (nv == AIR) ln = 0;
                else if (reg.get(nv).liquid == kind && !reg.get(nv).spring) ln = liquidLevel(nv);
                else continue;
                if (L - ln < need) continue;
                int m = (L - ln) / 2;
                set(n.x, n.y, n.z, makeLiquid(flow, ln + m)); changed++;
                if (!spring) L -= m;
            }
        }
        if (!spring && L != start) { set(p.x, p.y, p.z, L > 0 ? makeLiquid(flow, L) : AIR); changed++; }
    }
    return changed;
}

int World::countEmitters(const Chunk& c) const {
    if (!c.nonAir) return 0;
    int n = 0; for (BlockId v : c.b) if (glowsIn(reg, v)) n++;
    return n;
}
void World::recountEmitters() { for (auto& kv : chunks) { kv.second->emitters = countEmitters(*kv.second); kv.second->mirrors = countMirrors(*kv.second); } }
int World::countMirrors(const Chunk& c) const {
    if (!c.nonAir) return 0;
    int n = 0; for (BlockId v : c.b) if (v != AIR && reg.get(v).mirror) n++;
    return n;
}
MirrorPlane World::nearestMirror(V3 cam, V3 fwd, double maxDist) const {
    MirrorPlane best; best.dist = maxDist;
    I3 cc = chunkOf(ifloor(cam.x), ifloor(cam.y), ifloor(cam.z)); int R = (int)(maxDist / CS) + 1;
    for (int dy = -R; dy <= R; dy++) for (int dz = -R; dz <= R; dz++) for (int dx = -R; dx <= R; dx++) {
        const Chunk* ch = chunk({ cc.x + dx, cc.y + dy, cc.z + dz }); if (!ch || !ch->mirrors) continue;
        for (int ly = 0; ly < CS; ly++) for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
            BlockId v = ch->get(lx, ly, lz); if (v == AIR || !reg.get(v).mirror) continue;
            int bx = ch->pos.x * CS + lx, by = ch->pos.y * CS + ly, bz = ch->pos.z * CS + lz;
            const SBox& b = Shapes::get().variant(resolveShape(v, reg.get(v)), rotOf(v)).bounds;
            for (int f = 0; f < 6; f++) {
                int a = f / 2, sg = (f % 2 == 0) ? 1 : -1;
                double cell[3] = { (double)bx, (double)by, (double)bz }, camv[3] = { cam.x, cam.y, cam.z }, fw[3] = { fwd.x, fwd.y, fwd.z };
                double coord = cell[a] + (sg > 0 ? b.hi[a] : b.lo[a]);
                if ((camv[a] - coord) * sg <= 0.01) continue;                         // the camera must be in front of this side
                int n[3] = { bx, by, bz }; n[a] += sg;                                // covered by a solid neighbour: not visible
                if ((sg > 0 ? b.hi[a] : 1 - b.lo[a]) > 0.999) { BlockId nb = get(n[0], n[1], n[2]); if (nb != AIR && reg.get(nb).render == Render::Opaque && resolveShape(nb, reg.get(nb)) == Shapes::FULL) continue; }
                double c[3] = { cell[0] + (b.lo[0] + b.hi[0]) * 0.5, cell[1] + (b.lo[1] + b.hi[1]) * 0.5, cell[2] + (b.lo[2] + b.hi[2]) * 0.5 }; c[a] = coord;
                double d[3] = { c[0] - camv[0], c[1] - camv[1], c[2] - camv[2] }, dist = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (dist >= best.dist) continue;
                if (dist > 2 && (d[0] * fw[0] + d[1] * fw[1] + d[2] * fw[2]) / dist < 0.2) continue;   // behind or far to the side
                best.valid = true; best.axis = a; best.sign = sg; best.coord = coord; best.center = { c[0], c[1], c[2] }; best.dist = dist;
            }
        }
    }
    return best;
}
bool World::emittersNear(I3 c) const {
    for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) { const Chunk* n = chunk({ c.x + dx, c.y + dy, c.z + dz }); if (n && n->emitters) return true; }
    return false;
}
void World::markAll27(I3 c) {
    for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) { I3 n{ c.x + dx, c.y + dy, c.z + dz }; if (chunk(n)) dirty.insert(n); }
}

void World::stream(I3 center, int rh, int rv, int maxLoads, double maxMs) {
    auto t0 = std::chrono::steady_clock::now();
    if (rh != offH || rv != offV) {
        offsets.clear();
        for (int dy = -rv; dy <= rv; dy++) for (int dz = -rh; dz <= rh; dz++) for (int dx = -rh; dx <= rh; dx++)
            if (dx * dx + dz * dz <= rh * rh + rh) offsets.push_back({ dx, dy, dz });
        std::sort(offsets.begin(), offsets.end(), [](const I3& a, const I3& b) {
            return a.x * a.x + a.y * a.y * 2 + a.z * a.z < b.x * b.x + b.y * b.y * 2 + b.z * b.z; });
        offH = rh; offV = rv;
    }
    // the same place as before: go on where it stopped; all there already: nothing to look at (12 000 lookups a frame, standing still)
    const bool here = streamed && center == streamAt && rh == streamRH && rv == streamRV && unloads == streamUnloads;
    if (!here) { streamPos = 0; streamed = true; streamAt = center; streamRH = rh; streamRV = rv; }
    int loadedNow = 0;
    for (; streamPos < offsets.size(); streamPos++) {
        const I3& o = offsets[streamPos];
        if (loadedNow >= maxLoads) break;
        I3 c{ center.x + o.x, center.y + o.y, center.z + o.z };
        if (!chunk(c)) {
            loadChunk(c); loadedNow++;
            if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() > maxMs) { streamPos++; break; }   // (24 at once was up to 34 ms: a hitch)
        }
    }
    // unload what is clearly out of range (a margin avoids load/unload flicker at the edge)
    if (here) return;
    std::vector<I3> drop;
    for (auto& kv : chunks) {
        I3 d{ kv.first.x - center.x, kv.first.y - center.y, kv.first.z - center.z };
        if (d.x * d.x + d.z * d.z > (rh + 2) * (rh + 2) || std::abs(d.y) > rv + 2) { bool held = false; const I3& q = kv.first; for (const Hold& h : holds) held = held || (q.x >= h.lo.x && q.x <= h.hi.x && q.y >= h.lo.y && q.y <= h.hi.y && q.z >= h.lo.z && q.z <= h.hi.z); if (!held) drop.push_back(kv.first); }
    }
    for (auto& c : drop) unloadChunk(c);
    streamUnloads = unloads;
}

void World::saveAll() {
    if (!store) return;
    for (auto& kv : chunks) if (kv.second->modified) { store->save(*kv.second); kv.second->modified = false; }
    store->flush();
}

// ------------------------------------------------------------------ queries
namespace {
// blocks for the smooth-ground checks: remembers the last chunk (they look at a lot of blocks close together); not loaded: SMOOTH_UNKNOWN
struct SmoothLook {
    const World& w; mutable I3 cc{ INT_MIN, INT_MIN, INT_MIN }; mutable const Chunk* c = nullptr;
    explicit SmoothLook(const World& ww) : w(ww) {}
    BlockId get(int x, int y, int z) const {
        I3 k = chunkOf(x, y, z); if (k != cc) { cc = k; c = w.chunk(k); }
        return c ? c->get(floorMod(x, CS), floorMod(y, CS), floorMod(z, CS)) : SMOOTH_UNKNOWN;
    }
    SmoothCls cls(int x, int y, int z) const { return smoothClass(w.reg, get(x, y, z)); }
};
// The surface of a smooth block, kept: working its corners out reads hundreds of blocks, and whoever walks on smooth ground asks for the
// same few over and over. Good as long as the chunks it reads (up to 3 blocks around it) are the ones they were; each thread keeps its own.
struct SmoothKept { uint64_t stamp = 0; std::vector<SmoothTri> tris; };
const SmoothKept& smoothBlock(const SmoothLook& L, int x, int y, int z) {
    static thread_local std::unordered_map<I3, SmoothKept, I3Hash> kept;
    uint64_t s = 1469598103934665603ull; auto mix = [&](uint64_t v) { s = (s ^ v) * 1099511628211ull; }; mix((uint64_t)(uintptr_t)&L.w); mix(L.w.reg.changes);
    const I3 a = chunkOf(x - 3, y - 3, z - 3), b = chunkOf(x + 3, y + 3, z + 3);
    for (int cy = a.y; cy <= b.y; cy++) for (int cz = a.z; cz <= b.z; cz++) for (int cx = a.x; cx <= b.x; cx++) { const I3 k{ cx, cy, cz }; if (k != L.cc) { L.cc = k; L.c = L.w.chunk(k); } mix(L.c ? ((uint64_t)L.c->serial << 32 | L.c->version) : 0); }
    if (kept.size() > 40000) kept.clear();
    SmoothKept& q = kept[{ x, y, z }]; if (q.stamp == s) return q; q.stamp = s; q.tris.clear(); q.tris.shrink_to_fit();
    smoothSurface([&](int i, int j, int k) { return L.cls(i, j, k); }, x, y, z, x, y, z, q.tris); return q;
}
void smoothOf(const SmoothLook& L, int x0, int y0, int z0, int x1, int y1, int z1, std::vector<SmoothTri>& out, std::vector<I3>* buried) {   // as smoothSurface
    for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
        if (L.cls(x, y, z) != SC_SMOOTH) continue;
        const bool open = L.cls(x + 1, y, z) == SC_OPEN || L.cls(x - 1, y, z) == SC_OPEN || L.cls(x, y + 1, z) == SC_OPEN || L.cls(x, y - 1, z) == SC_OPEN || L.cls(x, y, z + 1) == SC_OPEN || L.cls(x, y, z - 1) == SC_OPEN;
        if (!open) { if (buried) buried->push_back({ x, y, z }); continue; }
        const SmoothKept& k = smoothBlock(L, x, y, z); out.insert(out.end(), k.tris.begin(), k.tris.end());
    }
}
}

bool World::groundNormal(V3 f, double reach, V3& n) const {
    if (!reg.smoothUsed) return false;
    SmoothLook L(*this); auto cls = [&](int x, int y, int z) { return L.cls(x, y, z); };
    int x = ifloor(f.x), y = ifloor(f.y), z = ifloor(f.z);
    std::vector<SmoothTri> tris; smoothOf(L, x - 1, y - 1 - (int)std::ceil(reach), z - 1, x + 1, y + 1, z + 1, tris, nullptr);
    V3 o{ f.x, f.y + 0.3, f.z }, d{ 0, -1, 0 }; double best = 0.3 + reach; bool any = false;
    for (const SmoothTri& t : tris) {
        double tt; if (!rayTri(o, d, t.a, t.b, t.c, tt) || tt > best) continue;
        V3 nn = normalize(cross(t.b - t.a, t.c - t.a)); if (nn.y < 0) nn = nn * -1.0;
        best = tt; n = nn; any = true;
    }
    return any;
}

bool World::solidAt(int x, int y, int z) const {
    const Chunk* c = chunk(chunkOf(x, y, z));
    if (!c) return true;
    BlockId v = c->get(floorMod(x, CS), floorMod(y, CS), floorMod(z, CS));
    return v != AIR && reg.get(v).solid;
}

// the ray against one shape's boxes (block-local); t along the ray, n = side entered
static bool rayBoxes(const ShapeVariant& sv, const double o[3], const double d[3], double& bestT, int n[3]) {
    bool any = false;
    for (const SBox& b : sv.boxes) {
        double t0 = -1e30, t1 = 1e30; int ax = -1;
        bool miss = false;
        for (int a = 0; a < 3 && !miss; a++) {
            if (std::fabs(d[a]) < 1e-12) { if (o[a] < b.lo[a] || o[a] > b.hi[a]) miss = true; continue; }
            double ta = (b.lo[a] - o[a]) / d[a], tb = (b.hi[a] - o[a]) / d[a]; if (ta > tb) std::swap(ta, tb);
            if (ta > t0) { t0 = ta; ax = a; }
            t1 = std::min(t1, tb);
        }
        if (miss || t0 > t1 || t0 < 0 || ax < 0 || t0 >= bestT) continue;
        bestT = t0; n[0] = n[1] = n[2] = 0; n[ax] = d[ax] > 0 ? -1 : 1; any = true;
    }
    return any;
}

// the ray against a shape's real surface (block-local); only what faces the ray (a plane: both sides). which: the triangle met
static bool rayHull(const ShapeVariant& sv, V3 o, V3 d, double& bestT, const STri*& which) {
    bool any = false;
    for (const STri& t : sv.hull) {
        double f = d.x * t.fn[0] + d.y * t.fn[1] + d.z * t.fn[2]; if (sv.closed && f >= 0) continue;
        double at; if (!rayTri(o, d, { t.p[0][0], t.p[0][1], t.p[0][2] }, { t.p[1][0], t.p[1][1], t.p[1][2] }, { t.p[2][0], t.p[2][1], t.p[2][2] }, at) || at >= bestT) continue;
        bestT = at; which = &t; any = true;
    }
    return any;
}
// is a point (block-local) inside a shape's surface? (the first piece above it faces up)
static bool insideHull(const ShapeVariant& sv, V3 p) {
    if (!sv.closed) return false;
    double best = 1e30; const STri* w = nullptr;
    for (const STri& t : sv.hull) { double at; if (std::fabs(t.fn[1]) > 1e-6f && rayTri(p, { 0, 1, 0 }, { t.p[0][0], t.p[0][1], t.p[0][2] }, { t.p[1][0], t.p[1][1], t.p[1][2] }, { t.p[2][0], t.p[2][1], t.p[2][2] }, at) && at < best) { best = at; w = &t; } }
    return w && w->fn[1] > 0;
}

bool World::raycast(V3 o, V3 d, double maxT, Hit& hit) const {
    d = normalize(d);
    int x = ifloor(o.x), y = ifloor(o.y), z = ifloor(o.z);
    int sx = d.x > 0 ? 1 : -1, sy = d.y > 0 ? 1 : -1, sz = d.z > 0 ? 1 : -1;
    auto delta = [](double v) { return std::fabs(v) > 1e-12 ? std::fabs(1.0 / v) : 1e30; };
    auto first = [](double oo, double dd, int cell) { if (std::fabs(dd) < 1e-12) return 1e30; double b = dd > 0 ? cell + 1.0 : (double)cell; return (b - oo) / dd; };
    double tdx = delta(d.x), tdy = delta(d.y), tdz = delta(d.z), tmx = first(o.x, d.x, x), tmy = first(o.y, d.y, y), tmz = first(o.z, d.z, z), t = 0;
    int nx = 0, ny = 0, nz = 0;
    // smooth ground (smooth.h): its real surface counts, not the block's box. Every cell the ray passes: the surface pieces of the
    // smooth blocks around it (a piece reaches at most half a block out of its own block); the nearest hit so far waits in `sm`
    const bool smoothOn = reg.smoothUsed; SmoothLook L(*this); auto cls = [&](int cx, int cy, int cz) { return L.cls(cx, cy, cz); };
    bool smHit = false; Hit sm{}; std::vector<SmoothTri> tris;
    for (int i = 0; i < 1024 && t <= maxT; i++) {
        if (smHit && sm.t <= t) { hit = sm; return true; }
        if (!loaded(x, y, z)) return false;
        BlockId v = get(x, y, z);
        SmoothCls here = smoothOn ? smoothClass(reg, v) : SC_FIXED;
        if (smoothOn && here != SC_FIXED) {
            bool close = here == SC_SMOOTH;
            for (int k = 0; k < 27 && !close; k++) close = cls(x + k % 3 - 1, y + (k / 3) % 3 - 1, z + k / 9 - 1) == SC_SMOOTH;
            if (close) {
                tris.clear(); std::vector<I3> buried;
                smoothOf(L, x - 1, y - 1, z - 1, x + 1, y + 1, z + 1, tris, &buried);
                for (const SmoothTri& tr : tris) {
                    double tt; if (!rayTri(o, d, tr.a, tr.b, tr.c, tt) || tt > maxT || (smHit && tt >= sm.t)) continue;
                    static const int N[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
                    sm = { tr.bx, tr.by, tr.bz, N[tr.face][0], N[tr.face][1], N[tr.face][2], tt, o.x + d.x * tt, o.y + d.y * tt, o.z + d.z * tt }; smHit = true;
                }
                if (here == SC_SMOOTH) {
                    bool solidAll = false; for (const I3& b : buried) if (b.x == x && b.y == y && b.z == z) solidAll = true;
                    if (solidAll && (!smHit || t < sm.t)) { hit = { x, y, z, nx, ny, nz, t, o.x + d.x * t, o.y + d.y * t, o.z + d.z * t }; return true; }
                }
                if (smHit && sm.t <= t) { hit = sm; return true; }
            }
            if (here == SC_SMOOTH) v = AIR;   // (an open smooth block: only its surface counts, done above)
        }
        if (v != AIR && !reg.get(v).liquid) {   // you aim through water and lava
            if (smHit && sm.t <= t) { hit = sm; return true; }
            int s = resolveShape(v, reg.get(v));
            if (s == Shapes::FULL) { hit = { x, y, z, nx, ny, nz, t, o.x + d.x * t, o.y + d.y * t, o.z + d.z * t }; return true; }
            // other shapes: only their solid parts count, so you can aim past a pole or through a window frame
            double lo[3] = { o.x - x, o.y - y, o.z - z }, dd[3] = { d.x, d.y, d.z }, bt = maxT; int n[3];
            const ShapeVariant& sv = Shapes::get().variant(s, rotOf(v));
            if (!sv.hull.empty()) {   // (its real surface: a slope is a slope)
                const STri* w = nullptr;
                if (rayHull(sv, { lo[0], lo[1], lo[2] }, d, bt, w)) {
                    float fn[3] = { w->fn[0], w->fn[1], w->fn[2] }; if (d.x * fn[0] + d.y * fn[1] + d.z * fn[2] > 0) for (float& q : fn) q = -q;
                    int f = faceOfNormal(fn); static const int D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
                    hit = { x, y, z, D[f][0], D[f][1], D[f][2], bt, o.x + d.x * bt, o.y + d.y * bt, o.z + d.z * bt, fn[0], fn[1], fn[2] }; return true;
                }
            }
            else if (rayBoxes(sv, lo, dd, bt, n)) { hit = { x, y, z, n[0], n[1], n[2], bt, o.x + d.x * bt, o.y + d.y * bt, o.z + d.z * bt }; return true; }
        }
        if (tmx < tmy && tmx < tmz) { x += sx; t = tmx; tmx += tdx; nx = -sx; ny = 0; nz = 0; }
        else if (tmy < tmz) { y += sy; t = tmy; tmy += tdy; nx = 0; ny = -sy; nz = 0; }
        else { z += sz; t = tmz; tmz += tdz; nx = 0; ny = 0; nz = -sz; }
    }
    if (smHit) { hit = sm; return true; }
    return false;
}

bool World::needBox(V3 lo, V3 hi, int maxLoads) {
    const I3 a = chunkOf(ifloor(lo.x), ifloor(lo.y), ifloor(lo.z)), b = chunkOf(ifloor(hi.x), ifloor(hi.y), ifloor(hi.z)); bool all = true;
    for (int y = a.y; y <= b.y; y++) for (int z = a.z; z <= b.z; z++) for (int x = a.x; x <= b.x; x++) { const I3 c{ x, y, z }; if (chunk(c)) continue; if (maxLoads-- > 0) loadChunk(c); else all = false; }
    return all;
}
bool World::rayFar(V3 o, V3 d, double maxT, Hit& hit, int maxLoads) {
    d = normalize(d); double t = 0; int side = -1;   // (side: the axis it came into this chunk by)
    for (int i = 0; i < 4096 && t < maxT; i++) {
        // along the chunks: past the empty ones, then a stretch that is all there
        const V3 p = o + d * (t + 1e-7); I3 c = chunkOf(ifloor(p.x), ifloor(p.y), ifloor(p.z)); const int in = side;
        auto leave = [&](I3 q, int& ax) { double best = 1e30; const double oo[3] = { o.x, o.y, o.z }, dd[3] = { d.x, d.y, d.z }; const int qq[3] = { q.x, q.y, q.z }; for (int k = 0; k < 3; k++) { if (std::fabs(dd[k]) < 1e-12) continue; const double e = ((dd[k] > 0 ? qq[k] + 1.0 : (double)qq[k]) * CS - oo[k]) / dd[k]; if (e < best) { best = e; ax = k; } } return best; };
        auto step = [&](I3& q, int ax) { int& v = ax == 0 ? q.x : ax == 1 ? q.y : q.z; v += (ax == 0 ? d.x : ax == 1 ? d.y : d.z) > 0 ? 1 : -1; };
        int ax = 0; if (!chunk(c) && farAir && farAir(c)) { t = std::max(t + 1e-6, leave(c, ax)); side = ax; continue; }
        double end = t; int out = ax; bool full = false; for (int k = 0; k < 4096 && end < maxT; k++) { if (!chunk(c)) { if (farAir && farAir(c)) break; if (maxLoads-- <= 0) { full = true; break; } loadChunk(c); } end = std::max(end + 1e-6, leave(c, ax)); out = ax; step(c, ax); if (k >= 3 && !chunk(c)) break; }   // (a few at a time: what is behind the first wall needn't be read)
        if (end > t) { const double from = t > 0 ? t + 1e-7 : 0; Hit h; if (raycast(o + d * from, d, std::min(end, maxT) - from, h)) { h.t += from; if (!h.nx && !h.ny && !h.nz && t > 0 && in >= 0) { h.nx = in == 0 ? (d.x > 0 ? -1 : 1) : 0; h.ny = in == 1 ? (d.y > 0 ? -1 : 1) : 0; h.nz = in == 2 ? (d.z > 0 ? -1 : 1) : 0; } hit = h; return true; } }
        if (full) return false; t = end; side = out;
    }
    return false;
}

double World::sightBlocked(V3 o, V3 d, double maxT, const V3* ignore) const {
    double best = maxT;
    for (const Box3& b : sightBlockers) {
        if (ignore && ignore->x >= b.lo.x && ignore->x <= b.hi.x && ignore->y >= b.lo.y && ignore->y <= b.hi.y && ignore->z >= b.lo.z && ignore->z <= b.hi.z) continue;
        double t0 = 0, t1 = best; bool hit = true;
        const double oo[3] = { o.x, o.y, o.z }, dd[3] = { d.x, d.y, d.z }, lo[3] = { b.lo.x, b.lo.y, b.lo.z }, hi[3] = { b.hi.x, b.hi.y, b.hi.z };
        for (int k = 0; k < 3 && hit; k++) {
            if (std::fabs(dd[k]) < 1e-12) { if (oo[k] < lo[k] || oo[k] > hi[k]) hit = false; continue; }
            double a = (lo[k] - oo[k]) / dd[k], c = (hi[k] - oo[k]) / dd[k]; if (a > c) std::swap(a, c);
            t0 = std::max(t0, a); t1 = std::min(t1, c); if (t0 > t1) hit = false;
        }
        if (hit && t0 < best) best = t0;
    }
    return best;
}
void World::smoothNear(const double lo[3], const double hi[3], SmoothNear& out) const {
    out.any = false; out.tris.clear(); out.buried.clear();
    if (!reg.smoothUsed) return;
    SmoothLook L(*this); auto cls = [&](int x, int y, int z) { return L.cls(x, y, z); };
    int x0 = ifloor(lo[0]) - 1, y0 = ifloor(lo[1]) - 1, z0 = ifloor(lo[2]) - 1, x1 = ifloor(hi[0]) + 1, y1 = ifloor(hi[1]) + 1, z1 = ifloor(hi[2]) + 1;
    for (int y = y0; y <= y1 && !out.any; y++) for (int z = z0; z <= z1 && !out.any; z++) for (int x = x0; x <= x1 && !out.any; x++) out.any = cls(x, y, z) == SC_SMOOTH;
    if (out.any) smoothOf(L, x0, y0, z0, x1, y1, z1, out.tris, &out.buried);
}
bool World::boxFree(V3 f, double h, double H) const { return boxFreeWith(f, h, H, nullptr); }
bool World::groundBelow(V3 f, double h, double down) const {
    if (!boxFree(f - V3{ 0, down, 0 }, h, down - 0.02)) return true;
    Hit hit; return raycast(f + V3{ 0, 0.5, 0 }, { 0, -1, 0 }, down + 0.5, hit);   // (a box wholly under smooth ground's surface touches nothing: a ray finds it)
}
bool World::boxFreeWith(V3 f, double h, double H, const SmoothNear* sn, bool objects) const {
    const double e = 1e-5;
    double lo[3] = { f.x - h + e, f.y + e, f.z - h + e }, hi[3] = { f.x + h - e, f.y + H - e, f.z + h - e };
    if (objects) for (const Box3& b : objectSolids)
        if (lo[0] < b.hi.x && hi[0] > b.lo.x && lo[1] < b.hi.y && hi[1] > b.lo.y && lo[2] < b.hi.z && hi[2] > b.lo.z) return false;
    for (int y = ifloor(lo[1]); y <= ifloor(hi[1]); y++)
        for (int z = ifloor(lo[2]); z <= ifloor(hi[2]); z++)
            for (int x = ifloor(lo[0]); x <= ifloor(hi[0]); x++) {
                const Chunk* c = chunk(chunkOf(x, y, z));
                if (!c) return false;   // not loaded yet: solid, so you never fall through
                BlockId v = c->get(floorMod(x, CS), floorMod(y, CS), floorMod(z, CS));
                if (v == AIR) continue;
                const BlockDef& d = reg.get(v); if (!d.solid) continue;
                if (d.smooth && smoothClass(reg, v) == SC_SMOOTH) continue;   // (smooth ground: its surface, below)
                int s = resolveShape(v, d);
                if (s == Shapes::FULL) return false;
                const ShapeVariant& sv = Shapes::get().variant(s, rotOf(v));
                if (!sv.hull.empty()) {   // (its real surface: the box may not cut it, nor be all inside)
                    const double l[3] = { lo[0] - x, lo[1] - y, lo[2] - z }, g[3] = { hi[0] - x, hi[1] - y, hi[2] - z };
                    for (const STri& t : sv.hull) if (triTouchesBox({ t.p[0][0], t.p[0][1], t.p[0][2] }, { t.p[1][0], t.p[1][1], t.p[1][2] }, { t.p[2][0], t.p[2][1], t.p[2][2] }, l, g)) return false;
                    V3 mid{ (l[0] + g[0]) / 2, (l[1] + g[1]) / 2, (l[2] + g[2]) / 2 };
                    if (mid.x > 0 && mid.x < 1 && mid.y > 0 && mid.y < 1 && mid.z > 0 && mid.z < 1 && insideHull(sv, mid)) return false;
                    continue;
                }
                for (const SBox& b : sv.boxes)
                    if (lo[0] < x + b.hi[0] && hi[0] > x + b.lo[0] && lo[1] < y + b.hi[1] && hi[1] > y + b.lo[1] && lo[2] < z + b.hi[2] && hi[2] > z + b.lo[2]) return false;
            }
    if (reg.smoothUsed) {   // smooth ground: the box may not cut its surface (it can't get under it without cutting it); smooth blocks with no open side are solid through
        SmoothNear own; if (!sn) { smoothNear(lo, hi, own); sn = &own; }
        if (sn->any) {
            for (const I3& b : sn->buried)
                if (lo[0] < b.x + 1 && hi[0] > b.x && lo[1] < b.y + 1 && hi[1] > b.y && lo[2] < b.z + 1 && hi[2] > b.z) return false;
            for (const SmoothTri& t : sn->tris) if (triTouchesBox(t.a, t.b, t.c, lo, hi)) return false;
        }
    }
    return true;
}

bool World::shapeSteep(V3 p, double h, V3& n) const {
    const double e = 1e-5, lo[3] = { p.x - h + e, p.y - 0.03, p.z - h + e }, hi[3] = { p.x + h - e, p.y + 0.02, p.z + h - e };
    for (const Box3& b : objectSolids) if (lo[0] < b.hi.x && hi[0] > b.lo.x && lo[1] < b.hi.y && hi[1] > b.lo.y && lo[2] < b.hi.z && hi[2] > b.lo.z) return false;
    double bestY = -2;
    for (int y = ifloor(lo[1]); y <= ifloor(hi[1]); y++) for (int z = ifloor(lo[2]); z <= ifloor(hi[2]); z++) for (int x = ifloor(lo[0]); x <= ifloor(hi[0]); x++) {
        BlockId v = get(x, y, z); if (v == AIR) { if (!loaded(x, y, z)) return false; continue; }
        const BlockDef& d = reg.get(v); if (!d.solid || (d.smooth && smoothClass(reg, v) == SC_SMOOTH)) continue;
        int s = resolveShape(v, d); if (s == Shapes::FULL) return false;
        const ShapeVariant& sv = Shapes::get().variant(s, rotOf(v));
        const double l[3] = { lo[0] - x, lo[1] - y, lo[2] - z }, g[3] = { hi[0] - x, hi[1] - y, hi[2] - z };
        if (sv.hull.empty()) { for (const SBox& b : sv.boxes) if (l[0] < b.hi[0] && g[0] > b.lo[0] && l[1] < b.hi[1] && g[1] > b.lo[1] && l[2] < b.hi[2] && g[2] > b.lo[2]) return false; continue; }
        for (const STri& t : sv.hull) if (t.fn[1] > bestY && triTouchesBox({ t.p[0][0], t.p[0][1], t.p[0][2] }, { t.p[1][0], t.p[1][1], t.p[1][2] }, { t.p[2][0], t.p[2][1], t.p[2][2] }, l, g)) { bestY = t.fn[1]; n = { t.fn[0], t.fn[1], t.fn[2] }; }
    }
    return bestY > 0.02 && bestY < 0.42;   // (a steep ramp - two up, one along - is 0.45: still walked up)
}

V3 World::moveBox(V3 feet, V3& vel, double h, double H, double dt, bool& onGround, double stepUp, double steepY) const {
    bool wasOnGround = onGround; onGround = false;
    V3 start = feet;
    V3 total = vel * dt;
    SmoothNear sn;   // smooth ground around the whole move, gathered once
    if (reg.smoothUsed) {
        double reachUp = std::max(stepUp, 0.0) + 0.05;
        double lo[3] = { std::min(feet.x, feet.x + total.x) - h, std::min(feet.y, feet.y + total.y) - reachUp - 0.05, std::min(feet.z, feet.z + total.z) - h };
        double hi[3] = { std::max(feet.x, feet.x + total.x) + h, std::max(feet.y, feet.y + total.y) + H + reachUp, std::max(feet.z, feet.z + total.z) + h };
        smoothNear(lo, hi, sn);
    }
    auto fits = [&](V3 p, double hw, double hh) { return boxFreeWith(p, hw, hh, &sn); };
    // what holds the box up at p: 0 nothing, 1 only smooth ground steeper than steepY (n = its slope), 2 something you can stand on
    SmoothNear none;
    auto support = [&](V3 p, V3& n) -> int {
        V3 dn = p; dn.y -= 0.03;
        if (!boxFreeWith(dn, h, H, &none)) return shapeSteep(p, h, n) ? 1 : 2;   // blocks, objects and shapes are floor - but not a shape's side steeper than a steep ramp (a spike, the side of a ball)
        if (!sn.any) return 0;
        const double e = 1e-5;
        double lo[3] = { p.x - h + e, p.y - 0.03, p.z - h + e }, hi[3] = { p.x + h - e, p.y + 0.02, p.z + h - e };
        for (const I3& b : sn.buried)
            if (lo[0] < b.x + 1 && hi[0] > b.x && lo[1] < b.y + 1 && hi[1] > b.y && lo[2] < b.z + 1 && hi[2] > b.z) return 2;
        int got = 0; double bestY = -2;
        for (const SmoothTri& t : sn.tris) {
            if (!triTouchesBox(t.a, t.b, t.c, lo, hi)) continue;
            V3 nn = cross(t.b - t.a, t.c - t.a); double l = length(nn); if (l < 1e-12) continue;
            nn = nn * (1.0 / l); if (nn.y < 0) nn = nn * -1.0;
            if (nn.y > bestY) { bestY = nn.y; n = nn; }
            got = 1;
        }
        if (!got) return 0;
        return bestY >= steepY ? 2 : 1;
    };
    auto steepAt = [&](V3 p) { V3 n; return steepY > 0 && support(p, n) == 1; };
    int steps = std::max(1, (int)std::ceil(std::max(std::fabs(total.x), std::max(std::fabs(total.y), std::fabs(total.z))) / 0.25));
    V3 step = total * (1.0 / steps);
    for (int s = 0; s < steps; s++) {
        for (int axis : { 1, 0, 2 }) {   // y first (landing), then x, then z
            double d = axis == 0 ? step.x : axis == 1 ? step.y : step.z;
            if (d == 0) continue;
            V3 np = feet; (axis == 0 ? np.x : axis == 1 ? np.y : np.z) += d;
            if (fits(np, h, H)) { feet = np; continue; }
            if (axis != 1 && stepUp > 0 && (wasOnGround || onGround)) {
                // walking into something low (a half block, a stair step, a ramp): climb onto it, as low as it fits
                V3 up = np; up.y += stepUp; V3 raised = feet; raised.y += stepUp;
                if (fits(raised, h, H) && fits(up, h, H)) {
                    double lo = 0, hi = stepUp;
                    for (int k = 0; k < 12; k++) { double m = (lo + hi) * 0.5; V3 t = np; t.y += m; if (fits(t, h, H)) hi = m; else lo = m; }
                    V3 top = np; top.y += hi;
                    if (!steepAt(top)) { feet = top; onGround = true; continue; }   // (not up a smooth cliff: you'd slide back down it)
                }
            }
            // blocked: move as far as possible (binary search), then stop on that axis
            double lo = 0, hi = std::fabs(d); V3 best = feet;
            for (int k = 0; k < 12; k++) { double m = (lo + hi) * 0.5; V3 t = feet; (axis == 0 ? t.x : axis == 1 ? t.y : t.z) += d > 0 ? m : -m; if (fits(t, h, H)) { lo = m; best = t; } else hi = m; }
            feet = best;
            if (axis == 1) {
                V3 n;
                if (d < 0 && steepY > 0 && support(feet, n) == 1) {   // on ground too steep to stand on: slide down it (what pushed into the slope goes along it)
                    double vn = vel.x * n.x + vel.y * n.y + vel.z * n.z;
                    if (vn < 0) vel = vel - n * vn;
                    double sn2 = step.x * n.x + step.y * n.y + step.z * n.z;
                    if (sn2 < 0) { step.x -= n.x * sn2; step.z -= n.z * sn2; }
                    step.y = 0;
                } else { if (d < 0) onGround = true; vel.y = 0; step.y = 0; }
            }
            else if (axis == 0) { vel.x = 0; step.x = 0; } else { vel.z = 0; step.z = 0; }
        }
    }
    if (!onGround) { V3 below = feet; below.y -= 0.02; onGround = !fits(below, h, H); }
    if (!onGround && wasOnGround && stepUp > 0 && vel.y <= 0) {   // walking down a slope or a step no higher than it climbs: stays on the ground (no hopping)
        V3 down = feet; down.y -= stepUp;
        if (!fits(down, h, H)) {
            double lo = 0, hi = stepUp;
            for (int k = 0; k < 12; k++) { double m = (lo + hi) * 0.5; V3 t = feet; t.y -= m; if (fits(t, h, H)) lo = m; else hi = m; }
            V3 snapped = feet; snapped.y -= lo;
            if (!steepAt(snapped)) { feet = snapped; onGround = true; vel.y = 0; }   // (over the edge of a smooth cliff: you go off it, not glued down it)
        }
    }
    if (onGround && steepAt(feet)) {   // only a too-steep smooth slope under you: that's not floor...
        double mx = feet.x - start.x, my = feet.y - start.y, mz = feet.z - start.z;
        onGround = mx * mx + my * my + mz * mz < 1e-8 && vel.y <= 0;   // ...unless you're wedged (a narrow V between two): then you stand, and can jump out
    }
    return feet;
}

} // namespace mc
