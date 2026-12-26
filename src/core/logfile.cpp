#include "logfile.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>

namespace mc {
namespace fs = std::filesystem;

namespace {
constexpr const char* ENDED = "The program ended as it should";
constexpr size_t RING = 4000, BIG = 48u << 20;
struct Core {
    std::timed_mutex m, disk; std::string pend, dir, path; FILE* f = nullptr; int keep = 20; size_t bytes = 0; std::deque<LogEntry> ring; uint64_t n = 0;
    std::string lastText; LogLevel lastLevel = LogLevel::Info; int again = 0; std::chrono::steady_clock::time_point lastAt; std::thread th; std::atomic<bool> stop{ false }; bool ended = true;
};
Core& core() { static Core* c = new Core; return *c; }   // (never taken apart: threads may still write while the program ends)
thread_local const char* tName = "Worker";

std::string stamp() {
    const auto now = std::chrono::system_clock::now(); const std::time_t t = std::chrono::system_clock::to_time_t(now); const int ms = (int)(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000); std::tm q{};
#ifdef _WIN32
    localtime_s(&q, &t);
#else
    localtime_r(&t, &q);
#endif
    char b[32]; std::snprintf(b, sizeof b, "%02d:%02d:%02d.%03d", q.tm_hour, q.tm_min, q.tm_sec, ms); return b;
}
std::string dayOf(const fs::path& p) {   // the day a file was last written
    std::error_code ec; const auto ft = fs::last_write_time(p, ec); std::time_t t = std::time(nullptr); if (!ec) t -= (std::time_t)std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::now() - ft).count(); std::tm q{};
#ifdef _WIN32
    localtime_s(&q, &t);
#else
    localtime_r(&t, &q);
#endif
    char b[24]; std::snprintf(b, sizeof b, "%04d-%02d-%02d", q.tm_year + 1900, q.tm_mon + 1, q.tm_mday); return b;
}
FILE* openFile(const fs::path& p) {
#ifdef _WIN32
    return _wfsopen(p.wstring().c_str(), L"wb", 0x20 /* others may read it, not write */);
#else
    return std::fopen(p.string().c_str(), "wb");
#endif
}
void putAway(const fs::path& dir, int keep, bool& ended) {   // latest.log gets its day and a number; the oldest go
    std::error_code ec; const fs::path last = dir / "latest.log"; ended = true;
    if (fs::exists(last, ec) && fs::file_size(last, ec) > 0) {
        { std::ifstream i(last, std::ios::binary); i.seekg(0, std::ios::end); const std::streamoff z = i.tellg(); i.seekg(std::max<std::streamoff>(0, z - 4000)); std::string tail((std::istreambuf_iterator<char>(i)), std::istreambuf_iterator<char>()); ended = tail.find(ENDED) != std::string::npos; }
        const std::string day = dayOf(last); for (int k = 1; k < 10000; k++) { const fs::path to = dir / (day + "-" + std::to_string(k) + ".log"); if (fs::exists(to, ec)) continue; fs::rename(last, to, ec); break; }
    }
    std::vector<std::pair<fs::file_time_type, fs::path>> old; for (const auto& e : fs::directory_iterator(dir, ec)) { const std::string n = e.path().filename().string(); if (n.size() > 12 && n[4] == '-' && n[7] == '-' && n.substr(n.size() - 4) == ".log") old.push_back({ fs::last_write_time(e.path(), ec), e.path() }); }
    std::sort(old.begin(), old.end()); for (size_t k = 0; k + keep < old.size(); k++) fs::remove(old[k].second, ec);
}
void keepLine(Core& c, LogLevel level, const std::string& line) { c.pend += line; c.pend += '\n'; c.ring.push_back({ ++c.n, level, line }); if (c.ring.size() > RING) c.ring.pop_front(); }
void tellAgain(Core& c) { if (!c.again) return; keepLine(c, c.lastLevel, "[" + stamp() + "] ... the same " + std::to_string(c.again) + (c.again == 1 ? " more time" : " more times")); c.again = 0; }
void write(Core& c, bool hurry) {
    using namespace std::chrono_literals; std::unique_lock<std::timed_mutex> d(c.disk, std::defer_lock); if (hurry ? !d.try_lock_for(300ms) : (d.lock(), false)) return;
    std::string now; { std::unique_lock<std::timed_mutex> l(c.m, std::defer_lock); if (!l.try_lock_for(hurry ? 300ms : 5000ms)) return; if (hurry || std::chrono::steady_clock::now() - c.lastAt > 2s) tellAgain(c); now.swap(c.pend); }
    if (now.empty() || !c.f) return; std::fwrite(now.data(), 1, now.size(), c.f); std::fflush(c.f); c.bytes += now.size();
    if (c.bytes > BIG && !hurry) { std::fclose(c.f); bool e; putAway(fs::u8path(c.dir), c.keep, e); c.f = openFile(fs::u8path(c.path)); c.bytes = 0; }
}
}

void logName(const char* thread) { tName = thread; }
bool logLastEnded() { return core().ended; }
std::string logPath() { return core().path; }
bool logOpen(const std::string& dir, int keep) {
    Core& c = core(); logClose(); std::error_code ec; const fs::path d = fs::u8path(dir); fs::create_directories(d, ec); bool ended = true; putAway(d, keep, ended); fs::path p = d / "latest.log"; FILE* f = openFile(p);
    for (int k = 2; !f && k < 9; k++) { p = d / ("latest-" + std::to_string(k) + ".log"); f = openFile(p); ended = true; }   // (a second one of the program is running: a file of its own)
    { std::lock_guard<std::timed_mutex> k(c.disk); std::lock_guard<std::timed_mutex> l(c.m); c.dir = dir; c.path = f ? p.u8string() : std::string(); c.f = f; c.keep = keep; c.bytes = 0; c.ended = ended; c.stop = false; }
    if (f) c.th = std::thread([&c] { while (!c.stop) { std::this_thread::sleep_for(std::chrono::milliseconds(80)); write(c, false); } }); return f != nullptr;
}
void logClose(const std::string& last) {
    Core& c = core(); if (!last.empty()) logLine(LogLevel::Info, last); if (c.f && !last.empty()) logLine(LogLevel::Info, ENDED);
    c.stop = true; if (c.th.joinable()) c.th.join(); write(c, true); std::lock_guard<std::timed_mutex> k(c.disk); if (c.f) std::fclose(c.f); c.f = nullptr;
}
void logFlush() { write(core(), true); }
void logLine(LogLevel level, const std::string& text) {
    Core& c = core(); static const char* const names[] = { "DEBUG", "INFO", "WARN", "ERROR" }; std::string s = text; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back(); for (size_t p = 0; (p = s.find('\n', p)) != std::string::npos; p += 5) s.replace(p, 1, "\n    ");
    std::unique_lock<std::timed_mutex> l(c.m, std::defer_lock); if (!l.try_lock_for(std::chrono::milliseconds(500))) return;   // (never hangs the one who writes)
    const auto now = std::chrono::steady_clock::now(); if (level == c.lastLevel && s == c.lastText && now - c.lastAt < std::chrono::seconds(5)) { c.again++; c.lastAt = now; return; }
    tellAgain(c); c.lastText = s; c.lastLevel = level; c.lastAt = now; keepLine(c, level, "[" + stamp() + "] [" + tName + "/" + names[(int)level] + "]: " + s);
}
uint64_t logTail(std::vector<LogEntry>& out, uint64_t after, size_t most) {
    Core& c = core(); std::unique_lock<std::timed_mutex> l(c.m, std::defer_lock); if (!l.try_lock_for(std::chrono::milliseconds(20))) return after; size_t from = c.ring.size(); while (from > 0 && c.ring[from - 1].n > after && c.ring.size() - from < most) from--;
    for (size_t i = from; i < c.ring.size(); i++) out.push_back(c.ring[i]); return c.n;
}

}
