// gamebuild.h : building the game - what it's called, where it goes, which of the project's files go into its pak.
// Plain C++ (tested on Linux); the editor's Build window does the rest (the .exe, its icon).
#pragma once
#include <set>
#include <string>
#include <vector>

namespace mc {

struct BuildConfig {
    std::string name;            // the game's name (its window's title, its Saved Games folder)
    std::string exe;             // the program's file name (without .exe)
    std::string pak;             // the data file's name (without .pak)
    std::string outDir;          // where the build goes ("": builds/<name> next to the editor)
    std::string icon;            // a picture for the program's icon ("": none)
    bool scramble = true;        // the pak can't be opened with a zip program (not real protection)
    bool oneFile = false;        // the pak glued onto the end of the .exe: one file to hand out
    bool mySettings = true;      // the game starts with your graphics settings (players change them in its options)
    std::set<std::string> skipWorlds;   // worlds left out
};
bool saveBuildConfig(const std::string& path, const BuildConfig& c);
bool loadBuildConfig(const std::string& path, BuildConfig& c);
std::string safeFileName(const std::string& s, const std::string& fallback);   // what Windows allows in a file name

// the project's files that go into the game (paths relative to the project's folder, '/'), sorted; left out: saves, the trash,
// backups (screens.before-*.txt), the editor's own (benchmarks, cook previews, half-written .tmp files) and worlds left out
std::vector<std::string> gameFiles(const std::string& projectDir, const BuildConfig& c, std::vector<std::string>* skipped = nullptr);
bool compressWorthIt(const std::string& relPath);   // (pictures, sounds and videos are compressed already)

} // namespace mc
