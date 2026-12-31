// app_log.cpp : part of App (app.h) - what goes into the running log (logfile.h) from the main loop: the PC and the settings at the start, whatever changes
// (screens, windows, questions, loading), slow frames and what took the time in them, a line every ten seconds; the Log window.
#include "app.h"
#include <psapi.h>
#include <fstream>

static std::string RegText(HKEY root, const char* key, const char* name) { char b[512] = {}; DWORD n = sizeof b - 1; return RegGetValueA(root, key, name, RRF_RT_REG_SZ, nullptr, b, &n) == ERROR_SUCCESS ? std::string(b) : std::string("?"); }
void App::LogStart() {
        const char* nt = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"; MEMORYSTATUSEX ms{}; ms.dwLength = sizeof ms; GlobalMemoryStatusEx(&ms); char b[700];
        snprintf(b, sizeof b, "Windows: %s, build %s; processor: %s, %u threads; memory: %.1f GB, %.1f GB free", RegText(HKEY_LOCAL_MACHINE, nt, "ProductName").c_str(), RegText(HKEY_LOCAL_MACHINE, nt, "CurrentBuildNumber").c_str(), RegText(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString").c_str(), std::thread::hardware_concurrency(), ms.ullTotalPhys / 1073741824.0, ms.ullAvailPhys / 1073741824.0); LogI(b);
        ComPtr<IDXGIDevice> dx; ComPtr<IDXGIAdapter> ad; if (SUCCEEDED(dev.As(&dx)) && SUCCEEDED(dx->GetAdapter(&ad))) { DXGI_ADAPTER_DESC d{}; ad->GetDesc(&d); LARGE_INTEGER v{}; ad->CheckInterfaceSupport(__uuidof(IDXGIDevice), &v); const std::string nm = fs::path(d.Description).u8string(); snprintf(b, sizeof b, "Graphics card: %s, %.1f GB, driver %u.%u.%u.%u, drawing with %s", nm.c_str(), d.DedicatedVideoMemory / 1073741824.0, HIWORD(v.HighPart), LOWORD(v.HighPart), HIWORD(v.LowPart), LOWORD(v.LowPart), driverName.empty() ? "it" : driverName.c_str()); LogI(b); }
        DEVMODEA dm{}; dm.dmSize = sizeof dm; EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm); snprintf(b, sizeof b, "Screen: %lux%lu at %lu Hz, %d screens; window %dx%d; tearing %s; sound %s; controller part %s", dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency, GetSystemMetrics(SM_CMONITORS), cw, ch, tearing ? "allowed" : "not allowed", audioOk ? "on" : "off", padOk ? "on" : "off"); LogI(b); LogSettings();
    }
void App::LogSettings() {
        std::ifstream f(settingsPath); std::string l, s; while (std::getline(f, l)) { if (l.rfind("key ", 0) == 0 || l.rfind("pad", 0) == 0 || l.empty()) continue; if (l.back() == '\r') l.pop_back(); s += (s.empty() ? "" : ", ") + l; } if (!s.empty()) LogD("Settings: " + s);
    }

// whatever is different from the frame before gets a line
void App::StateWatch() {
        struct Was { int screen = -1, play = 0, paused = 0, caught = 0, menu = 0, options = 0, title = 0, talk = 0, scene = 0, load = 0, zone = 0, front = 1, tiny = 0, w = 0, h = 0, shadow = -1, vsync = -1, day = -1, dead = 0, fly = 0, bench = 0; std::string q, world; double loadAt = 0; }; static Was o;
        auto flag = [&](int& was, int now, const char* on, const char* off) { if (was == now) return false; was = now; LogI(now ? on : off); return true; };
        if (o.screen != (int)screen) { o.screen = (int)screen; LogI(screen == Screen::Game ? "Now in a project" : "Now in the project list"); }
        const std::string w = CurrentWorld(); if (w != o.world) { o.world = w; LogI(w.empty() ? "No world open" : "World: " + w + ", " + std::to_string(objects.size()) + " objects"); }
        flag(o.front, GetForegroundWindow() == hwnd, "The window is in front", "Another window is in front"); flag(o.tiny, asleep, "Minimised", "No longer minimised"); flag(o.title, titleOn, "Title screen", "Title screen left"); flag(o.play, playMode, "Playing", "Play stopped: the editor"); flag(o.paused, paused, "Paused", "Goes on"); flag(o.menu, menuOn, "Game menu opened", "Game menu closed"); flag(o.options, optOn, "Options opened", "Options closed"); flag(o.talk, talk.on, "Talking", "Talking ended"); flag(o.scene, SceneOn(), "A boss's scene begins", "The boss's scene is over"); flag(o.dead, playMode && play.dead(), "The hero fell", "The hero is back"); flag(o.bench, bench.on, "Benchmark runs", "Benchmark over"); flag(o.zone, zoneRun.stage != ZoneRun::None, "Through a loading zone", "Out of the loading zone");
        if (o.load != (int)loadingOn) { o.load = loadingOn; if (loadingOn) { o.loadAt = uiClock; LogI("Loading ..."); } else { char b[96]; snprintf(b, sizeof b, "Loaded after %.1f s: %zu chunks", uiClock - o.loadAt, gpu.size()); LogI(b); } }
        if (o.caught != (int)captured) { o.caught = captured; LogD(captured ? "The mouse is caught" : "The mouse is free"); }
        const ImGuiWindow* top = ImGui::GetTopMostPopupModal(); const std::string q = top ? top->Name : ""; if (q != o.q) { o.q = q; LogI(q.empty() ? "The question is closed" : "A question is open: " + q); }
        if (o.w != cw || o.h != ch) { o.w = cw; o.h = ch; LogI("The window is " + std::to_string(cw) + "x" + std::to_string(ch)); }
        if (o.shadow != shadowSize && screen == Screen::Game) { o.shadow = shadowSize; LogD("Sun shadow maps: " + std::to_string(shadowSize)); } if (o.vsync != (int)settings.vsync) { o.vsync = settings.vsync; LogD(settings.vsync ? "VSync on" : "VSync off"); } if (o.day != (int)settings.dayCycle) { o.day = settings.dayCycle; LogD(settings.dayCycle ? "The sun moves, a day in " + std::to_string((int)settings.dayMinutes) + " minutes" : "The sun stands still"); }
    }

std::string App::FrameSteps(size_t most) const {   // what took the time in this frame, the longest first
        std::map<std::string, double> by; for (size_t i = 0; i + 1 < frameMarks.size(); i++) if (frameMarks[i].first) by[frameMarks[i].first] += std::chrono::duration<double, std::milli>(frameMarks[i + 1].second - frameMarks[i].second).count();
        std::vector<std::pair<double, std::string>> v; for (auto& kv : by) if (kv.second >= 1) v.push_back({ kv.second, kv.first }); std::sort(v.rbegin(), v.rend()); std::string s; char b[160]; for (size_t i = 0; i < v.size() && i < most; i++) { snprintf(b, sizeof b, "%s%.0f ms %s", i ? ", " : "", v[i].first, v[i].second.c_str()); s += b; } return s;
    }
void App::FrameLog(std::chrono::steady_clock::time_point began) {   // at the end of each frame
        const auto now = std::chrono::steady_clock::now(); const double ms = std::chrono::duration<double, std::milli>(now - began).count(), gap = logFrameEnd.time_since_epoch().count() ? std::chrono::duration<double, std::milli>(began - logFrameEnd).count() : 0; logFrameEnd = now; char b[400];
        const bool front = GetForegroundWindow() == hwnd && !asleep; logFrames++; if (front) logWorst = std::max(logWorst, ms + gap); logSum += ms + gap;
        if (uiClock - optAt > 1 || uiClock < optAt) {   // an option changed: its name, from what to what
            optAt = uiClock; std::map<std::string, std::string> is; for (const OptionDef& d : optionDefs()) if (d.type == OptType::Slider || d.type == OptType::Toggle || d.type == OptType::Choice) is[d.key] = optionText(settings, d);
            if (!optWas.empty() && !bench.on && !bench.loading) for (auto& kv : is) if (auto o = optWas.find(kv.first); o != optWas.end() && o->second != kv.second && kv.first != "time_of_day") LogI("Option: " + kv.first + " " + o->second + " -> " + kv.second); optWas = std::move(is);
        }
        // a slow one: named at once, but not every one of a slow stretch
        const double most = loadingOn || bench.loading ? 1500 : 90; if (gap > 150 && front) { snprintf(b, sizeof b, "%.0f ms between two frames (Windows' messages, or the PC slept)", gap); LogW(b); }
        if (ms > most) { if (uiClock - logSlowAt > 0.7 || ms > 400) { const std::string more = logSlowMore ? " (and " + std::to_string(logSlowMore) + " more slow ones since the last line)" : ""; snprintf(b, sizeof b, "Slow frame: %.0f ms: ", ms); const std::string s = b + FrameSteps(6) + more; if (ms > 250) LogW(s); else LogD(s); logSlowAt = uiClock; logSlowMore = 0; } else logSlowMore++; }
        if (logTenAt.time_since_epoch().count() == 0) logTenAt = now; const double sec = std::chrono::duration<double>(now - logTenAt).count(); logCard = sec > 8.5; if (sec < 10) return;
        PROCESS_MEMORY_COUNTERS pm{}; pm.cb = sizeof pm; K32GetProcessMemoryInfo(GetCurrentProcess(), &pm, sizeof pm); unsigned long long card = 0; { ComPtr<IDXGIDevice> dx; ComPtr<IDXGIAdapter> ad; ComPtr<IDXGIAdapter3> a3; DXGI_QUERY_VIDEO_MEMORY_INFO vi{}; if (SUCCEEDED(dev.As(&dx)) && SUCCEEDED(dx->GetAdapter(&ad)) && SUCCEEDED(ad.As(&a3)) && SUCCEEDED(a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &vi))) card = vi.CurrentUsage; }
        const V3 p = playMode ? player.feet : camPos; snprintf(b, sizeof b, "%.0f fps, slowest %.0f ms; memory %.0f MB, card %.0f MB; %zu chunks, %zu objects, %zu sounds; sun maps %d whole, %d in slices; heard %u keys, %u clicks, %u mouse moves, the slowest %u ms late; at %.0f %.0f %.0f%s; the card works %.1f ms on a picture", logFrames / sec, logWorst, pm.WorkingSetSize / 1048576.0, card / 1048576.0, gpu.size(), objects.size(), voices.size(), sunWhole - logSunWhole, sunSwaps - logSunSwaps, heard.keys, heard.clicks, heard.raw + heard.moves, heard.late, p.x, p.y, p.z, front ? "" : " (in the background)", gpuT.total); heard.keys = heard.clicks = heard.raw = heard.moves = heard.late = heard.rawWas = 0;
        LogD(b); if (front && gpuT.total > 0.1) {   // where the card's time goes: its slowest steps
            std::vector<std::pair<double, std::string>> v; for (auto& kv : gpuT.ms) if (kv.second >= 0.15) v.push_back({ kv.second, kv.first }); std::sort(v.rbegin(), v.rend()); std::string s; for (size_t i = 0; i < v.size() && i < 9; i++) { char t[24]; snprintf(t, sizeof t, "%.1f ", v[i].first); s += (i ? ", " : "") + (t + v[i].second); } if (!s.empty()) LogD("The card, ms: " + s);
        }
        logSunWhole = sunWhole; logSunSwaps = sunSwaps; logTenAt = now; logFrames = 0; logWorst = 0; logSum = 0;
    }

void App::LogWindow() {
        if (!logWin) return; const float ui = settings.uiScale; ImGui::SetNextWindowSize(ImVec2(980 * ui, 460 * ui), ImGuiCond_FirstUseEver); if (!ImGui::Begin("Log", &logWin)) { ImGui::End(); return; }
        ImGui::Checkbox("Small things too", &logAll); ImGui::SameLine(); ImGui::SetNextItemWidth(220 * ui); ImGui::InputTextWithHint("##lf", "Find", &logFind); ImGui::SameLine(); if (ImGui::Button("Show the files")) ShellExecuteW(nullptr, L"open", fs::u8path(logPath()).parent_path().wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL); ImGui::SameLine(); ImGui::TextDisabled("logs/latest.log, written while it runs");
        if (cardCache.mb > 1000) {   // the driver's saved shaders: old ones of every build pile up
            ImGui::Text("The graphics driver keeps %.1f GB of ready made shaders for this program.", cardCache.mb / 1024); ImGui::SameLine();
            if (ImGui::Checkbox("Clear them at the next start", &cardCacheClear)) { const fs::path ask = fs::u8path(ExeDir() + "logs/clear_shaders.txt"); if (cardCacheClear) std::ofstream(ask) << cardCache.name << "\n"; else { std::error_code e; fs::remove(ask, e); } }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The next start takes longer and the first minutes may stutter, then everything is ready again.");
        }
        std::vector<LogEntry> got; logSeen = logTail(got, logSeen); for (LogEntry& e : got) logLines.push_back(std::move(e)); while (logLines.size() > 4000) logLines.pop_front();
        ImGui::BeginChild("##ll", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar); const std::string find = Lower(logFind);
        for (const LogEntry& e : logLines) { if (e.level == LogLevel::Debug && !logAll) continue; if (!find.empty() && Lower(e.text).find(find) == std::string::npos) continue; ImGui::PushStyleColor(ImGuiCol_Text, e.level == LogLevel::Error ? ImVec4(1, 0.4f, 0.35f, 1) : e.level == LogLevel::Warn ? ImVec4(1, 0.8f, 0.35f, 1) : e.level == LogLevel::Debug ? ImVec4(0.6f, 0.6f, 0.62f, 1) : ImVec4(0.88f, 0.88f, 0.88f, 1)); ImGui::TextUnformatted(e.text.c_str()); ImGui::PopStyleColor(); }
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4) ImGui::SetScrollHereY(1); ImGui::EndChild(); ImGui::End();
    }

// what the window's picture path says: a frozen screen while the game goes on shows nowhere else
void App::PresentWatch(HRESULT got) {
        if (got != presentWas) { char b[200]; snprintf(b, sizeof b, "Showing the picture: 0x%08X%s", (unsigned)got, got == S_OK ? " (fine)" : got == DXGI_STATUS_OCCLUDED ? " (Windows says nobody can see the window)" : got == DXGI_STATUS_MODE_CHANGED ? " (the screen's mode changed)" : ""); presentWas = got; if (FAILED(got)) LogE(b); else LogI(b); }
    }

// ---------------------------------------------------------------- who has the screen: another window in front, or lying over ours and taking the clicks
std::string App::WhoseWindow(HWND w) const {
        if (!w) return "nobody"; DWORD pid = 0; GetWindowThreadProcessId(w, &pid); std::string exe = "?"; if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { wchar_t path[MAX_PATH] = {}; DWORD n = MAX_PATH; if (QueryFullProcessImageNameW(p, 0, path, &n)) exe = fs::path(path).filename().u8string(); CloseHandle(p); }
        char cls[128] = {}; GetClassNameA(w, cls, sizeof cls); RECT r{}; GetWindowRect(w, &r); const LONG_PTR ex = GetWindowLongPtrA(w, GWL_EXSTYLE); char b[420]; snprintf(b, sizeof b, "%s, window class \"%s\", at %ld,%ld %ldx%ld%s%s%s", exe.c_str(), cls, r.left, r.top, r.right - r.left, r.bottom - r.top, ex & WS_EX_TOPMOST ? ", always on top" : "", ex & WS_EX_LAYERED ? ", can be see-through" : "", ex & WS_EX_TRANSPARENT ? ", lets clicks through" : ""); return b;   // (not its title: that is nobody's business)
    }
void App::CoverWatch() {
        if (!shotDir.empty()) return; const HWND front = GetForegroundWindow(); if (front != frontWas) { frontWas = front; LogI(front == hwnd ? "In front now: this window" : "In front now: " + WhoseWindow(front)); }
        if (uiClock - coverAt < 0.25 && uiClock >= coverAt) return; coverAt = uiClock; const bool hung = IsHungAppWindow(hwnd) != 0; if (hung != hungWas) { hungWas = hung; if (hung) { char b[160]; const DWORD qs = GetQueueStatus(QS_ALLINPUT); snprintf(b, sizeof b, "WINDOWS THINKS THIS WINDOW IS DEAD, though the engine runs (messages waiting: new 0x%04X, all 0x%04X)", LOWORD(qs), HIWORD(qs)); LogE(b); } else LogI("Windows sees that the window answers again"); }
        POINT p{}; HWND over = nullptr; RECT c{}; if (!asleep && GetCursorPos(&p) && GetClientRect(hwnd, &c)) { POINT q = p; ScreenToClient(hwnd, &q); if (PtInRect(&c, q)) over = GetAncestor(WindowFromPoint(p), GA_ROOT); }
        if (over == hwnd) over = nullptr; if (over == coverWas) return; coverWas = over; if (over) LogW("ANOTHER WINDOW LIES OVER THIS ONE where the mouse is, it gets the clicks: " + WhoseWindow(over)); else LogI("Nothing lies over the window where the mouse is");
    }

// ---------------------------------------------------------------- the keys and the mouse: what is really pressed, what the window hears of it, what the engine makes of it.
// When it doesn't react although the picture goes on, one of the three is where it stops - each has its own line
void App::Hear(UINT m, WPARAM w, LPARAM l) {   // (every message the window gets)
        int vk = 0; switch (m) { case WM_KEYDOWN: case WM_SYSKEYDOWN: vk = (int)(w & 255); if (l & (1 << 30)) { static int odd = 0; if (GetAsyncKeyState(vk) & 0x8000) odd = 0; else odd++;   // (one or two: just let go) 
            if (odd > 5 && uiClock - heard.saidAt[0] > 5) { heard.saidAt[0] = uiClock; LogW("INPUT: the window hears a held key (" + KeyLabel(vk) + "), but asked directly Windows says nothing is pressed: walking and building ask directly"); } return; } heard.keys++; break;
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: vk = VK_LBUTTON; heard.clicks++; break; case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: vk = VK_RBUTTON; heard.clicks++; break; case WM_INPUT: heard.raw++; break; case WM_MOUSEMOVE: heard.moves++; break; default: return; }
        if (vk) heard.told[vk] = true; const DWORD age = GetTickCount() - (DWORD)GetMessageTime(); if (age < 600000) { heard.late = std::max(heard.late, (unsigned)age); if (age > 250 && uiClock - heard.saidAt[1] > 2) { heard.saidAt[1] = uiClock; LogW("INPUT: a key or mouse message came " + std::to_string(age) + " ms late"); } }
    }
void App::HearWatch() {   // (once a frame)
        if (!shotDir.empty() || bench.on) return; Heard& h = heard; const bool front = GetForegroundWindow() == hwnd && !asleep, swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0; auto say = [&](int which, double every, const std::string& s, bool state) { if (uiClock - h.saidAt[which] < every && h.saidAt[which] > 0) return; h.saidAt[which] = uiClock; LogE("INPUT: " + s + (state ? "\n" + InputState() + "  more: item list " + std::to_string(inventory) + ", shapes " + std::to_string(shapeMenu) + ", brush " + std::to_string(brushMenu) + ", waiting " + std::to_string(Frozen()) + ", handle dragged " + std::to_string(gizDrag) + ", tools " + std::to_string(toolMode) : std::string())); };
        if (!front) { for (int i = 0; i < 256; i++) { h.wait[i] = 0; h.was[i] = true; } h.deafT = h.stillT = h.rawT = 0; h.inVain = 0; return; }
        POINT p{}; GetCursorPos(&p); RECT c{}; GetClientRect(hwnd, &c); POINT q = p; ScreenToClient(hwnd, &q); const bool over = PtInRect(&c, q) && GetAncestor(WindowFromPoint(p), GA_ROOT) == hwnd;
        const int look[] = { VK_LBUTTON, VK_RBUTTON, 'W', 'A', 'S', 'D', 'E', 'Q', VK_SPACE, VK_ESCAPE }; bool walk = false;
        for (int vk : look) {   // 1. pressed, but the window is never told
            const bool mouse = vk <= VK_RBUTTON, now = (GetAsyncKeyState(vk) & 0x8000) != 0; if (vk >= 'A' && vk <= 'Z' && vk != 'E' && vk != 'Q' && now) walk = true;
            if (now && !h.was[vk] && !(mouse && (swapped || !over))) { if (!h.told[vk]) h.wait[vk] = 0.001f; if (vk == VK_LBUTTON && !captured && !titleOn && !optOn && !menuOn && !talk.on && !(playMode && paused)) h.clickAt = uiClock; } h.was[vk] = now;
            if (h.told[vk]) { h.told[vk] = false; h.wait[vk] = 0; } else if (h.wait[vk] > 0 && (h.wait[vk] += (float)frameDt) > 0.3f) { h.wait[vk] = 0; const HWND f = GetFocus(); say(2, 1, std::string(mouse ? "a mouse button" : "the key " + KeyLabel(vk)) + " was pressed, but this window was never told. The keys go to " + (f == hwnd ? "this window" : f ? WhoseWindow(f) : "no window of this program"), false); }
        }
        const bool text = ImGui::GetIO().WantTextInput;   // 2. told, but the engine makes nothing of it
        if (walk && !text && !Playing() && !paused && !menuOn && !talk.on) { if ((h.deafT += frameDt) > 0.8) { say(3, 8, "walking keys are held, but the engine isn't playing right now", true); h.deafT = 0; } } else h.deafT = 0;
        const V3 at = player.feet; if (walk && Playing() && !text && !SceneOn() && !zoneRun.stage && !play.dead() && length(at - h.at) < 1e-6) { if ((h.stillT += frameDt) > 1.2) { say(4, 8, "walking keys are held and the engine is playing, but he doesn't move (a wall, or something holds him)", true); h.stillT = 0; } } else h.stillT = 0; h.at = at;
        if (h.clickAt > 0 && uiClock - h.clickAt > 0.35) { h.clickAt = -9; if (captured || ImGui::GetCurrentContext()->ActiveId) h.inVain = 0; else if (const ImGuiWindow* w = ImGui::GetCurrentContext()->HoveredWindow; !w || !strncmp(w->Name, "Viewport", 8)) { if (++h.inVain >= 2) { say(5, 3, "clicks into the picture catch nothing", true); h.inVain = 0; } } }
        if (captured) {   // 3. the mouse moves, but the looking around hears nothing
            if (h.raw == h.rawWas && (std::abs(p.x - h.cur.x) + std::abs(p.y - h.cur.y)) > 0) { if ((h.rawT += frameDt) > 0.25) { h.rawT = 0; UINT n = 0; GetRegisteredRawInputDevices(nullptr, &n, sizeof(RAWINPUTDEVICE)); std::vector<RAWINPUTDEVICE> v(n ? n : 1); std::string who = "nobody"; if (n && GetRegisteredRawInputDevices(v.data(), &n, sizeof(RAWINPUTDEVICE)) != (UINT)-1) for (UINT i = 0; i < n; i++) if (v[i].usUsagePage == 1 && v[i].usUsage == 2) who = v[i].hwndTarget == hwnd ? "this window" : v[i].hwndTarget ? WhoseWindow(v[i].hwndTarget) : "whoever has the keys"; RAWINPUTDEVICE rid{ 0x01, 0x02, 0, hwnd }; RegisterRawInputDevices(&rid, 1, sizeof rid); say(6, 1, "the mouse moves, but the looking around hears nothing. Its news went to: " + who + ". Asked for again", false); } }
            else if (h.raw != h.rawWas) h.rawT = 0;
        } else h.rawT = 0;
        h.cur = p; h.rawWas = h.raw;
    }
