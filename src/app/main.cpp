#include "app.h"
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

// a crash: what and where (function, file and line) into crash.txt next to the program - and the quick look's folder - so a crash on
// any PC says where it happened. (Release builds carry their symbols in PRIMEngine.pdb next to the .exe; without it: module + offset)
static std::string g_crashDir;
static LONG WINAPI CrashReport(EXCEPTION_POINTERS* ep) {
    static volatile LONG once = 0; if (InterlockedExchange(&once, 1)) return EXCEPTION_EXECUTE_HANDLER;
    std::vector<std::string> paths;
    { char exe[MAX_PATH]; if (GetModuleFileNameA(nullptr, exe, MAX_PATH)) { std::string e(exe); size_t s = e.find_last_of("\\/"); paths.push_back((s == std::string::npos ? std::string() : e.substr(0, s + 1)) + "crash.txt"); } }
    if (!g_crashDir.empty()) paths.push_back(g_crashDir + "/crash.txt");
    std::string r; char b[1024];
    const EXCEPTION_RECORD* er = ep->ExceptionRecord;
    snprintf(b, sizeof b, "PRIMEngine crashed (build %s): exception 0x%08lX at %p\n", PRIM_BUILD, (unsigned long)er->ExceptionCode, er->ExceptionAddress); r += b;
    if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2) {
        snprintf(b, sizeof b, "  (%s address %p)\n", er->ExceptionInformation[0] == 0 ? "reading" : er->ExceptionInformation[0] == 1 ? "writing" : "running", (void*)er->ExceptionInformation[1]); r += b;
    }
    HANDLE proc = GetCurrentProcess(), th = GetCurrentThread();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS); SymInitialize(proc, nullptr, TRUE);
    CONTEXT ctx = *ep->ContextRecord; STACKFRAME64 sf{};
    sf.AddrPC.Offset = ctx.Rip; sf.AddrPC.Mode = AddrModeFlat; sf.AddrFrame.Offset = ctx.Rbp; sf.AddrFrame.Mode = AddrModeFlat; sf.AddrStack.Offset = ctx.Rsp; sf.AddrStack.Mode = AddrModeFlat;
    for (int i = 0; i < 48; i++) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, th, &sf, &ctx, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) break;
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
    for (const std::string& p : paths) if (FILE* f = fopen(p.c_str(), "a")) { fputs(r.c_str(), f); fclose(f); }
    fputs(r.c_str(), stderr);
    return EXCEPTION_EXECUTE_HANDLER;
}


static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
    App* a = g_app;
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
    case WM_CLOSE: if (a && a->world) { a->SaveJourney(nullptr); a->SaveWorld(); } DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR cmd, int) {
    SetUnhandledExceptionFilter(CrashReport);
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
    auto last = std::chrono::steady_clock::now();
    for (bool run = true; run;) {
        MSG msg; while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { if (msg.message == WM_QUIT) run = false; TranslateMessage(&msg); DispatchMessageA(&msg); }
        if (!run) break;
        auto now = std::chrono::steady_clock::now(); double dt = std::chrono::duration<double>(now - last).count(); last = now;
        app.Frame(std::min(dt, 0.1));
    }
    app.PadShutdown();
    if (app.world) app.SaveWorld();
    app.ShutdownAudio();   // (the sounds stopped before they are freed: closing used to crash in XAudio now and then)
    app.workers.reset();
    app.FreeDrawLists(); ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext();
    return 0;
}
