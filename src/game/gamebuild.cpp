#include "gamebuild.h"
#include "../core/vfs.h"
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace mc {

static std::string lowerS(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
static std::string esc(const std::string& s) { std::string o; for (char c : s) o += c == '\n' ? ' ' : c; return o; }

bool saveBuildConfig(const std::string& path, const BuildConfig& c) {
    std::ofstream f(fs::u8path(path)); if (!f) return false;
    f << "# how the game is built (Build window)\n";
    f << "name " << esc(c.name) << "\nexe " << esc(c.exe) << "\npak " << esc(c.pak) << "\nout " << esc(c.outDir) << "\nicon " << esc(c.icon) << "\n";
    f << "scramble " << (c.scramble ? 1 : 0) << "\nonefile " << (c.oneFile ? 1 : 0) << "\nmysettings " << (c.mySettings ? 1 : 0) << "\n";
    for (const std::string& w : c.skipWorlds) f << "skipworld " << esc(w) << "\n";
    return (bool)f;
}
bool loadBuildConfig(const std::string& path, BuildConfig& c) {
    VIn f(path); if (!f) return false;
    BuildConfig n; std::string line;
    while (std::getline(f, line)) {
        size_t sp = line.find(' '); std::string k = line.substr(0, sp), v = sp == std::string::npos ? "" : line.substr(sp + 1);
        if (k == "name") n.name = v; else if (k == "exe") n.exe = v; else if (k == "pak") n.pak = v; else if (k == "out") n.outDir = v; else if (k == "icon") n.icon = v;
        else if (k == "scramble") n.scramble = v != "0"; else if (k == "onefile") n.oneFile = v == "1"; else if (k == "mysettings") n.mySettings = v != "0";
        else if (k == "skipworld" && !v.empty()) n.skipWorlds.insert(v);
    }
    c = n; return true;
}
std::string safeFileName(const std::string& s, const std::string& fallback) {
    std::string o; for (char c : s) { if ((unsigned char)c < 32 || std::string("<>:\"/\\|?*").find(c) != std::string::npos) continue; o += c; }
    while (!o.empty() && (o.back() == ' ' || o.back() == '.')) o.pop_back();
    while (!o.empty() && o[0] == ' ') o.erase(0, 1);
    static const char* reserved[] = { "con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "lpt1", "lpt2", "lpt3" };
    for (const char* r : reserved) if (lowerS(o) == r) o += "_";
    return o.empty() ? fallback : o;
}
bool compressWorthIt(const std::string& rel) {
    std::string e = lowerS(fs::path(rel).extension().string());
    for (const char* x : { ".png", ".jpg", ".jpeg", ".gif", ".wav", ".mp3", ".m4a", ".aac", ".wma", ".flac", ".ogg", ".mp4", ".wmv", ".m4v", ".mov", ".webm", ".mkv", ".avi" }) if (e == x) return false;
    return true;
}
std::vector<std::string> gameFiles(const std::string& projectDir, const BuildConfig& c, std::vector<std::string>* skipped) {
    std::vector<std::string> out; std::error_code ec; fs::path root = fs::u8path(projectDir);
    std::set<std::string> skipW; for (const std::string& w : c.skipWorlds) skipW.insert(lowerS(w));
    for (auto it = fs::recursive_directory_iterator(root, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        std::string rel = fs::relative(it->path(), root, ec).generic_u8string(), lo = lowerS(rel);
        std::string top = lo.substr(0, lo.find('/')), name = lowerS(it->path().filename().u8string());
        bool dir = it->is_directory(ec);
        bool out1 = top == "saves" || top == "_trash" || top == "cook" || top == "builds" || top == "benchmarks";
        if (!out1 && top == "worlds" && lo.size() > 7) { std::string w = rel.substr(7, rel.find('/', 7) == std::string::npos ? std::string::npos : rel.find('/', 7) - 7); out1 = skipW.count(lowerS(w)) > 0; }
        if (!dir && !out1) out1 = (lo.find('/') == std::string::npos && (name.rfind("screens.before", 0) == 0 || name == "benchmarks.txt" || name == "build.txt"))
                               || name.size() > 4 && (name.substr(name.size() - 4) == ".tmp" || name.substr(name.size() - 4) == ".bak") || name == "thumbs.db" || name == "desktop.ini";
        if (out1) { if (skipped && (!dir || it.depth() == 0)) skipped->push_back(rel + (dir ? "/" : "")); if (dir) it.disable_recursion_pending(); continue; }
        if (!dir) out.push_back(rel);
    }
    std::sort(out.begin(), out.end()); return out;
}

} // namespace mc
