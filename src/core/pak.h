// pak.h : a built game's data in one file (or glued onto the end of the game's .exe): a header, the files (each compressed if that
// makes it smaller), then the list of them. Optionally scrambled, so the files can't just be opened with a zip program
// (not real protection - only against casual copying). Plain C++ (tested on Linux).
#pragma once
#include <cstdint>
#include <memory>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace mc {

// a small, fast LZ compressor (LZ4-like): what textures and sounds already compress gains nothing; text, worlds and models shrink a lot
std::string lzCompress(const std::string& in);
bool lzDecompress(const char* in, size_t n, size_t outSize, std::string& out);

struct PakEntry { std::string name; uint64_t off = 0; uint32_t size = 0, stored = 0; uint8_t method = 0; uint32_t crc = 0; };   // method 0 stored, 1 compressed

class PakWriter {
public:
    void add(const std::string& name, const std::string& data, bool compress = true);   // name: "project/worlds/Area 1/world.txt" ('/' between folders)
    std::string bytes(bool scramble) const;                                             // the whole .pak
    bool write(const std::string& path, bool scramble, std::string& err) const;
    size_t count() const { return files.size(); }
    uint64_t rawSize() const { uint64_t s = 0; for (auto& f : files) s += f.size; return s; }
private:
    struct F { std::string name, data; uint32_t size = 0, crc = 0; uint8_t method = 0; };
    std::vector<F> files;
};

class PakReader {
public:
    bool open(const std::string& path, std::string& err);   // a .pak, or a file with one glued onto its end (an .exe)
    bool openMemory(std::string bytes, std::string& err);   // (tests)
    const PakEntry* find(const std::string& name) const;     // not case-sensitive (like Windows)
    bool read(const std::string& name, std::string& out) const;
    const std::vector<PakEntry>& entries() const { return list; }
private:
    std::string path, mem; bool inMem = false; uint64_t base = 0; bool scrambled = false;
    std::vector<PakEntry> list; std::unordered_map<std::string, size_t> byName;
    mutable std::mutex mx; mutable std::unique_ptr<std::ifstream> fh;   // (kept open: read by many threads, one at a time)
    bool readRaw(uint64_t off, size_t n, std::string& out) const;
    bool parse(const std::string& toc, uint32_t count, std::string& err);
};

uint32_t crc32Of(const std::string& s);
std::string pakKey(const std::string& name);   // how names are looked up: '/', lower case

} // namespace mc
