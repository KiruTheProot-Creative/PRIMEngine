#include "app.h"
#include <dbghelp.h>
#include <tlhelp32.h>
#include <set>
#pragma comment(lib, "dbghelp.lib")

// a crash: what and where (function, file and line) into crash.txt next to the program - and the quick look's folder - so a crash on
// any PC says where it happened. (Release builds carry their symbols in PRIMEngine.pdb next to the .exe; without it: module + offset)
static std::string g_crashDir;
static std::vector<std::string> ReportPaths(const char* file) {
    std::vector<std::string> paths; char exe[MAX_PATH];
    if (GetModuleFileNameA(nullptr, exe, MAX_PATH)) { std::string e(exe); size_t s = e.find_last_of("\\/"); paths.push_back((s == std::string::npos ? std::string() : e.substr(0, s + 1)) + file); }
    if (!g_crashDir.empty()) paths.push_back(g_crashDir + "/" + file);
    return paths;
}
static void WriteReport(const char* file, const std::string& r) {
    for (const std::string& p : ReportPaths(file)) if (FILE* f = fopen(p.c_str(), "a")) { fputs(r.c_str(), f); fclose(f); }
    fputs(r.c_str(), stderr);
}
static std::string ReportHead(const char* what) {
    SYSTEMTIME t; GetLocalTime(&t); char b[256]; snprintf(b, sizeof b, "PRIMEngine %s (build %s), %04d-%02d-%02d %02d:%02d:%02d", what, PRIM_BUILD, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); return b;
}
// a picture of the main thread's stack, taken while it stands still: it is walked afterwards, when it runs again (walking needs memory and locks it may be holding)
static std::vector<char> g_stackCopy; static DWORD64 g_stackAt = 0; static size_t g_stackN = 0;
static BOOL CALLBACK ReadCopied(HANDLE proc, DWORD64 at, PVOID to, DWORD n, LPDWORD got) {
    if (g_stackN && at >= g_stackAt && at + n <= g_stackAt + g_stackN) { memcpy(to, g_stackCopy.data() + (at - g_stackAt), n); if (got) *got = n; return TRUE; }
    SIZE_T g = 0; const BOOL ok = ReadProcessMemory(proc, (LPCVOID)at, to, n, &g); if (got) *got = (DWORD)g; return ok;
}
static std::string StackText(CONTEXT ctx, HANDLE th) {
    static std::mutex one; std::lock_guard<std::mutex> hold(one); std::string r; char b[1024];
    HANDLE proc = GetCurrentProcess(); static bool ready = false;
    if (!ready) { SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS); SymInitialize(proc, nullptr, TRUE); ready = true; }
    STACKFRAME64 sf{};
    sf.AddrPC.Offset = ctx.Rip; sf.AddrPC.Mode = AddrModeFlat; sf.AddrFrame.Offset = ctx.Rbp; sf.AddrFrame.Mode = AddrModeFlat; sf.AddrStack.Offset = ctx.Rsp; sf.AddrStack.Mode = AddrModeFlat;
    for (int i = 0; i < 48; i++) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, th, &sf, &ctx, ReadCopied, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) break;
        DWORD64 a = sf.AddrPC.Offset; if (!a) break;
        alignas(SYMBOL_INFO) char sb[sizeof(SYMBOL_INFO) + 256]; SYMBOL_INFO* si = (SYMBOL_INFO*)sb; si->SizeOfStruct = sizeof(SYMBOL_INFO); si->MaxNameLen = 255; DWORD64 disp = 0;
        IMAGEHLP_LINE64 ln{}; ln.SizeOfStruct = sizeof ln; DWORD ld = 0;
        char mod[MAX_PATH] = "?"; HMODULE hm = nullptr;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)a, &hm)) GetModuleFileNameA(hm, mod, MAX_PATH);
        const char* mn = strrchr(mod, '\\'); mn = mn ? mn + 1 : mod;
        if (SymFromAddr(proc, a, &disp, si)) {
            if (SymGetLineFromAddr64(proc, a, &ld, &ln)) snprintf(b, sizeof b, "  %s  (%s:%lu)\n", si->Name, ln.FileName, (unsigned long)ln.LineNumber);
            else snprintf(b, sizeof b, "  %s  (%s)\n", si->Name, mn);
        } else snprintf(b, sizeof b, "  %s+0x%llx\n", mn, (unsigned long long)(a - (DWORD64)hm));
        r += b;
    }
    return r;
}
static volatile LONG g_crashed = 0;
static LONG WINAPI CrashReport(EXCEPTION_POINTERS* ep) {
    if (InterlockedExchange(&g_crashed, 1)) return EXCEPTION_EXECUTE_HANDLER;
    const EXCEPTION_RECORD* er = ep->ExceptionRecord; char b[512];
    snprintf(b, sizeof b, ": exception 0x%08lX at %p\n", (unsigned long)er->ExceptionCode, er->ExceptionAddress); std::string r = ReportHead("crashed") + b;
    if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2) {
        snprintf(b, sizeof b, "  (%s address %p)\n", er->ExceptionInformation[0] == 0 ? "reading" : er->ExceptionInformation[0] == 1 ? "writing" : "running", (void*)er->ExceptionInformation[1]); r += b;
    }
    g_stackN = 0; r += StackText(*ep->ContextRecord, GetCurrentThread()); WriteReport("crash.txt", r); LogE(r + "while at: " + g_where.load()); mc::logFlush();
    return EXCEPTION_EXECUTE_HANDLER;
}
// the ways a program ends that never reach CrashReport: an error nobody caught, a wrong call into the C library
static void Aborted(const char* why) {
    if (!InterlockedExchange(&g_crashed, 1)) { CONTEXT c; RtlCaptureContext(&c); g_stackN = 0; const std::string r = ReportHead("crashed") + ": " + why + "\n" + StackText(c, GetCurrentThread()); WriteReport("crash.txt", r); LogE(r); mc::logFlush(); }
    TerminateProcess(GetCurrentProcess(), 3);
}
static void OnTerminate() {
    std::string why = "an error nobody caught";
    if (std::exception_ptr e = std::current_exception()) { try { std::rethrow_exception(e); } catch (const std::exception& x) { why += std::string(": ") + x.what(); } catch (...) {} }
    Aborted(why.c_str());
}
static void BadCall(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t) { Aborted("a wrong call into the C library"); }
static void PureCall() { Aborted("a call into something already gone"); }

// ---------------------------------------------------------------- a freeze: the main loop hasn't come round for a while - where it stands goes into hang.txt
static std::atomic<unsigned long long> g_beat{ 0 }, g_keen{ 0 };   // g_keen: Alt was pressed or the window lost or got the keys then - for a few seconds after it a short stop counts too
static std::atomic<int> g_shortStops{ 0 };
void HangKeen() { g_keen = GetTickCount64(); }
int HangShortStops() { return g_shortStops; }
static std::atomic<int> g_hangMs{ 5000 };
void HangBeat() { g_beat = GetTickCount64(); }
void HangAfter(int ms) { g_hangMs = ms; }
void HangNote(const std::string& what) { WriteReport("hang.txt", ReportHead("note") + ": " + what + "\n"); }
static DWORD g_mainId = 0;
static const char* MsgName(unsigned m) {
    switch (m) { case WM_SIZE: return "(size)"; case WM_PAINT: return "(paint)"; case WM_SETFOCUS: return "(gets the keys)"; case WM_KILLFOCUS: return "(loses the keys)"; case WM_ACTIVATE: return "(activated)"; case WM_ACTIVATEAPP: return "(program activated)"; case WM_SYSCOMMAND: return "(system command)"; case WM_KEYDOWN: return "(key)"; case WM_SYSKEYDOWN: return "(Alt key)"; case WM_SYSKEYUP: return "(Alt key up)"; case WM_INPUT: return "(mouse)"; case WM_DROPFILES: return "(files dropped)"; case WM_CLOSE: return "(close)"; case WM_NCLBUTTONDOWN: return "(title bar)"; case WM_DEVICECHANGE: return "(devices)"; case WM_DISPLAYCHANGE: return "(screen)"; case WM_INPUTLANGCHANGE: return "(keyboard language)"; } return ""; }
static std::string MainStack(HANDLE th) {   // where the main thread stands now
    CONTEXT c{}; c.ContextFlags = CONTEXT_FULL; bool ok = false; size_t got = 0; if (g_stackCopy.empty()) g_stackCopy.resize(512 * 1024);
    if (SuspendThread(th) != (DWORD)-1) { ok = GetThreadContext(th, &c) != 0; if (ok) { MEMORY_BASIC_INFORMATION m{}; if (VirtualQuery((LPCVOID)c.Rsp, &m, sizeof m)) { got = std::min<size_t>(g_stackCopy.size(), (size_t)((DWORD64)m.BaseAddress + m.RegionSize - c.Rsp)); memcpy(g_stackCopy.data(), (const void*)c.Rsp, got); } } ResumeThread(th); }
    if (!ok) return ""; g_stackAt = c.Rsp; g_stackN = got; const std::string s = StackText(c, th); g_stackN = 0; return s;
}
// ---------------------------------------------------------------- for the running log, by the watching thread: who uses the processor, which programs have hooked themselves in
static void WhoRuns() {
    static std::unordered_map<DWORD, uint64_t> was; static uint64_t allWas = 0; static auto at = std::chrono::steady_clock::now(); const auto now = std::chrono::steady_clock::now(); const double sec = std::max(0.1, std::chrono::duration<double>(now - at).count()); at = now;
    typedef LONG(WINAPI * QueryT)(HANDLE, LONG, PVOID, ULONG, PULONG); static QueryT query = (QueryT)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread");
    auto t64 = [](const FILETIME& k, const FILETIME& u) { return (((uint64_t)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((uint64_t)u.dwHighDateTime << 32) | u.dwLowDateTime); }; FILETIME a, b, k, u; GetProcessTimes(GetCurrentProcess(), &a, &b, &k, &u); const uint64_t all = t64(k, u); const double cores = std::max(1u, std::thread::hardware_concurrency()), pct = allWas ? (all - allWas) * 1e-7 / sec * 100 / cores : 0; const bool first = !allWas; allWas = all;
    FILETIME i, sk, su; static uint64_t idleWas = 0, sysWas = 0; double whole = 0; if (GetSystemTimes(&i, &sk, &su)) { const uint64_t idle = ((uint64_t)i.dwHighDateTime << 32) | i.dwLowDateTime, sys = t64(sk, su); if (sysWas && sys > sysWas) whole = 100.0 * (1 - (double)(idle - idleWas) / (sys - sysWas)); idleWas = idle; sysWas = sys; }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); if (snap == INVALID_HANDLE_VALUE) return; THREADENTRY32 te{}; te.dwSize = sizeof te; std::unordered_map<DWORD, uint64_t> is; std::map<std::string, std::pair<int, double>> by; const DWORD pid = GetCurrentProcessId();
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != pid) continue; HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID); if (!h) continue;
        if (GetThreadTimes(h, &a, &b, &k, &u)) { const uint64_t used = t64(k, u); is[te.th32ThreadID] = used; auto w = was.find(te.th32ThreadID); const double p = (used - (w == was.end() ? 0 : w->second)) * 1e-7 / sec * 100;
            if (p >= 3) { std::string who = te.th32ThreadID == g_mainId ? "main loop" : "?"; void* start = nullptr; HMODULE mod = nullptr; char path[MAX_PATH] = {}; if (te.th32ThreadID != g_mainId && query && query(h, 9, &start, sizeof start, nullptr) >= 0 && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)start, &mod) && GetModuleFileNameA(mod, path, MAX_PATH)) { const char* s = strrchr(path, '\\'); who = s ? s + 1 : path; } by[who].first++; by[who].second += p; } }
        CloseHandle(h);
    }
    CloseHandle(snap); was = std::move(is); if (first) return; std::vector<std::pair<double, std::string>> top; for (auto& q : by) top.push_back({ q.second.second, q.first }); std::sort(top.rbegin(), top.rend());
    char s[200]; snprintf(s, sizeof s, "Processor: %.0f %% by the engine, %.0f %% by everything", pct, whole); std::string r = s; for (size_t q = 0; q < top.size() && q < 6; q++) { snprintf(s, sizeof s, "%s %s %.0f %% of a core (%d)", q ? "," : ";", top[q].second.c_str(), top[q].first, by[top[q].second].first); r += s; } LogD(r);
}
static void WhoHooked() {   // files loaded into this program that are neither Windows' nor its own: overlays, recorders, virus scanners
    static std::set<std::string> known; HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId()); if (snap == INVALID_HANDLE_VALUE) return; MODULEENTRY32W me{}; me.dwSize = sizeof me; char wd[MAX_PATH] = {}; GetWindowsDirectoryA(wd, MAX_PATH); const std::string win = App::Lower(std::string(wd) + "\\"), own = App::Lower(ExeDir());
    for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me)) { const std::string p = fs::path(me.szExePath).u8string(), l = App::Lower(p); if (l.rfind(own, 0) == 0 || !known.insert(l).second) continue; const bool card = l.find("nvwgf") != std::string::npos || l.find("driverstore") != std::string::npos; if (l.rfind(win, 0) == 0 && l.find("nvspcap") == std::string::npos) continue; LogI((card ? "The graphics driver's file: " : "Another program is loaded into this one: ") + p); }
    CloseHandle(snap);
}
static void HangWatch(HANDLE mainThread) {
    logName("Watch"); int looks = 0, stopsTold = 0; unsigned long long stopAt = 0, lookAt = GetTickCount64(); size_t stopStep = 0;
    g_stackCopy.resize(512 * 1024); unsigned long long told = 0; int n = 0; bool tellEnd = false;
    for (;;) {
        Sleep(60); const unsigned long long beat = g_beat, now = GetTickCount64(), keenAt = g_keen; const bool keen = keenAt && now >= keenAt && now - keenAt < 4000 && g_hangMs <= 5000; const unsigned long long most = keen ? std::min(300, (int)g_hangMs) : (int)g_hangMs; if (!beat || g_crashed) continue;
        if (now - lookAt > 10000) { lookAt = now; WhoRuns(); if (looks++ % 3 == 0) WhoHooked(); }
        // the running log: every stop of the main loop from a third of a second on, and where it stands - looked at again after 2 and 10 seconds
        if (stopAt && beat != stopAt) { char b[160]; snprintf(b, sizeof b, "The main loop goes on, it stood still for %.2f s", (beat - stopAt) / 1000.0); LogW(b); stopAt = 0; }
        if (g_hangMs <= 5000 && now > beat) { static const unsigned long long after[3] = { 330, 2000, 10000 }; if (!stopAt) stopStep = 0; if (stopStep < 3 && now - beat >= after[stopStep]) { stopStep++; stopAt = beat; const unsigned msg = g_msgNow; char b[256]; snprintf(b, sizeof b, "THE MAIN LOOP STANDS STILL, %.2f s so far, at: %s", (now - beat) / 1000.0, g_where.load()); std::string s = b; if (msg) { snprintf(b, sizeof b, " (in the window message 0x%04X %s)", msg, MsgName(msg)); s += b; } if (stopsTold < 120) { stopsTold++; s += "\n" + MainStack(mainThread); } LogW(s); } }
        if (told && beat != told) { if (tellEnd) HangNote("it went on by itself, after " + std::to_string((beat - told) / 1000.0).substr(0, 5) + " s"); told = 0; tellEnd = false; }
        if (told || n >= 10 || now < beat || now - beat < most) continue;
        CONTEXT c{}; c.ContextFlags = CONTEXT_FULL; bool ok = false; size_t got = 0;
        if (SuspendThread(mainThread) != (DWORD)-1) {   // (nothing that takes memory or a lock until it runs again)
            ok = GetThreadContext(mainThread, &c) != 0;
            if (ok) { MEMORY_BASIC_INFORMATION m{}; if (VirtualQuery((LPCVOID)c.Rsp, &m, sizeof m)) { got = std::min<size_t>(g_stackCopy.size(), (size_t)((DWORD64)m.BaseAddress + m.RegionSize - c.Rsp)); memcpy(g_stackCopy.data(), (const void*)c.Rsp, got); } }
            ResumeThread(mainThread);
        }
        told = beat; n++; if (!ok || g_crashed) continue;
        g_stackAt = c.Rsp; g_stackN = got; const std::string s = StackText(c, mainThread); g_stackN = 0;
        bool asking = false; for (const char* w : { "FileName", "MessageBox", "DoDragDrop", "DefWindowProc", "IFileDialog" }) asking = asking || s.find(w) != std::string::npos; if (asking && !keen) { n--; continue; }   // (Windows' own question is open, or he holds the window: not a freeze)
        WriteReport("hang.txt", ReportHead("froze") + ": nothing new for " + std::to_string((int)most) + " ms" + (keen ? ", just after Alt or changing windows" : "") + "\n" + s); if (keen) g_shortStops++; tellEnd = true;
    }
}
void HangStart() {
    static bool on = false; if (on) return; on = true; HangBeat();
    g_mainId = GetCurrentThreadId(); HANDLE h = nullptr; DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS); if (h) std::thread(HangWatch, h).detach();
}


static LRESULT Handle(HWND h, UINT m, WPARAM w, LPARAM l);
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {   // what the window is told goes into the log (not the mouse, not every key), and what took long
    if (g_app && g_app->hwnd == h) g_app->Hear(m, w, l);
    switch (m) {
    case WM_SETFOCUS: LogD("Window: it gets the keys"); break; case WM_KILLFOCUS: LogD("Window: it loses the keys"); break; case WM_ACTIVATEAPP: LogD(w ? "Window: the program becomes active" : "Window: another program becomes active"); break;
    case WM_ENTERSIZEMOVE: LogD("Window: being moved or sized"); break; case WM_EXITSIZEMOVE: LogD("Window: let go"); break; case WM_DISPLAYCHANGE: LogI("Window: the screen's size changed"); break; case WM_DEVICECHANGE: LogD("Window: a device came or went"); break; case WM_CLOSE: LogI("Window: asked to close"); break;
    case WM_POWERBROADCAST: LogI(w == PBT_APMSUSPEND ? "The PC goes to sleep" : w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND ? "The PC woke up" : "The PC's power changed"); HangBeat(); break; case WM_SYSCOMMAND: { char b[64]; snprintf(b, sizeof b, "Window: system command 0x%04X", (unsigned)(w & 0xFFF0)); LogD(b); break; }
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: { char b[200]; const ImGuiContext* g = ImGui::GetCurrentContext(); snprintf(b, sizeof b, "Window: %s click at %d,%d, the mouse %s, over %s", m == WM_LBUTTONDOWN ? "left" : "right", (int)(short)LOWORD(l), (int)(short)HIWORD(l), g_app && g_app->captured ? "is caught" : "is free", g && g->HoveredWindow ? g->HoveredWindow->Name : "nothing"); LogD(b); break; }
    case WM_KEYDOWN: case WM_SYSKEYDOWN: if (!(l & (1 << 30)) && ((w >= VK_F1 && w <= VK_F12) || w == VK_MENU || w == VK_ESCAPE || w == VK_LWIN || w == VK_RWIN || w == VK_SNAPSHOT || (m == WM_SYSKEYDOWN && w == VK_TAB))) LogD("Key: " + std::string(w == VK_MENU ? "Alt" : w == VK_ESCAPE ? "Esc" : w == VK_TAB ? "Alt+Tab" : w == VK_SNAPSHOT ? "Print" : w >= VK_F1 && w <= VK_F12 ? "F" + std::to_string(w - VK_F1 + 1) : "Windows")); break;
    }
    const unsigned outer = g_msgNow.exchange(m); const auto t0 = std::chrono::steady_clock::now(); const LRESULT r = Handle(h, m, w, l); g_msgNow = outer;
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); if (ms > 60) { char b[160]; snprintf(b, sizeof b, "The window message 0x%04X %s took %.0f ms", m, MsgName(m), ms); LogW(b); } return r;
}
static LRESULT Handle(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
    App* a = g_app; if (m == WM_MOVING || m == WM_SIZING) HangBeat();
    if (m == WM_KILLFOCUS || m == WM_SETFOCUS || (m == WM_SYSKEYDOWN && w == VK_MENU && !(l & (1 << 30)))) HangKeen();
    // Alt and F10 belong to the game: Windows gets neither (it would look for a menu bar), only Alt+F4 and Alt+Space. Alt+Tab never comes here
    if ((m == WM_SYSKEYDOWN || m == WM_SYSKEYUP) && (w == VK_MENU || w == VK_F10)) { if (m == WM_SYSKEYDOWN && a) { a->padLast = false; a->OnKey(w, (l & (1 << 30)) != 0); } return 0; }
    if (m == WM_KEYUP && w == VK_MENU) return 0;
    if (m == WM_SYSCHAR && w != ' ') return 0;
    switch (m) {
    case WM_SIZE: if (a && w != SIZE_MINIMIZED) a->resized = true; return 0;
    case WM_INPUT:
        if (a && a->captured) {
            RAWINPUT ri; UINT sz = sizeof ri;
            if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1 && ri.header.dwType == RIM_TYPEMOUSE && !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
                a->mouseDX += ri.data.mouse.lLastX; a->mouseDY += ri.data.mouse.lLastY;
            }
        }
        break;
    case WM_LBUTTONDOWN:   // playing: a click grabs the mouse again (the editor's viewport does this itself)
        if (a && a->playMode && !a->captured && !a->paused && !a->talk.choosing && !(ImGui::GetIO().WantCaptureMouse)) a->Capture(true);   // (picking an answer: the mouse is free)
        return 0;
    case WM_DROPFILES: if (a) a->OnDrop((HDROP)w); return 0;
    case WM_MOUSEWHEEL: if (a) a->OnWheel(GET_WHEEL_DELTA_WPARAM(w)); return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: if (a) { a->padLast = false; a->OnKey(w, (l & (1 << 30)) != 0); } if (m == WM_SYSKEYDOWN) break; return 0;
    case WM_KILLFOCUS: if (a && a->captured) { a->Capture(false); if (a->playMode) a->paused = true; } return 0;
    case WM_SYSCOMMAND: if ((w & 0xFFF0) == SC_KEYMENU) return 0; break;   // (Alt or F10: Windows' window menu, which stops everything until the next key)
    case WM_CLOSE: if (a && a->world) { a->SaveJourney(nullptr); a->SaveWorld(); } DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

// Windows takes a window for dead when its messages weren't read for 5 s, and lays a dead copy ("Ghost") over it that swallows every click. In the
// background, with nothing coming in, PeekMessage alone didn't count as reading on a Windows of today: the loop ran at 30 pictures a second and was
// called dead all the same - and for good, since the copy kept away whatever would have woken it. So: a message comes at least twice a second (the
// timer), the waiting is a waiting for messages, and no copy is ever laid over this window
bool App::PumpMessages() {
    static bool timer = false; if (!timer) timer = SetTimer(hwnd, 0x5052, 500, nullptr) != 0;
    MSG msg; while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { if (msg.message == WM_QUIT) return false; TranslateMessage(&msg); DispatchMessageA(&msg); } return true;
}
void App::RestFor(double seconds) {   // (a message ends the rest early: it is read right after)
    if (seconds > 0) MsgWaitForMultipleObjectsEx(0, nullptr, (DWORD)(seconds * 1000), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR cmd, int) {
    SetUnhandledExceptionFilter(CrashReport); std::set_terminate(OnTerminate); _set_invalid_parameter_handler(BadCall); _set_purecall_handler(PureCall);
    SetProcessDPIAware(); DisableProcessWindowsGhosting();
    App app; g_app = &app;
    std::string args = cmd ? cmd : ""; size_t sp = args.find("--screenshots"), ql = args.find("--quicklook");
    if (size_t pc = args.find("--perfcheck"); pc != std::string::npos) { app.perfCheck = true; args = "--quicklook" + args.substr(pc + 11); ql = 0; }
    if (ql != std::string::npos) { app.quickLook = true; args = "--screenshots" + args.substr(ql + 11); sp = 0; }   // (a quick look: a few small pictures, checked)
    if (sp != std::string::npos) {   // draw the demo scene from a few places, save PNGs, quit
        std::string dir = args.substr(sp + 13); while (!dir.empty() && dir[0] == ' ') dir.erase(0, 1); if (dir.empty()) dir = app.quickLook ? "quicklook" : "screenshots";
        std::error_code ec; fs::create_directories(dir, ec); app.shotDir = fs::absolute(dir).string(); g_shotLog = app.shotDir + "/log.txt";
        std::ofstream(g_shotLog, std::ios::trunc).close();
    }
    if (const size_t dt = args.find("--drivertest "); dt != std::string::npos) {   // (the driver test goes on: which round, the project - its path as Windows has it)
        const std::wstring w = GetCommandLineW(); const size_t at = w.find(L"--drivertest ") + 13; app.driverVariant = (int)(w[at] - L'0'); if (at + 2 < w.size()) app.drvDir = fs::path(w.substr(at + 2)).u8string();
    }
    logName("Main"); { const std::string at = app.shotDir.empty() ? ExeDir() + "logs" : app.shotDir + "/logs"; if (!mc::logOpen(at)) { char t[MAX_PATH] = {}; GetTempPathA(MAX_PATH, t); mc::logOpen(std::string(t) + "PRIMEngine logs"); } LogI(ReportHead("starts") + (args.empty() ? std::string() : ", with: " + args)); if (!mc::logLastEnded()) LogW("The last run did not end properly: it crashed, or was ended from outside"); }
    if (app.shotDir.empty()) app.DetectBuiltGame();   // a .pak next to it (or in it): this is a built game - straight into it, no editor
    WNDCLASSA wc{}; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.lpszClassName = "PRIMEngineWnd"; RegisterClassA(&wc);
    RECT rc{ 0, 0, app.shotDir.empty() ? 1600 : app.quickLook ? 640 : 1280, app.shotDir.empty() ? 900 : app.quickLook ? 360 : 720 }; if (app.perfCheck && !getenv("GITHUB_ACTIONS")) { rc.right = 1920; rc.bottom = 1080; }   // (a real PC: full size)
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    app.hwnd = CreateWindowA(wc.lpszClassName, App::kEngineName, WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, hi, nullptr);
    RECT cr; GetClientRect(app.hwnd, &cr); app.cw = std::max<int>(2, cr.right); app.ch = std::max<int>(2, cr.bottom);
    if (app.shotDir.empty()) ClearCardCacheIfAsked();
    app.Init(); app.LogStart();
    g_crashDir = app.shotDir;   // (the quick look's folder: its crash report goes there too)
    if (!app.shotDir.empty()) { int code = 0; if (app.perfCheck) code = app.RunPerfCheck(); else if (app.quickLook) code = app.RunQuickLook(); else app.RunScreenshots(); app.ShutdownAudio(); app.FreeDrawLists(); ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(); mc::logClose("Done"); return code; }
    LogI("Memory after the start: " + MemoryLine()); app.cardCache = FindCardCache();
    if (!app.cardCache.name.empty()) { char b[200]; snprintf(b, sizeof b, "The driver's saved shaders for this program: %.0f MB (%s)", app.cardCache.mb, app.cardCache.name.c_str()); if (app.cardCache.mb > 4000) LogW(std::string(b) + ": old ones pile up, the start gets slow. The Log window has a button to clear them"); else LogI(b); }
    GiveBackMemory(); app.DriverTestResume();
    HangStart();
    auto last = std::chrono::steady_clock::now();
    for (bool run = true; run;) {
        HangBeat();
        if (!app.PumpMessages()) break;
        auto now = std::chrono::steady_clock::now(); double dt = std::chrono::duration<double>(now - last).count(); last = now;
        app.asleep = IsIconic(app.hwnd) != 0; app.Frame(std::min(dt, 0.1));
        if (!app.bench.on && !app.bench.loading && (app.asleep || GetForegroundWindow() != app.hwnd)) {   // another program is in front: 30 pictures a second (minimised: 15). VSync doesn't hold a window nobody sees, and the card belongs to the others now
            const double want = app.asleep ? 1 / 15.0 : 1 / 30.0, used = std::chrono::duration<double>(std::chrono::steady_clock::now() - now).count(); app.RestFor(want - used);
        }
    }
    LogI("Closing"); HangAfter(60000);   // (closing: saving a big world may take a moment)
    app.PadShutdown();
    if (app.world) app.SaveWorld();
    app.ShutdownAudio();   // (the sounds stopped before they are freed: closing used to crash in XAudio now and then)
    app.workers.reset();
    app.FreeDrawLists(); ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(); mc::logClose("Closed");
    if (!app.nextStart.empty()) {   // (the driver test: the next round)
        wchar_t exe[MAX_PATH] = {}; GetModuleFileNameW(nullptr, exe, MAX_PATH); std::wstring line = L"\"" + std::wstring(exe) + L"\" " + app.nextStart; STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
        if (CreateProcessW(exe, line.data(), nullptr, nullptr, FALSE, 0, nullptr, fs::path(exe).parent_path().c_str(), &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    }
    return 0;
}
