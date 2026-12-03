#include "pak.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace mc {

// ---- compression: tokens of (literals, a copy from up to 64 KB back), lengths past 15 carried in extra bytes
std::string lzCompress(const std::string& in) {
    const size_t n = in.size(); const uint8_t* s = (const uint8_t*)in.data(); std::string out; out.reserve(n / 2 + 16);
    const int HB = 16; std::vector<int64_t> head((size_t)1 << HB, -1);
    auto hash = [&](size_t i) { uint32_t v; std::memcpy(&v, s + i, 4); return (v * 2654435761u) >> (32 - HB); };
    auto putLen = [&](size_t L) { while (L >= 255) { out.push_back((char)255); L -= 255; } out.push_back((char)L); };
    size_t lit = 0, i = 0;
    auto emit = [&](size_t litEnd, size_t mlen, size_t dist) {
        size_t ln = litEnd - lit; uint8_t tok = (uint8_t)((std::min<size_t>(ln, 15) << 4) | (mlen ? std::min<size_t>(mlen - 4, 15) : 0));
        out.push_back((char)tok); if (ln >= 15) putLen(ln - 15);
        out.append((const char*)s + lit, ln);
        if (mlen) { out.push_back((char)(dist & 255)); out.push_back((char)(dist >> 8)); if (mlen - 4 >= 15) putLen(mlen - 4 - 15); }
    };
    while (n >= 12 && i + 12 <= n) {   // (the last bytes are always literals)
        uint32_t h = hash(i); int64_t c = head[h]; head[h] = (int64_t)i;
        if (c >= 0 && i - (size_t)c <= 65535 && std::memcmp(s + c, s + i, 4) == 0) {
            size_t m = 4; while (i + m + 5 < n && s[c + m] == s[i + m]) m++;
            emit(i, m, i - (size_t)c);
            for (size_t k = i + 1; k < i + m && k + 4 <= n; k += 2) head[hash(k)] = (int64_t)k;
            i += m; lit = i;
        } else i++;
    }
    if (lit < n || out.empty()) emit(n, 0, 0);
    return out;
}
bool lzDecompress(const char* in, size_t n, size_t outSize, std::string& out) {
    out.clear(); out.reserve(outSize); const uint8_t* s = (const uint8_t*)in; size_t i = 0;
    auto getLen = [&](size_t& L) { uint8_t b; do { if (i >= n) return false; b = s[i++]; L += b; } while (b == 255); return true; };
    while (i < n) {
        uint8_t tok = s[i++]; size_t ln = tok >> 4; if (ln == 15 && !getLen(ln)) return false;
        if (i + ln > n || out.size() + ln > outSize) return false; out.append((const char*)s + i, ln); i += ln;
        if (i >= n) break;   // (the last token: literals only)
        if (i + 2 > n) return false; size_t dist = s[i] | (size_t)s[i + 1] << 8; i += 2;
        size_t m = (tok & 15); if (m == 15 && !getLen(m)) return false; m += 4;
        if (dist == 0 || dist > out.size() || out.size() + m > outSize) return false;
        size_t from = out.size() - dist; for (size_t k = 0; k < m; k++) out.push_back(out[from + k]);   // (may overlap itself: byte by byte)
    }
    return out.size() == outSize;
}

uint32_t crc32Of(const std::string& d) {
    static uint32_t t[256]; static bool made = false;
    if (!made) { for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; } made = true; }
    uint32_t c = 0xFFFFFFFFu; for (unsigned char b : d) c = t[(c ^ b) & 255] ^ (c >> 8); return c ^ 0xFFFFFFFFu;
}
std::string pakKey(const std::string& name) {
    std::string k; k.reserve(name.size());
    for (char c : name) { char x = c == '\\' ? '/' : c; if (x == '/' && !k.empty() && k.back() == '/') continue; k.push_back(x >= 'A' && x <= 'Z' ? (char)(x - 'A' + 'a') : x); }
    while (!k.empty() && k.back() == '/') k.pop_back();
    return k;
}

// ---- scrambling: each byte mixed with a stream that depends on where it is in the file (so any part can be read on its own)
static void scrambleAt(char* p, size_t n, uint64_t at) {
    for (size_t i = 0; i < n; i++) {
        uint64_t x = (at + i) / 8 * 0x9E3779B97F4A7C15ull + 0x5851F42D4C957F2Dull; x ^= x >> 29; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 32;
        p[i] ^= (char)(x >> (((at + i) & 7) * 8));
    }
}
static void put32(std::string& o, uint32_t v) { for (int i = 0; i < 4; i++) o.push_back((char)(v >> (i * 8))); }
static void put64(std::string& o, uint64_t v) { for (int i = 0; i < 8; i++) o.push_back((char)(v >> (i * 8))); }
static uint32_t get32(const char* p) { uint32_t v = 0; for (int i = 0; i < 4; i++) v |= (uint32_t)(uint8_t)p[i] << (i * 8); return v; }
static uint64_t get64(const char* p) { uint64_t v = 0; for (int i = 0; i < 8; i++) v |= (uint64_t)(uint8_t)p[i] << (i * 8); return v; }
static const char MAGIC[8] = { 'P', 'R', 'I', 'M', 'P', 'A', 'K', '1' }, TAIL[8] = { 'P', 'R', 'I', 'M', 'P', 'A', 'K', 'E' };
static const size_t HEAD = 8 + 4 + 4 + 8;   // magic, flags, count, where the list is

void PakWriter::add(const std::string& name, const std::string& data, bool compress) {
    F f; f.name = name; for (char& c : f.name) if (c == '\\') c = '/';
    f.size = (uint32_t)data.size(); f.crc = crc32Of(data);
    if (compress && data.size() > 64) { std::string z = lzCompress(data); if (z.size() + data.size() / 16 < data.size()) { f.data = std::move(z); f.method = 1; } }   // (worth it: at least ~6% smaller)
    if (!f.method) f.data = data;
    std::string k = pakKey(f.name);
    for (F& o : files) if (pakKey(o.name) == k) { o = std::move(f); return; }   // (the same file again: the newer one)
    files.push_back(std::move(f));
}
std::string PakWriter::bytes(bool scramble) const {
    std::string o(MAGIC, 8); put32(o, scramble ? 1u : 0u); put32(o, (uint32_t)files.size()); put64(o, 0);
    std::string toc;
    for (const F& f : files) {
        uint64_t off = o.size(); std::string d = f.data; if (scramble) scrambleAt(&d[0], d.size(), off); o += d;
        uint16_t nl = (uint16_t)std::min<size_t>(f.name.size(), 65535); toc.push_back((char)(nl & 255)); toc.push_back((char)(nl >> 8)); toc.append(f.name, 0, nl);
        put64(toc, off); put32(toc, f.size); put32(toc, (uint32_t)f.data.size()); toc.push_back((char)f.method); put32(toc, f.crc);
    }
    uint64_t tocAt = o.size(); if (scramble && !toc.empty()) scrambleAt(&toc[0], toc.size(), tocAt); o += toc;
    for (int i = 0; i < 8; i++) o[16 + i] = (char)(tocAt >> (i * 8));
    put64(o, 0); o.append(TAIL, 8);   // (the tail: where the pak starts in its file - 0 here; glued onto an .exe it says where)
    return o;
}
bool PakWriter::write(const std::string& path, bool scramble, std::string& err) const {
    std::string b = bytes(scramble);
    std::ofstream f(fs::u8path(path), std::ios::binary | std::ios::trunc); if (!f) { err = "Could not write " + path; return false; }
    f.write(b.data(), (std::streamsize)b.size()); if (!f) { err = "Could not write all of " + path + " (is the disk full?)"; return false; }
    return true;
}

bool PakReader::readRaw(uint64_t off, size_t n, std::string& out) const {
    out.resize(n); if (!n) return true;
    if (inMem) { if (base + off + n > mem.size()) return false; std::memcpy(&out[0], mem.data() + base + off, n); return true; }
    std::lock_guard<std::mutex> lk(mx);
    if (!fh || !*fh) { fh = std::make_unique<std::ifstream>(fs::u8path(path), std::ios::binary); if (!*fh) return false; }
    fh->clear(); fh->seekg((std::streamoff)(base + off)); return (bool)fh->read(&out[0], (std::streamsize)n);
}
bool PakReader::parse(const std::string& toc, uint32_t count, std::string& err) {
    list.clear(); byName.clear(); size_t p = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (p + 2 > toc.size()) { err = "The pak's file list is cut short"; return false; }
        size_t nl = (uint8_t)toc[p] | (size_t)(uint8_t)toc[p + 1] << 8; p += 2;
        if (p + nl + 21 > toc.size()) { err = "The pak's file list is cut short"; return false; }
        PakEntry e; e.name = toc.substr(p, nl); p += nl;
        e.off = get64(&toc[p]); e.size = get32(&toc[p + 8]); e.stored = get32(&toc[p + 12]); e.method = (uint8_t)toc[p + 16]; e.crc = get32(&toc[p + 17]); p += 21;
        byName[pakKey(e.name)] = list.size(); list.push_back(std::move(e));
    }
    return true;
}
bool PakReader::open(const std::string& file, std::string& err) {
    path = file; inMem = false; base = 0; fh.reset();
    std::ifstream f(fs::u8path(file), std::ios::binary | std::ios::ate); if (!f) { err = "Could not open " + file; return false; }
    uint64_t total = (uint64_t)f.tellg(); if (total < HEAD + 16) { err = "Not a game data file: " + file; return false; }
    char tail[16]; f.seekg((std::streamoff)(total - 16)); f.read(tail, 16);
    if (std::memcmp(tail + 8, TAIL, 8) == 0) base = get64(tail);
    char h[HEAD]; f.seekg((std::streamoff)base); if (!f.read(h, HEAD) || std::memcmp(h, MAGIC, 8) != 0) { err = "Not a game data file: " + file; return false; }
    scrambled = get32(h + 8) & 1; uint32_t count = get32(h + 12); uint64_t tocAt = get64(h + 16);
    if (base + tocAt > total - 16) { err = "The game data file is damaged: " + file; return false; }
    std::string toc((size_t)(total - 16 - base - tocAt), '\0'); f.seekg((std::streamoff)(base + tocAt)); if (!toc.empty() && !f.read(&toc[0], (std::streamsize)toc.size())) { err = "Could not read " + file; return false; }
    if (scrambled && !toc.empty()) scrambleAt(&toc[0], toc.size(), tocAt);
    return parse(toc, count, err);
}
bool PakReader::openMemory(std::string bytes, std::string& err) {
    mem = std::move(bytes); inMem = true; base = 0;
    if (mem.size() < HEAD + 16) { err = "too small"; return false; }
    if (std::memcmp(mem.data() + mem.size() - 8, TAIL, 8) == 0) base = get64(mem.data() + mem.size() - 16);
    if (std::memcmp(mem.data() + base, MAGIC, 8) != 0) { err = "not a pak"; return false; }
    scrambled = get32(mem.data() + base + 8) & 1; uint32_t count = get32(mem.data() + base + 12); uint64_t tocAt = get64(mem.data() + base + 16);
    std::string toc = mem.substr((size_t)(base + tocAt), (size_t)(mem.size() - 16 - base - tocAt)); if (scrambled && !toc.empty()) scrambleAt(&toc[0], toc.size(), tocAt);
    return parse(toc, count, err);
}
const PakEntry* PakReader::find(const std::string& name) const { auto it = byName.find(pakKey(name)); return it == byName.end() ? nullptr : &list[it->second]; }
bool PakReader::read(const std::string& name, std::string& out) const {
    const PakEntry* e = find(name); if (!e) return false;
    std::string raw; if (!readRaw(e->off, e->stored, raw)) return false;
    if (scrambled && !raw.empty()) scrambleAt(&raw[0], raw.size(), e->off);
    if (e->method == 1) { if (!lzDecompress(raw.data(), raw.size(), e->size, out)) return false; } else out = std::move(raw);
    return out.size() == e->size && crc32Of(out) == e->crc;
}

} // namespace mc
