// vfs.h : the one door every file read goes through. In the editor it reads your folders; in a built game, paths under a
// "mount" (the project's folder, the engine's shaders and assets) are read from the game's .pak instead. Plain C++ (tested on Linux).
#pragma once
#include "pak.h"
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace mc {

// paths under diskPrefix (a folder, as the engine names it) are looked up in the pak under pakPrefix
void vfsMount(std::shared_ptr<const PakReader> pak, const std::string& diskPrefix, const std::string& pakPrefix);
void vfsUnmountAll();
bool vfsAnyMount();
bool vfsInPak(const std::string& path);                     // is this path read from a pak (a built game)
std::string vfsNorm(const std::string& path);               // '/', no "//", "./" or ".." (what paths are compared by)

bool vfsRead(const std::string& path, std::string& out);    // the whole file
bool vfsExists(const std::string& path);                    // a file or a folder
bool vfsIsFile(const std::string& path);
bool vfsIsDir(const std::string& path);
struct VfsEntry { std::string name; bool dir = false; uint64_t size = 0; };
std::vector<VfsEntry> vfsList(const std::string& dir);      // what is in a folder (names only)

// read like an ifstream: `VIn f(path); if (!f) ...; std::getline(f, line)` - text mode turns "\r\n" into "\n" as Windows' ifstream does
class VIn : public std::istringstream {
public:
    explicit VIn(const std::string& path, std::ios::openmode mode = std::ios::in);
    explicit VIn(const char* path, std::ios::openmode mode = std::ios::in) : VIn(std::string(path), mode) {}
    VIn(const std::filesystem::path&, std::ios::openmode = std::ios::in) = delete;   // (pass path.u8string(): a path's own string isn't UTF-8 on Windows)
};

// written like an ofstream: `SafeOut f(path); if (!f) return false; ... return f.done();` - into "<path>.new", which takes the old
// file's place only once all of it is written: a crash or a full disk while saving leaves the old file as it was
class SafeOut : public std::ofstream {
public:
    explicit SafeOut(const std::string& path, std::ios::openmode mode = std::ios::out) : SafeOut(std::filesystem::path(path), mode) {}
    explicit SafeOut(const std::filesystem::path& path, std::ios::openmode mode = std::ios::out);
    ~SafeOut() { done(); }   // (not asked for: put in place here)
    bool done();             // finishes the file; true: it is in its place
private:
    std::filesystem::path to, tmp; bool over = false, ok = false;
};

} // namespace mc
