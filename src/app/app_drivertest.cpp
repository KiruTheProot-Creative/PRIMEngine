// app_drivertest.cpp : part of App (app.h) - the driver test: why the graphics driver keeps cores busy. It stands still at the world's
// start and changes one thing at a time (the sun moving, only its light, only its shadow maps, effects off), measuring the driver's own
// threads; then the program starts itself again with the driver set up another way. The result: logs/driver_test.txt.
#include "app.h"
#include <tlhelp32.h>
#include <psapi.h>
#include <filesystem>
#include <fstream>

namespace {
struct Phase { const char* name; float light, maps; float step; const char* off; };   // light, maps: does the sun go on for them; step: the light only every so many seconds; off: a setting turned off
const Phase kPhases[] = {
    { "the sun moves, as always", 1, 1, 0, "" }, { "the sun stands still", 0, 0, 0, "" }, { "only its light moves, its shadow maps don't", 1, 0, 0, "" }, { "only its shadow maps move, its light doesn't", 0, 1, 0, "" },
    { "its light in steps, 2 a second", 1, 1, 0.5f, "" }, { "its light in steps, one every 4 seconds", 1, 1, 4, "" }, { "sun moves, no rays through the blocks", 1, 1, 0, "rays" }, { "sun moves, no bounce light", 1, 1, 0, "bounce" },
    { "sun moves, no fog and god rays", 1, 1, 0, "fog" }, { "sun moves, no reflections", 1, 1, 0, "reflections" }, { "sun moves, no lamp shadows", 1, 1, 0, "lamps" }, { "the sun moves, once more", 1, 1, 0, "" } };
const int kAll = (int)(sizeof kPhases / sizeof *kPhases);
const char* kVariants[] = { "the driver as always", "the driver without helper threads" };
struct Used { double driver = 0, all = 0; int threads = 0; };
Used threadsUsed() {   // processor seconds so far: the graphics driver's threads, all of this program's
    Used r; FILETIME a, b, k, u; auto t = [](const FILETIME& x, const FILETIME& y) { return ((((uint64_t)x.dwHighDateTime << 32) | x.dwLowDateTime) + (((uint64_t)y.dwHighDateTime << 32) | y.dwLowDateTime)) * 1e-7; };
    if (GetProcessTimes(GetCurrentProcess(), &a, &b, &k, &u)) r.all = t(k, u);
    typedef LONG(WINAPI * QueryT)(HANDLE, LONG, PVOID, ULONG, PULONG); static QueryT query = (QueryT)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread");
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); if (snap == INVALID_HANDLE_VALUE || !query) return r; THREADENTRY32 te{}; te.dwSize = sizeof te; const DWORD pid = GetCurrentProcessId();
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != pid) continue; HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID); if (!h) continue; void* start = nullptr; HMODULE mod = nullptr; wchar_t path[MAX_PATH] = {};
        if (query(h, 9, &start, sizeof start, nullptr) >= 0 && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)start, &mod) && GetModuleFileNameW(mod, path, MAX_PATH)) {
            const std::string n = App::Lower(std::filesystem::path(path).filename().u8string());
            if ((n.rfind("nvw", 0) == 0 || n.rfind("atidx", 0) == 0 || n.rfind("amdxx", 0) == 0 || n.rfind("igd", 0) == 0 || n.rfind("d3d10warp", 0) == 0) && GetThreadTimes(h, &a, &b, &k, &u)) { r.driver += t(k, u); r.threads++; }
        }
        CloseHandle(h);
    }
    CloseHandle(snap); return r;
}
std::string drvFile() { return ExeDir() + "logs/driver_test.txt"; }
void drvWrite(const std::string& s) { LogI("Driver test: " + s); std::ofstream f(std::filesystem::u8path(drvFile()), std::ios::app); f << s << "\n"; }
}

std::string MemoryLine() {   // what the program holds: in the memory chips now, and altogether; the big blocks of it
    PROCESS_MEMORY_COUNTERS_EX pm{}; pm.cb = sizeof pm; K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pm, sizeof pm);
    double big = 0, mid = 0, tiny = 0; int bigN = 0; MEMORY_BASIC_INFORMATION mi{}; for (char* p = nullptr; VirtualQuery(p, &mi, sizeof mi) == sizeof mi; p = (char*)mi.BaseAddress + mi.RegionSize) { if (mi.State != MEM_COMMIT || mi.Type != MEM_PRIVATE) continue; const double mb = mi.RegionSize / 1048576.0; if (mb >= 16) { big += mb; bigN++; } else if (mb >= 1) mid += mb; else tiny += mb; }
    char b[240]; snprintf(b, sizeof b, "%.0f MB in memory, %.0f MB held (%.0f MB in %d blocks over 16 MB, %.0f MB in blocks over 1 MB, %.0f MB in little ones)", pm.WorkingSetSize / 1048576.0, pm.PrivateUsage / 1048576.0, big, bigN, mid, tiny); return b;
}

// The driver keeps every shader it ever made ready in one file per program and lays the whole file into this program's memory at the start. With a new
// build every hour it grew to 10 GB, read in at every start (5 to 17 s). It can be thrown away at any time: the driver makes again what it needs
static std::wstring cacheDir() { wchar_t b[MAX_PATH] = {}; return GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH) ? std::wstring(b) + L"\\NVIDIA\\DXCache\\" : std::wstring(); }
CardCache FindCardCache() {   // the biggest file of the driver's folder that lies in this program's memory: so it is surely this program's own
    CardCache c; const std::wstring dir = cacheDir(); if (dir.empty()) return c; void* last = nullptr; MEMORY_BASIC_INFORMATION mi{};
    for (char* p = nullptr; VirtualQuery(p, &mi, sizeof mi) == sizeof mi; p = (char*)mi.BaseAddress + mi.RegionSize) {
        if (mi.State != MEM_COMMIT || mi.Type != MEM_MAPPED || mi.AllocationBase == last) continue; last = mi.AllocationBase; wchar_t n[1024] = {}; if (!K32GetMappedFileNameW(GetCurrentProcess(), mi.BaseAddress, n, 1023)) continue;
        const std::filesystem::path f(n); if (f.extension() != L".nvph" || f.parent_path().filename() != L"DXCache") continue; std::error_code e; const double mb = (double)std::filesystem::file_size(dir + f.filename().wstring(), e) / 1048576.0; if (!e && mb > c.mb) { c.mb = mb; c.name = f.filename().u8string(); }
    }
    return c;
}
void ClearCardCacheIfAsked() {   // (before the driver is loaded: later it holds the file)
    const std::string ask = ExeDir() + "logs/clear_shaders.txt"; std::string name; { std::ifstream f(std::filesystem::u8path(ask)); if (!f || !std::getline(f, name)) return; } std::error_code e; std::filesystem::remove(std::filesystem::u8path(ask), e);
    if (name.size() < 6 || name.substr(name.size() - 5) != ".nvph" || name.find_first_of("/\\:") != std::string::npos || cacheDir().empty()) return;   // (nothing but a file of that folder)
    const bool gone = std::filesystem::remove(std::filesystem::path(cacheDir()) / std::filesystem::u8path(name), e); LogI("The driver's saved shaders for this program: " + std::string(gone ? "cleared, this start makes them anew" : "could not be cleared (" + e.message() + ")"));
}
void GiveBackMemory() {   // what lies in the memory chips only because it was read once: other programs can have it. What is needed comes back by itself
    PROCESS_MEMORY_COUNTERS_EX pm{}; pm.cb = sizeof pm; K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pm, sizeof pm); if (pm.WorkingSetSize < pm.PrivateUsage + (1500ull << 20)) return;
    if (SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1)) LogI("Gave back memory that was only read once: " + MemoryLine());
}

void App::DriverTestStart(int variant, bool quick) {
        if (playMode || !world) return; StartBench(false, true); if (info.hasSpawn) { bench.start = info.spawn + V3{ 0, 0.5, 0 }; bench.yaw0 = info.spawnYaw; } bench.driver = true; drv = DriverTest{}; drv.variant = variant; drv.quick = quick; drv.light = drv.maps = drv.hour = settings.timeOfDay;
        std::error_code ec; std::filesystem::create_directories(std::filesystem::u8path(ExeDir() + "logs"), ec); char b[200];
        if (!variant) { std::ofstream(std::filesystem::u8path(drvFile()), std::ios::trunc) << "PRIMEngine driver test, build " << PRIM_BUILD << "\n"; snprintf(b, sizeof b, "a day in %.0f minutes, shadows %d at %d, reflections %d, bounce %d, render distance %d", settings.dayMinutes, settings.shadowQuality, settings.shadowRes, settings.reflections, settings.bounce, settings.renderDistance); drvWrite(b); }
        drvWrite(std::string("== ") + kVariants[std::clamp(variant, 0, 1)] + "; " + MemoryLine());
    }
void App::DriverTestStep(double dt) {   // each frame of it, instead of the cost check's
        BenchPlace(); const int n = drv.quick ? 3 : drv.variant ? 2 : kAll; if (drv.phase < 0) { drv.phase = 0; drv.t = drv.quick ? 0 : -30; }   // (first of all: 30 s to calm down after loading)
        const Phase& p = kPhases[drv.phase]; settings = bench.keepS; settings.dayCycle = false; settings.vsync = true; settings.maxFps = 0; settings.targetFps = 0;
        if (!std::strcmp(p.off, "rays")) settings.rayTracing = false; else if (!std::strcmp(p.off, "bounce")) settings.bounce = 0; else if (!std::strcmp(p.off, "fog")) { settings.fogGrid = false; settings.lightFog = false; settings.groundFog = 0; settings.godrays = 0; } else if (!std::strcmp(p.off, "reflections")) settings.reflections = 0; else if (!std::strcmp(p.off, "lamps")) settings.lightShadows = 0;
        const double by = dt * 24 / (std::max(10.f, bench.keepS.dayMinutes) * 60.0); drv.sun += by; const float at = (float)std::fmod(drv.hour + drv.sun, 24.0);
        if (p.light > 0 && (p.step <= 0 || (drv.stepT += dt) >= p.step)) { drv.light = at; drv.stepT = 0; } if (p.maps > 0) drv.maps = at; settings.timeOfDay = drv.light;
        if (shotDir.empty() && (GetForegroundWindow() != hwnd || asleep)) { drv.away = true; drv.t = std::min(drv.t, 0.0); bench.measuring = false; return; } drv.away = false;   // (in the background the driver behaves differently: this step again)
        const double settle = drv.quick ? 0.02 : 10, measure = drv.quick ? 0.01 : 12; drv.t += dt; if (drv.t < settle) return;
        if (!bench.measuring) { bench.measuring = true; bench.gAcc = bench.cAcc = 0; bench.gN = bench.cN = 0; const Used q = threadsUsed(); drv.driver0 = q.driver; drv.all0 = q.all; drv.at0 = std::chrono::steady_clock::now(); drv.frames = 0; return; }
        drv.frames++; const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - drv.at0).count(); if (sec < measure) return;
        const Used q = threadsUsed(); char b[300]; snprintf(b, sizeof b, "%-46s driver %4.0f %% of a core (%d threads), everything %4.0f %%, %5.1f fps, card %5.2f ms, processor %5.2f ms; %s", p.name, (q.driver - drv.driver0) / sec * 100, q.threads, (q.all - drv.all0) / sec * 100, drv.frames / sec, bench.gN ? bench.gAcc / bench.gN : 0.0, bench.cN ? bench.cAcc / bench.cN : 0.0, drv.phase % 4 ? "" : MemoryLine().c_str()); drvWrite(b);
        if (drv.phase == 0) drv.shot = true;   // (a picture of each round: does it look the same?)
        bench.measuring = false; drv.t = 0; drv.stepT = 99; if (++drv.phase < n) return;
        // this round is over
        bench.on = false; bench.driver = false; settings = bench.keepS; player.feet = bench.keepFeet; player.yaw = bench.keepYaw; player.pitch = bench.keepPitch; player.flying = bench.keepFly;
        if (!drv.variant) {   // does the memory come back when Windows is asked to tidy the heaps?
            struct { DWORD Version, Flags; } o{ 1, 0 }; HeapSetInformation(nullptr, (HEAP_INFORMATION_CLASS)3, &o, sizeof o); HANDLE hs[256]; const DWORD hn = GetProcessHeaps(256, hs); for (DWORD i = 0; i < hn && i < 256; i++) HeapCompact(hs[i], 0); drvWrite("the heaps tidied (" + std::to_string(hn) + "): " + MemoryLine());
        }
        if (!drv.quick) DriverTestNext(drv.variant + 1);
    }
void App::DriverTestNext(int variant) {   // the program once more, set up differently (2: only to show the result); this one closes
        nextStart = L"--drivertest " + std::to_wstring(variant) + L" " + std::filesystem::u8path(projectDir).wstring(); PostMessageA(hwnd, WM_CLOSE, 0, 0);
    }
void App::DriverTestResume() {   // started for it: the project open, then on with it
        if (driverVariant < 0 || drvDir.empty()) return; const std::string dir = drvDir; drvDir.clear(); std::error_code ec; if (!std::filesystem::exists(std::filesystem::u8path(dir), ec)) return; OpenProject(dir); titleOn = false; screen = Screen::Game;
        if (driverVariant < 2) { DriverTestStart(driverVariant); return; }
        std::ifstream f(std::filesystem::u8path(drvFile())); bench.result.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); bench.show = true;
    }
void App::DriverTestDraw(ImDrawList* dl) {
        if (!bench.driver || !(bench.on || bench.loading)) return; const int n = drv.variant ? 2 : kAll; char b[240]; snprintf(b, sizeof b, drv.away ? "Driver test: it waits. Click this window, it has to be in front" : "Driver test, round %d of 2, step %d of %d: hands off, about 7 minutes altogether (it restarts by itself)", drv.variant + 1, std::max(0, drv.phase) + 1, n);
        const ImVec2 t = ImGui::CalcTextSize(b), c((float)cw * 0.5f, 60 * settings.uiScale); dl->AddRectFilled(ImVec2(c.x - t.x * 0.5f - 14, c.y - 8), ImVec2(c.x + t.x * 0.5f + 14, c.y + t.y + 8), IM_COL32(0, 0, 0, 210), 4); dl->AddText(ImVec2(c.x - t.x * 0.5f, c.y), drv.away ? IM_COL32(255, 190, 90, 255) : IM_COL32_WHITE, b);
    }
