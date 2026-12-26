// app_log.cpp : part of App (app.h) - what goes into the running log (logfile.h) from the main loop: the PC and the settings at the start, whatever changes
// (screens, windows, questions, loading), slow frames and what took the time in them, a line every ten seconds; the Log window.
#include "app.h"
#include <psapi.h>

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
        // a slow one: named at once, but not every one of a slow stretch
        const double most = loadingOn || bench.loading ? 1500 : 90; if (gap > 150 && front) { snprintf(b, sizeof b, "%.0f ms between two frames (Windows' messages, or the PC slept)", gap); LogW(b); }
        if (ms > most) { if (uiClock - logSlowAt > 0.7 || ms > 400) { const std::string more = logSlowMore ? " (and " + std::to_string(logSlowMore) + " more slow ones since the last line)" : ""; snprintf(b, sizeof b, "Slow frame: %.0f ms: ", ms); const std::string s = b + FrameSteps(6) + more; if (ms > 250) LogW(s); else LogD(s); logSlowAt = uiClock; logSlowMore = 0; } else logSlowMore++; }
        if (logTenAt.time_since_epoch().count() == 0) logTenAt = now; const double sec = std::chrono::duration<double>(now - logTenAt).count(); if (sec < 10) return;
        PROCESS_MEMORY_COUNTERS pm{}; pm.cb = sizeof pm; K32GetProcessMemoryInfo(GetCurrentProcess(), &pm, sizeof pm); unsigned long long card = 0; { ComPtr<IDXGIDevice> dx; ComPtr<IDXGIAdapter> ad; ComPtr<IDXGIAdapter3> a3; DXGI_QUERY_VIDEO_MEMORY_INFO vi{}; if (SUCCEEDED(dev.As(&dx)) && SUCCEEDED(dx->GetAdapter(&ad)) && SUCCEEDED(ad.As(&a3)) && SUCCEEDED(a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &vi))) card = vi.CurrentUsage; }
        const V3 p = playMode ? player.feet : camPos; snprintf(b, sizeof b, "%.0f fps, slowest %.0f ms; memory %.0f MB, card %.0f MB; %zu chunks, %zu objects, %zu sounds; sun maps %d whole, %d in slices; at %.0f %.0f %.0f%s", logFrames / sec, logWorst, pm.WorkingSetSize / 1048576.0, card / 1048576.0, gpu.size(), objects.size(), voices.size(), sunWhole - logSunWhole, sunSwaps - logSunSwaps, p.x, p.y, p.z, front ? "" : " (in the background)");
        LogD(b); logSunWhole = sunWhole; logSunSwaps = sunSwaps; logTenAt = now; logFrames = 0; logWorst = 0; logSum = 0;
    }

void App::LogWindow() {
        if (!logWin) return; const float ui = settings.uiScale; ImGui::SetNextWindowSize(ImVec2(980 * ui, 460 * ui), ImGuiCond_FirstUseEver); if (!ImGui::Begin("Log", &logWin)) { ImGui::End(); return; }
        ImGui::Checkbox("Small things too", &logAll); ImGui::SameLine(); ImGui::SetNextItemWidth(220 * ui); ImGui::InputTextWithHint("##lf", "Find", &logFind); ImGui::SameLine(); if (ImGui::Button("Show the files")) ShellExecuteW(nullptr, L"open", fs::u8path(logPath()).parent_path().wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL); ImGui::SameLine(); ImGui::TextDisabled("logs/latest.log, written while it runs");
        std::vector<LogEntry> got; logSeen = logTail(got, logSeen); for (LogEntry& e : got) logLines.push_back(std::move(e)); while (logLines.size() > 4000) logLines.pop_front();
        ImGui::BeginChild("##ll", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar); const std::string find = Lower(logFind);
        for (const LogEntry& e : logLines) { if (e.level == LogLevel::Debug && !logAll) continue; if (!find.empty() && Lower(e.text).find(find) == std::string::npos) continue; ImGui::PushStyleColor(ImGuiCol_Text, e.level == LogLevel::Error ? ImVec4(1, 0.4f, 0.35f, 1) : e.level == LogLevel::Warn ? ImVec4(1, 0.8f, 0.35f, 1) : e.level == LogLevel::Debug ? ImVec4(0.6f, 0.6f, 0.62f, 1) : ImVec4(0.88f, 0.88f, 0.88f, 1)); ImGui::TextUnformatted(e.text.c_str()); ImGui::PopStyleColor(); }
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4) ImGui::SetScrollHereY(1); ImGui::EndChild(); ImGui::End();
    }
