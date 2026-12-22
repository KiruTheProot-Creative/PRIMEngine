#include "vfs.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>

namespace fs = std::filesystem;

namespace mc {

namespace {
struct Mount { std::shared_ptr<const PakReader> pak; std::string disk, diskKey, pakPrefix; };
std::vector<Mount>& mounts() { static std::vector<Mount> m; return m; }
std::mutex& mountMx() { static std::mutex m; return m; }
fs::path P(const std::string& u8) {
#if defined(_WIN32)
    return fs::u8path(u8);
#else
    return fs::path(u8);
#endif
}
}

std::string vfsNorm(const std::string& path) {
    std::string s = path; for (char& c : s) if (c == '\\') c = '/';
    bool abs = !s.empty() && s[0] == '/'; std::string drive;
    if (s.size() >= 2 && s[1] == ':') { drive = s.substr(0, 2); s = s.substr(2); abs = !s.empty() && s[0] == '/'; }
    std::vector<std::string> parts; size_t i = 0;
    while (i <= s.size()) {
        size_t j = s.find('/', i); if (j == std::string::npos) j = s.size();
        std::string p = s.substr(i, j - i); i = j + 1;
        if (p.empty() || p == ".") continue;
        if (p == ".." && !parts.empty() && parts.back() != "..") { parts.pop_back(); continue; }
        parts.push_back(p);
    }
    std::string o = drive + (abs ? "/" : "");
    for (size_t k = 0; k < parts.size(); k++) { if (k) o += '/'; o += parts[k]; }
    return o;
}

void vfsMount(std::shared_ptr<const PakReader> pak, const std::string& diskPrefix, const std::string& pakPrefix) {
    std::lock_guard<std::mutex> lk(mountMx()); std::string d = vfsNorm(diskPrefix);
    mounts().push_back({ std::move(pak), d, pakKey(d), pakKey(pakPrefix) });
    std::sort(mounts().begin(), mounts().end(), [](const Mount& a, const Mount& b) { return a.diskKey.size() > b.diskKey.size(); });   // (the most specific first)
}
void vfsUnmountAll() { std::lock_guard<std::mutex> lk(mountMx()); mounts().clear(); }
bool vfsAnyMount() { std::lock_guard<std::mutex> lk(mountMx()); return !mounts().empty(); }

// which mount a path is under, and its name in the pak ("" if none)
static const Mount* under(const std::string& path, std::string& inPak) {
    std::string k = pakKey(vfsNorm(path));
    std::lock_guard<std::mutex> lk(mountMx());
    for (const Mount& m : mounts()) {
        if (k == m.diskKey) { inPak = m.pakPrefix; return &m; }
        if (k.size() > m.diskKey.size() && k.compare(0, m.diskKey.size(), m.diskKey) == 0 && k[m.diskKey.size()] == '/') { inPak = m.pakPrefix + k.substr(m.diskKey.size()); return &m; }
    }
    return nullptr;
}
bool vfsInPak(const std::string& path) { std::string n; return under(path, n) != nullptr; }

bool vfsRead(const std::string& path, std::string& out) {
    std::string n; if (const Mount* m = under(path, n)) return m->pak->read(n, out);
    std::ifstream f(P(path), std::ios::binary); if (!f) { f.clear(); f.open(path, std::ios::binary); if (!f) return false; }
    std::stringstream ss; ss << f.rdbuf(); out = ss.str(); return true;
}
bool vfsIsFile(const std::string& path) {
    std::string n; if (const Mount* m = under(path, n)) return m->pak->find(n) != nullptr;
    std::error_code ec; return fs::is_regular_file(P(path), ec);
}
bool vfsIsDir(const std::string& path) {
    std::string n; if (const Mount* m = under(path, n)) {
        std::string pre = n + "/"; for (const PakEntry& e : m->pak->entries()) { std::string k = pakKey(e.name); if (k.compare(0, pre.size(), pre) == 0) return true; }
        return n == m->pakPrefix;
    }
    std::error_code ec; return fs::is_directory(P(path), ec);
}
bool vfsExists(const std::string& path) { return vfsIsFile(path) || vfsIsDir(path); }
std::vector<VfsEntry> vfsList(const std::string& dir) {
    std::vector<VfsEntry> v; std::string n;
    if (const Mount* m = under(dir, n)) {
        std::string pre = n.empty() ? "" : n + "/"; std::set<std::string> seenDirs;
        for (const PakEntry& e : m->pak->entries()) {
            std::string k = pakKey(e.name); if (k.compare(0, pre.size(), pre) != 0) continue;
            std::string rest = e.name.substr(pre.size()); for (char& c : rest) if (c == '\\') c = '/';
            size_t sl = rest.find('/');
            if (sl == std::string::npos) v.push_back({ rest, false, e.size });
            else { std::string d = rest.substr(0, sl); if (seenDirs.insert(pakKey(d)).second) v.push_back({ d, true, 0 }); }
        }
        return v;
    }
    std::error_code ec;
    for (auto& e : fs::directory_iterator(P(dir), ec)) {
        VfsEntry x; x.name = e.path().filename().u8string(); x.dir = e.is_directory(ec); if (!x.dir) x.size = (uint64_t)e.file_size(ec);
        v.push_back(x);
    }
    return v;
}

VIn::VIn(const std::string& path, std::ios::openmode mode) {
    std::string d;
    if (!vfsRead(path, d)) { setstate(std::ios::failbit); return; }
    if (!(mode & std::ios::binary)) d.erase(std::remove(d.begin(), d.end(), '\r'), d.end());   // (as a text-mode ifstream on Windows reads it)
    str(d);
}

SafeOut::SafeOut(const std::filesystem::path& path, std::ios::openmode mode) : to(path), tmp(path) { tmp += ".new"; open(tmp, mode | std::ios::out | std::ios::trunc); }
bool SafeOut::done() {
    if (over) return ok;
    over = true; if (!is_open()) return false;
    flush(); bool wrote = good(); close(); wrote = wrote && !fail(); std::error_code ec;
    if (!wrote) { std::filesystem::remove(tmp, ec); return false; }
    std::filesystem::rename(tmp, to, ec);
    if (ec) { std::filesystem::copy_file(tmp, to, std::filesystem::copy_options::overwrite_existing, ec); if (!ec) { std::error_code e2; std::filesystem::remove(tmp, e2); } }   // (the old one held open by another program: written over)
    return ok = !ec;
}

} // namespace mc
