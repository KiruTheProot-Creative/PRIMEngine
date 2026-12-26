#include "app.h"
#include <dbghelp.h>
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
    g_stackN = 0; WriteReport("crash.txt", r + StackText(*ep->ContextRecord, GetCurrentThread()));
    return EXCEPTION_EXECUTE_HANDLER;
}
// the ways a program ends that never reach CrashReport: an error nobody caught, a wrong call into the C library
static void Aborted(const char* why) {
    if (!InterlockedExchange(&g_crashed, 1)) { CONTEXT c; RtlCaptureContext(&c); g_stackN = 0; WriteReport("crash.txt", ReportHead("crashed") + ": " + why + "\n" + StackText(c, GetCurrentThread())); }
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
static void HangWatch(HANDLE mainThread) {
    g_stackCopy.resize(512 * 1024); unsigned long long told = 0; int n = 0; bool tellEnd = false;
    for (;;) {
        Sleep(60); const unsigned long long beat = g_beat, now = GetTickCount64(), keenAt = g_keen; const bool keen = keenAt && now >= keenAt && now - keenAt < 4000 && g_hangMs <= 5000; const unsigned long long most = keen ? std::min(300, (int)g_hangMs) : (int)g_hangMs; if (!beat || g_crashed) continue;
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
    HANDLE h = nullptr; DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS); if (h) std::thread(HangWatch, h).detach();
}


static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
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

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR cmd, int) {
    SetUnhandledExceptionFilter(CrashReport); std::set_terminate(OnTerminate); _set_invalid_parameter_handler(BadCall); _set_purecall_handler(PureCall);
    SetProcessDPIAware();
    App app; g_app = &app;
    std::string args = cmd ? cmd : ""; size_t sp = args.find("--screenshots"), ql = args.find("--quicklook");
    if (size_t pc = args.find("--perfcheck"); pc != std::string::npos) { app.perfCheck = true; args = "--quicklook" + args.substr(pc + 11); ql = 0; }
    if (ql != std::string::npos) { app.quickLook = true; args = "--screenshots" + args.substr(ql + 11); sp = 0; }   // (a quick look: a few small pictures, checked)
    if (sp != std::string::npos) {   // draw the demo scene from a few places, save PNGs, quit
        std::string dir = args.substr(sp + 13); while (!dir.empty() && dir[0] == ' ') dir.erase(0, 1); if (dir.empty()) dir = app.quickLook ? "quicklook" : "screenshots";
        std::error_code ec; fs::create_directories(dir, ec); app.shotDir = fs::absolute(dir).string(); g_shotLog = app.shotDir + "/log.txt";
        std::ofstream(g_shotLog, std::ios::trunc).close();
    }
    if (app.shotDir.empty()) app.DetectBuiltGame();   // a .pak next to it (or in it): this is a built game - straight into it, no editor
    WNDCLASSA wc{}; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.lpszClassName = "PRIMEngineWnd"; RegisterClassA(&wc);
    RECT rc{ 0, 0, app.shotDir.empty() ? 1600 : app.quickLook ? 640 : 1280, app.shotDir.empty() ? 900 : app.quickLook ? 360 : 720 }; if (app.perfCheck && !getenv("GITHUB_ACTIONS")) { rc.right = 1920; rc.bottom = 1080; }   // (a real PC: full size)
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    app.hwnd = CreateWindowA(wc.lpszClassName, App::kEngineName, WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, hi, nullptr);
    RECT cr; GetClientRect(app.hwnd, &cr); app.cw = std::max<int>(2, cr.right); app.ch = std::max<int>(2, cr.bottom);
    app.Init();
    g_crashDir = app.shotDir;   // (the quick look's folder: its crash report goes there too)
    if (!app.shotDir.empty()) { int code = 0; if (app.perfCheck) code = app.RunPerfCheck(); else if (app.quickLook) code = app.RunQuickLook(); else app.RunScreenshots(); app.ShutdownAudio(); app.FreeDrawLists(); ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(); return code; }
    HangStart();
    auto last = std::chrono::steady_clock::now();
    for (bool run = true; run;) {
        HangBeat();
        MSG msg; while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { if (msg.message == WM_QUIT) run = false; TranslateMessage(&msg); DispatchMessageA(&msg); }
        if (!run) break;
        auto now = std::chrono::steady_clock::now(); double dt = std::chrono::duration<double>(now - last).count(); last = now;
        app.asleep = IsIconic(app.hwnd) != 0; app.Frame(std::min(dt, 0.1));
        if (!app.bench.on && !app.bench.loading && (app.asleep || GetForegroundWindow() != app.hwnd)) {   // another program is in front: 30 pictures a second (minimised: 15). VSync doesn't hold a window nobody sees, and the card belongs to the others now
            const double want = app.asleep ? 1 / 15.0 : 1 / 30.0, used = std::chrono::duration<double>(std::chrono::steady_clock::now() - now).count(); if (used < want) Sleep((DWORD)((want - used) * 1000));
        }
    }
    HangAfter(60000);   // (closing: saving a big world may take a moment)
    app.PadShutdown();
    if (app.world) app.SaveWorld();
    app.ShutdownAudio();   // (the sounds stopped before they are freed: closing used to crash in XAudio now and then)
    app.workers.reset();
    app.FreeDrawLists(); ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext();
    return 0;
}
