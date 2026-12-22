#include "storage.h"
#include <algorithm>
#include "../core/vfs.h"
#include "shapes.h"
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace mc {

RegionStore::RegionStore(std::string d) : dir(std::move(d)) {
    std::error_code ec; std::filesystem::create_directories(dir, ec);
}

std::string RegionStore::path(I3 r) const {
    char b[96]; snprintf(b, sizeof b, "/r.%d.%d.%d.mcr", r.x, r.y, r.z); return dir + b;
}

static void put16(std::vector<uint8_t>& v, uint32_t x) { v.push_back((uint8_t)(x & 255)); v.push_back((uint8_t)(x >> 8)); }
static void put32(std::vector<uint8_t>& v, uint32_t x) { put16(v, x & 0xFFFF); put16(v, x >> 16); }
static uint32_t get32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

// runs of (block value: 4 bytes, count: 2 bytes)
std::vector<uint8_t> RegionStore::encode(const Chunk& c) {
    std::vector<uint8_t> out; out.reserve(64);
    int i = 0;
    while (i < CS3) {
        int j = i; while (j < CS3 && c.b[j] == c.b[i] && j - i < 65535) j++;
        put32(out, c.b[i]); put16(out, (uint32_t)(j - i)); i = j;
    }
    if (!c.extra.empty()) {   // then per-block extras: 'X', how many, (block index, value) each
        out.push_back('X'); put16(out, (uint32_t)c.extra.size());
        for (const auto& e : c.extra) { put16(out, e.first); put16(out, e.second); }
    }
    return out;
}
bool RegionStore::decode(const std::vector<uint8_t>& d, Chunk& out, int version) {
    size_t p = 0; int i = 0; const size_t run = version >= 2 ? 6 : 4;
    while (i < CS3 && p + run <= d.size()) {
        BlockId id; int n;
        if (version >= 2) { id = get32(&d[p]); n = d[p + 4] | (d[p + 5] << 8); }
        else {   // version 1 (milestones 1-2): 16-bit ids, top 4 bits = which way a plane faced
            uint32_t v = d[p] | (d[p + 1] << 8); n = d[p + 2] | (d[p + 3] << 8);
            id = (v & 0x0FFF) ? makeBlock(v & 0x0FFF, 0, Shapes::legacyPlaneRot((int)(v >> 12))) : AIR;
        }
        p += run;
        if (i + n > CS3) return false;
        for (int k = 0; k < n; k++) out.b[i++] = id;
    }
    if (i != CS3) return false;
    out.extra.clear();
    if (version >= 2 && p + 3 <= d.size() && d[p] == 'X') {
        int n = d[p + 1] | (d[p + 2] << 8); p += 3;
        for (int k = 0; k < n && p + 4 <= d.size(); k++, p += 4) { uint16_t at = (uint16_t)(d[p] | (d[p + 1] << 8)), v = (uint16_t)(d[p + 2] | (d[p + 3] << 8)); if (at < CS3 && v) out.extra[at] = v; }
    }
    out.recount(); return true;
}

RegionStore::Region& RegionStore::region(I3 rp) {
    auto it = regions.find(rp);
    if (it == regions.end()) {
        // keep at most 256 regions in memory: write out the least recently used one (64 were fewer than the view distance touches: the same files were read over and over)
        if (regions.size() >= 256) {
            auto victim = regions.begin();
            for (auto i2 = regions.begin(); i2 != regions.end(); ++i2) if (i2->second.lastUse < victim->second.lastUse) victim = i2;
            if (victim->second.dirty) writeRegion(victim->first, victim->second);
            regions.erase(victim);
        }
        Region r; r.blobs.resize(RS * RS * RS);
        VIn f(savedIn(rp) ? path(rp) : std::string(), std::ios::binary);   // (no file: not asked for)
        if (f) {
            reads++;
            std::vector<uint8_t> all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            if (all.size() >= 8 + RS * RS * RS * 4 && all[0] == 'M' && all[1] == 'C' && all[2] == 'R' && all[3] == 'G') {
                uint32_t version = get32(&all[4]);
                size_t off = 8 + RS * RS * RS * 4;
                for (int k = 0; k < RS * RS * RS; k++) {
                    uint32_t len = get32(&all[8 + k * 4]);
                    if (off + len > all.size()) break;
                    r.blobs[k].assign(all.begin() + off, all.begin() + off + len); off += len;
                    if (version < 2 && !r.blobs[k].empty()) {   // old save: convert now, it is written back in the new format
                        Chunk c; if (decode(r.blobs[k], c, (int)version)) { r.blobs[k] = encode(c); r.dirty = true; } else r.blobs[k].clear();
                    }
                }
            }
        }
        it = regions.emplace(rp, std::move(r)).first;
    }
    it->second.lastUse = ++useCounter;
    return it->second;
}

void RegionStore::writeRegion(I3 rp, const Region& r) {
    if (vfsInPak(path(rp))) return;   // (a built game: its worlds are read-only)
    std::vector<uint8_t> out = { 'M', 'C', 'R', 'G' }; put32(out, FORMAT);
    for (auto& b : r.blobs) put32(out, (uint32_t)b.size());
    for (auto& b : r.blobs) out.insert(out.end(), b.begin(), b.end());
    std::string p = path(rp), tmp = p + ".tmp";
    { std::ofstream f(tmp, std::ios::binary | std::ios::trunc); f.write((const char*)out.data(), (std::streamsize)out.size()); }
    std::error_code ec; std::filesystem::rename(tmp, p, ec);   // replace in one step so a crash never leaves half a file
    if (ec) { std::filesystem::remove(p, ec); std::filesystem::rename(tmp, p, ec); }
}

static int slot(I3 c) { int x = floorMod(c.x, RegionStore::RS), y = floorMod(c.y, RegionStore::RS), z = floorMod(c.z, RegionStore::RS); return (y * RegionStore::RS + z) * RegionStore::RS + x; }
static I3 regionOf(I3 c) { return { floorDiv(c.x, RegionStore::RS), floorDiv(c.y, RegionStore::RS), floorDiv(c.z, RegionStore::RS) }; }

bool RegionStore::load(I3 cpos, Chunk& out) {
    if (!has(cpos)) return false;
    Region& r = region(regionOf(cpos));
    const auto& blob = r.blobs[slot(cpos)];
    if (blob.empty()) return false;
    return decode(blob, out);
}
bool RegionStore::has(I3 cpos) { const Saved* s = savedIn(regionOf(cpos)); return s && s->test((size_t)slot(cpos)); }
const RegionStore::Saved* RegionStore::savedIn(I3 rp) {
    if (!listed) {   // every region file's list of sizes, once
        listed = true;
        std::vector<std::string> names; for (const VfsEntry& e : vfsList(dir)) if (!e.dir) names.push_back(e.name);
        std::error_code ec; for (const auto& e : std::filesystem::directory_iterator(dir, ec)) names.push_back(e.path().filename().string());   // (a folder with accents in its name: found under either spelling, as files are read)
        for (const std::string& name : names) {   // r.X.Y.Z.mcr
            int x, y, z; char tail[8] = {};
            if (sscanf(name.c_str(), "r.%d.%d.%d.%7s", &x, &y, &z, tail) != 4 || std::string(tail) != "mcr") continue;
            std::vector<char> h(8 + RS * RS * RS * 4); const std::string p = path({ x, y, z });
            if (saved.count({ x, y, z })) continue;
            if (vfsInPak(p)) { VIn f(p, std::ios::binary); if (!f.read(h.data(), (std::streamsize)h.size())) continue; }
            else {   // (the same two spellings vfsRead tries; only the sizes at the start)
                std::ifstream f(p, std::ios::binary); if (!f) { try { f.clear(); f.open(std::filesystem::u8path(p), std::ios::binary); } catch (...) {} }
                if (!f.read(h.data(), (std::streamsize)h.size())) continue;
            }
            if (h[0] != 'M' || h[1] != 'C' || h[2] != 'R' || h[3] != 'G') continue;
            Saved& s = saved[{ x, y, z }]; for (int i = 0; i < RS * RS * RS; i++) if (get32((const uint8_t*)&h[8 + i * 4]) > 0) s.set((size_t)i);
        }
    }
    auto it = saved.find(rp); return it == saved.end() ? nullptr : &it->second;
}
void RegionStore::save(const Chunk& c) {
    savedIn(regionOf(c.pos)); Region& r = region(regionOf(c.pos));
    r.blobs[slot(c.pos)] = encode(c); r.dirty = true; saved[regionOf(c.pos)].set((size_t)slot(c.pos));
}
std::vector<I3> RegionStore::savedChunks() {
    std::vector<I3> rs;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {   // r.X.Y.Z.mcr
        std::string n = e.path().filename().string(); int x, y, z; char tail[8] = {};
        if (sscanf(n.c_str(), "r.%d.%d.%d.%7s", &x, &y, &z, tail) == 4 && std::string(tail) == "mcr") rs.push_back({ x, y, z });
    }
    for (auto& kv : regions) if (std::find(rs.begin(), rs.end(), kv.first) == rs.end()) rs.push_back(kv.first);
    std::vector<I3> out;
    auto add = [&](I3 rp, int i) { int x = i % RS, z = (i / RS) % RS, y = i / (RS * RS); out.push_back({ rp.x * RS + x, rp.y * RS + y, rp.z * RS + z }); };   // (slot: (y * RS + z) * RS + x)
    for (I3 rp : rs) {
        auto it = regions.find(rp);
        if (it != regions.end()) { for (int i = 0; i < RS * RS * RS; i++) if (!it->second.blobs[i].empty()) add(rp, i); continue; }   // (in memory: as it is now)
        VIn f(path(rp), std::ios::binary); std::vector<char> h(8 + RS * RS * RS * 4);   // (on disk: only the header's sizes, not the chunks, and not kept)
        if (!f.read(h.data(), (std::streamsize)h.size()) || h[0] != 'M' || h[1] != 'C' || h[2] != 'R' || h[3] != 'G') continue;
        for (int i = 0; i < RS * RS * RS; i++) if (get32((const uint8_t*)&h[8 + i * 4]) > 0) add(rp, i);
    }
    return out;
}
void RegionStore::flush() {
    for (auto& kv : regions) if (kv.second.dirty) { writeRegion(kv.first, kv.second); kv.second.dirty = false; }
}

} // namespace mc
