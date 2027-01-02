// app_ui.cpp : part of App (app.h)
#include "app.h"

void App::ShapeIcon(ImDrawList* dl, const BlockDef& d, BlockId v, ImVec2 c, float s) {
        const Shapes& S = Shapes::get(); int shape = resolveShape(v, d); bool two = S.info(shape).twoSided;
        const ShapeVariant& sv = S.variant(shape, rotOf(v));
        float h = s * 0.5f, q = s * 0.25f;
        auto proj = [&](const float p[3]) { return ImVec2(c.x + (p[0] + p[2] - 1) * h, c.y - h * p[1] + q * p[0] - q * p[2] + q); };
        struct T { const STri* t; float depth; bool flip; };
        std::vector<T> list;
        for (int g = 0; g < 7; g++) for (const STri& t : sv.tris[g]) {
            float facing = t.fn[0] + t.fn[1] - t.fn[2];   // towards the viewer at (+1, +1, -1)
            if (facing <= 0.001f && !two) continue;
            list.push_back({ &t, (t.p[0][0] + t.p[1][0] + t.p[2][0]) + (t.p[0][1] + t.p[1][1] + t.p[2][1]) - (t.p[0][2] + t.p[1][2] + t.p[2][2]), facing <= 0 });
        }
        std::sort(list.begin(), list.end(), [](const T& a, const T& b) { return a.depth < b.depth; });
        dl->AddCallback(PointSampling, nullptr);
        int cur = -1;
        for (const T& e : list) {
            int f = faceOfNormal(e.t->fn), tf0; float u0, v0; turnedTexture(rotOf(v), d.texTurns, e.t->p[0][0], e.t->p[0][1], e.t->p[0][2], f, tf0, u0, v0);
            int layer = d.tex[tf0];   // (a turned block's textures turn with it)
            if (layer != cur) { if (cur >= 0) dl->PopTexture(); dl->PushTexture(Icon(layer)); cur = layer; }
            dl->PrimReserve(3, 3);
            for (int k = 0; k < 3; k++) {
                float u, vv; int tf; turnedTexture(rotOf(v), d.texTurns, e.t->p[k][0], e.t->p[k][1], e.t->p[k][2], f, tf, u, vv);
                float n[3] = { e.t->n[k][0], e.t->n[k][1], e.t->n[k][2] }; float l = normalShade(n);
                ImU32 col = IM_COL32((int)(255 * l), (int)(255 * l), (int)(255 * l), 255);
                dl->PrimVtx(proj(e.t->p[k]), ImVec2(u, vv), col);
            }
        }
        if (cur >= 0) dl->PopTexture();
        dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    }

void App::DrawLiftPrompt(ImDrawList* dl, const WorldObject& o, float cw, float ch) {   // an elevator you stand on: where E takes you (more levels: a list, picked with the wheel / arrow keys)
        int here = LiftHere(o); if (here < 0) return;
        std::vector<int> c = LiftChoices(o, here); if (c.empty()) return;
        hudPromptNow = true;   // (the HUD's prompt sound: when one appears)
        const PlatformSettings& P = o.platform; float ui = settings.uiScale;
        const ImU32 edge = IM_COL32(255, 196, 96, 210), key = IM_COL32(255, 196, 96, 255), txt = IM_COL32(255, 238, 212, 255), dim = IM_COL32(200, 180, 150, 150), back = IM_COL32(26, 16, 4, 180);
        auto way = [&](int k) { double dy = P.points[k].y - P.points[here].y; return std::string(dy > 0.5 ? "Up to " : dy < -0.5 ? "Down to " : "To "); };
        float lh = ImGui::GetTextLineHeight();
        if (c.size() == 1) {
            std::string t = "E   " + way(c[0]) + levelName(P, c[0]);
            ImVec2 ts = ImGui::CalcTextSize(t.c_str()); ImVec2 m(vx + cw * 0.5f, vy + ch * 0.64f), pad(14 * ui, 8 * ui);
            ImVec2 a(m.x - ts.x * 0.5f - pad.x, m.y - pad.y), b(m.x + ts.x * 0.5f + pad.x, m.y + ts.y + pad.y);
            dl->AddRectFilled(a, b, back, 6 * ui); dl->AddRect(a, b, edge, 6 * ui, 1.5f * ui, 0);
            ImVec2 kp(a.x + pad.x - 5 * ui, m.y - 3 * ui); ImVec2 kw = ImGui::CalcTextSize("E");
            dl->AddRect(kp, ImVec2(kp.x + kw.x + 10 * ui, kp.y + kw.y + 6 * ui), key, 3 * ui, 1.5f * ui, 0);
            dl->AddText(ImVec2(m.x - ts.x * 0.5f, m.y), txt, t.c_str());
            return;
        }
        int i = (int)(std::find(c.begin(), c.end(), liftPick) - c.begin()); if (i >= (int)c.size()) i = 0;
        ImGuiIO& io = ImGui::GetIO();
        if (io.MouseWheel > 0 || ImGui::IsKeyPressed(ImGuiKey_UpArrow)) { if (i > 0) { i--; PlayUi(0); } }
        else if (io.MouseWheel < 0 || ImGui::IsKeyPressed(ImGuiKey_DownArrow)) { if (i + 1 < (int)c.size()) { i++; PlayUi(0); } }
        liftPick = c[i];
        std::vector<int> rows = elevatorStops(P); std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) { return P.points[a].y > P.points[b].y; });
        std::string head = "ELEVATOR", foot = "Wheel / arrows: pick     E: go";
        float w = std::max(ImGui::CalcTextSize(foot.c_str()).x, ImGui::CalcTextSize(head.c_str()).x);
        for (int k : rows) w = std::max(w, ImGui::CalcTextSize((levelName(P, k) + "   (here)").c_str()).x + 22 * ui);
        float pad = 12 * ui, rh = lh + 6 * ui, h = pad * 2 + lh + 8 * ui + rows.size() * rh + 6 * ui + lh; w += pad * 2;
        ImVec2 a(vx + cw * 0.5f - w * 0.5f, vy + ch * 0.6f), b(a.x + w, a.y + h);
        if (b.y > vy + ch - 8 * ui) { a.y -= b.y - (vy + ch - 8 * ui); b.y = a.y + h; }
        dl->AddRectFilled(a, b, back, 6 * ui); dl->AddRect(a, b, edge, 6 * ui, 1.5f * ui, 0);
        float y = a.y + pad; dl->AddText(ImVec2(a.x + pad, y), key, head.c_str()); y += lh + 8 * ui;
        for (int k : rows) {
            bool at = k == here, picked = k == liftPick; std::string n = levelName(P, k) + (at ? "   (here)" : "");
            if (picked) { dl->AddRectFilled(ImVec2(a.x + pad * 0.5f, y - 2 * ui), ImVec2(b.x - pad * 0.5f, y + lh + 2 * ui), IM_COL32(255, 196, 96, 60), 3 * ui); dl->AddText(ImVec2(a.x + pad, y), key, ">"); }
            dl->AddText(ImVec2(a.x + pad + 18 * ui, y), at ? dim : txt, n.c_str()); y += rh;
        }
        y += 6 * ui; dl->AddText(ImVec2(a.x + pad, y), dim, foot.c_str());
    }

void App::DrawHud(ImDrawList* dl) {
        const float cw = (float)rw, ch = (float)rh;   // the 3D picture's size (it sits at vx, vy in the window)
        if ((playMode || bench.loading) && loadingOn) { DrawLoading(dl, vx, vy, cw, ch); return; }   // the loading screen over everything
        if (playMode && !paused && !hideHud) if (WorldObject* lf = LiftUnderYou()) DrawLiftPrompt(dl, *lf, cw, ch);   // "E: Up to Level 2"
        if (envWin || (!playMode && showZones)) {   // zone boxes, coloured by environment
            static const ImU32 cols[] = { IM_COL32(120, 220, 120, 255), IM_COL32(255, 200, 90, 255), IM_COL32(150, 220, 255, 255), IM_COL32(200, 160, 255, 255), IM_COL32(255, 90, 50, 255), IM_COL32(120, 255, 170, 255), IM_COL32(230, 140, 90, 255) };
            for (const EnvZone& z : info.zones) {
                ImU32 col = cols[std::max(0, findEnv(z.env)) % 7];
                if (z.drawn()) {   // (drawn on the map: its own outline, below and above, a line up at each corner)
                    for (size_t i = 0; i < z.pts.size(); i++) { const MapPt& a = z.pts[i], & b = z.pts[(i + 1) % z.pts.size()]; const double y0 = z.lo.y, y1 = z.hi.y + 1; Line3D(dl, { a.x, y0, a.z }, { b.x, y0, b.z }, col); Line3D(dl, { a.x, y1, a.z }, { b.x, y1, b.z }, col); Line3D(dl, { a.x, y0, a.z }, { a.x, y1, a.z }, col); }
                    continue;
                }
                V3 c[8]; for (int i = 0; i < 8; i++) c[i] = { (double)((i & 1) ? z.hi.x + 1 : z.lo.x), (double)((i & 2) ? z.hi.y + 1 : z.lo.y), (double)((i & 4) ? z.hi.z + 1 : z.lo.z) };
                const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
                for (auto& k : e) Line3D(dl, c[k[0]], c[k[1]], col);
            }
        }
        if (hoverValid && Playing()) {   // outline of the targeted block
            BlockId hv = world->get(hover.x, hover.y, hover.z);
            const SBox& bb = Shapes::get().variant(resolveShape(hv, reg.get(hv)), rotOf(hv)).bounds;
            double b0[3] = { bb.lo[0], bb.lo[1], bb.lo[2] }, b1[3] = { bb.hi[0], bb.hi[1], bb.hi[2] };
            V3 mn{ hover.x + b0[0] - 0.002, hover.y + b0[1] - 0.002, hover.z + b0[2] - 0.002 }, mx{ hover.x + b1[0] + 0.002, hover.y + b1[1] + 0.002, hover.z + b1[2] + 0.002 };
            V3 c[8]; for (int i = 0; i < 8; i++) c[i] = { (i & 1) ? mx.x : mn.x, (i & 2) ? mx.y : mn.y, (i & 4) ? mx.z : mn.z };
            const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
            for (auto& k : e) Line3D(dl, c[k[0]], c[k[1]], IM_COL32(10, 10, 10, 200));
        }
        if (toolMode && toolValid && toolSel == 0 && !playMode) {   // the brush, where it would dab
            BrushOp op = stroking ? strokeOp : brush.op; ImU32 col = OpColor(op);
            V3 c{ toolHit.x + 0.5, toolHit.y + 0.5, toolHit.z + 0.5 };
            if (op == BrushOp::Add) c = { c.x + toolHit.nx, c.y + toolHit.ny, c.z + toolHit.nz };
            for (auto& l : brushOutline(brush)) Line3D(dl, { c.x + l.first.x, c.y + l.first.y, c.z + l.first.z }, { c.x + l.second.x, c.y + l.second.y, c.z + l.second.z }, col);
            V3 a{ (double)toolHit.x, (double)toolHit.y, (double)toolHit.z };
            V3 q[8]; for (int i = 0; i < 8; i++) q[i] = { a.x + ((i & 1) ? 1.0 : 0.0), a.y + ((i & 2) ? 1.0 : 0.0), a.z + ((i & 4) ? 1.0 : 0.0) };
            const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
            for (auto& k : e) Line3D(dl, q[k[0]], q[k[1]], IM_COL32(255, 255, 255, 160));
        }
        DrawObjectGuides(dl);
        DrawPaths(dl); DrawBreakables(dl); DrawFlickers(dl); DrawCablesEditor(dl); DrawForestPreview(dl);
        HelperGuides(dl);
        if (!playMode && info.hasSpawn) {   // the spawn point: a green player-sized box with an arrow where it looks
            V3 f = info.spawn; double hw = player.halfW, H = player.height;
            V3 c[8]; for (int i = 0; i < 8; i++) c[i] = { f.x + ((i & 1) ? hw : -hw), f.y + ((i & 2) ? H : 0), f.z + ((i & 4) ? hw : -hw) };
            const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
            ImU32 col = sel == Sel::Spawn ? IM_COL32(255, 255, 120, 255) : IM_COL32(90, 255, 120, 255);
            for (auto& k : e) Line3D(dl, c[k[0]], c[k[1]], col);
            V3 eye{ f.x, f.y + player.eyeH, f.z }, look{ f.x + std::sin(info.spawnYaw) * 1.2, f.y + player.eyeH, f.z + std::cos(info.spawnYaw) * 1.2 };
            Line3D(dl, eye, look, col);
            ImVec2 sp; if (Project({ f.x, f.y + H + 0.3, f.z }, sp)) dl->AddText(ImVec2(sp.x - 18, sp.y - 14), col, "Spawn");
        }
        if (playMode && showHitbox) DrawHitbox(dl);
        if (settings.showFps) {   // frames a second (uncapped unless VSync is on)
            char ft[48]; snprintf(ft, sizeof ft, "%.0f fps  %.2f ms", fps, fps > 0 ? 1000.0 / fps : 0.0);
            ImVec2 ts = ImGui::CalcTextSize(ft); ImVec2 p(vx + cw - ts.x - 12, vy + 8);
            dl->AddRectFilled(ImVec2(p.x - 6, p.y - 3), ImVec2(p.x + ts.x + 6, p.y + ts.y + 3), IM_COL32(0, 0, 0, 140), 4);
            ImU32 col = fps >= 120 ? IM_COL32(120, 255, 160, 255) : fps >= 55 ? IM_COL32(255, 230, 120, 255) : IM_COL32(255, 110, 90, 255);
            dl->AddText(p, col, ft);
            float gy = DrawFrameGraph(dl, ImVec2(vx + cw - 12, p.y + ts.y + 10));
            DrawGpuTimes(dl, ImVec2(vx + cw - 12, gy));   // where the time goes
        }
        if (hideHud) return;
        ImVec2 m(vx + cw * 0.5f, vy + ch * 0.5f);   // crosshair
        if (EditorView() && !captured) {   // the mouse is free: say how to get into the picture
            const char* t = "Click here to fly and build.   Esc frees the mouse.   F5 plays the game.";
            ImVec2 ts = ImGui::CalcTextSize(t); dl->AddRectFilled(ImVec2(m.x - ts.x * 0.5f - 10, vy + 10), ImVec2(m.x + ts.x * 0.5f + 10, vy + 16 + ts.y), IM_COL32(0, 0, 0, 140), 4);
            dl->AddText(ImVec2(m.x - ts.x * 0.5f, vy + 13), IM_COL32(255, 255, 255, 230), t);
        }
        if (!playMode) {   // (no crosshair in play: a third-person game)
            dl->AddRectFilled(ImVec2(m.x - 9, m.y - 1), ImVec2(m.x + 9, m.y + 1), IM_COL32(240, 240, 240, 220));
            dl->AddRectFilled(ImVec2(m.x - 1, m.y - 9), ImVec2(m.x + 1, m.y + 9), IM_COL32(240, 240, 240, 220));
        }
        if (playMode) { if (mechOn) { if (!paused && !menuOn) MechHud(dl); } else PlayHud(dl); return; }
        int slots = toolMode ? 11 : 9;   // (tools: eleven - the forest is on 0, contraptions after it)
        float s = 44 * settings.uiScale, W = slots * s; ImVec2 o(vx + (cw - W) * 0.5f, vy + ch - s - 10);   // hotbar
        dl->AddRectFilled(ImVec2(o.x - 3, o.y - 3), ImVec2(o.x + W + 3, o.y + s + 3), toolMode ? IM_COL32(30, 20, 50, 170) : IM_COL32(0, 0, 0, 140), 3);
        for (int i = 0; i < slots; i++) {
            ImVec2 a(o.x + i * s, o.y), b(a.x + s, a.y + s);
            dl->AddRect(a, b, toolMode ? IM_COL32(150, 120, 200, 200) : IM_COL32(120, 120, 120, 200), 0.f, 2.f, 0);
            if (toolMode) ToolIcon(dl, i, ImVec2(a.x + s * 0.5f, a.y + s * 0.5f), s * 0.7f);
            else BlockIcon(dl, hotbar[i], ImVec2(a.x + s * 0.5f, a.y + s * 0.5f), s * 0.62f);
        }
        int hs = toolMode ? toolSel : hotSel;
        dl->AddRect(ImVec2(o.x + hs * s - 2, o.y - 2), ImVec2(o.x + hs * s + s + 2, o.y + s + 2), IM_COL32(255, 255, 255, 255), 0.f, 3.f, 0);
        DrawBuildHud(dl, m, o, s);   // build modes: the mode, the shape's size, the radial menu (Tab)
        if (toolMode) {
            std::string label = ToolLabel();
            ImVec2 ts = ImGui::CalcTextSize(label.c_str()); dl->AddText(ImVec2(vx + (cw - ts.x) * 0.5f, o.y - ts.y - 8), IM_COL32(255, 255, 255, 230), label.c_str());
        } else if (reg.has(hotbar[hotSel])) {
            BlockId hv = hotbar[hotSel]; std::string label = reg.get(hv).name;
            if (shapeOf(hv) && shapeOf(hv) != Shapes::FULL) label += " - " + Shapes::get().info(shapeOf(hv)).name;
            if (manualRot) label += "   [turned by hand: R turn, Shift+R tip, G automatic]";
            ImVec2 ts = ImGui::CalcTextSize(label.c_str()); dl->AddText(ImVec2(vx + (cw - ts.x) * 0.5f, o.y - ts.y - 8), IM_COL32(255, 255, 255, 230), label.c_str());
        }
        if (toastT > 0) { ImVec2 ts = ImGui::CalcTextSize(toast.c_str()); dl->AddRectFilled(ImVec2(vx + (cw - ts.x) * 0.5f - 10, vy + 60), ImVec2(vx + (cw + ts.x) * 0.5f + 10, vy + 66 + ts.y + 6), IM_COL32(0, 0, 0, 150), 4); dl->AddText(ImVec2(vx + (cw - ts.x) * 0.5f, vy + 66), IM_COL32(255, 255, 255, 240), toast.c_str()); }
    }

void App::CpuWhoStep() {   // (looked at once a second while F3 shows: each thread's processor time since the last look, and the file its code started in)
        cpuWho.sunMaps += cascDrawnShown;
        auto t = std::chrono::steady_clock::now(); double sec = std::chrono::duration<double>(t - cpuWho.at).count(); if (sec < 1) return;
        std::unordered_map<DWORD, uint64_t> now; std::vector<std::pair<double, std::string>> v; double all = 0; const bool first = cpuWho.was.empty() || sec > 5;
        typedef LONG(WINAPI * QueryT)(HANDLE, LONG, PVOID, ULONG, PULONG);
        static QueryT query = (QueryT)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread");
        const DWORD pid = GetCurrentProcessId(), me = GetCurrentThreadId();
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); if (snap == INVALID_HANDLE_VALUE) { cpuWho.at = t; return; }
        THREADENTRY32 te{}; te.dwSize = sizeof te;
        for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
            if (te.th32OwnerProcessID != pid) continue;
            HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID); if (!h) continue;
            FILETIME a, b, k, u;
            if (GetThreadTimes(h, &a, &b, &k, &u)) {
                uint64_t used = (((uint64_t)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((uint64_t)u.dwHighDateTime << 32) | u.dwLowDateTime);
                now[te.th32ThreadID] = used; auto w = cpuWho.was.find(te.th32ThreadID);
                double pct = (double)(used - (w == cpuWho.was.end() ? used : w->second)) * 1e-7 / sec * 100; all += pct;
                if (pct >= 1) {
                    std::string who = te.th32ThreadID == me ? "main thread" : "?";
                    void* start = nullptr; HMODULE mod = nullptr; wchar_t path[MAX_PATH] = {};
                    if (te.th32ThreadID != me && query && query(h, 9, &start, sizeof start, nullptr) >= 0
                        && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)start, &mod) && GetModuleFileNameW(mod, path, MAX_PATH))
                        who = std::filesystem::path(path).filename().u8string();
                    v.push_back({ pct, who });
                }
            }
            CloseHandle(h);
        }
        CloseHandle(snap);
        cpuWho.lines.clear(); char s[256]; const double cores = std::max(1u, std::thread::hardware_concurrency());
        if (!first) {
            std::map<std::string, std::pair<int, double>> by; for (auto& x : v) { by[x.second].first++; by[x.second].second += x.first; }   // (the threads of one file together)
            std::vector<std::pair<double, std::string>> top; for (auto& kv : by) top.push_back({ kv.second.second, kv.first }); std::sort(top.rbegin(), top.rend());
            snprintf(s, sizeof s, "Processor: %.1f%% of all %d cores.  Each second: %.1f sun maps drawn whole, %.0f chunks meshed", all / cores, (int)cores, cpuWho.sunMaps / sec, (seqCounter - cpuWho.seqWas) / sec); cpuWho.lines.push_back(s);
            for (size_t i = 0; i < top.size() && i < 5; i++) { snprintf(s, sizeof s, "   %5.0f%% of a core  %s  (%d busy)", top[i].first, top[i].second.c_str(), by[top[i].second].first); cpuWho.lines.push_back(s); }
        }
        cpuWho.was = std::move(now); cpuWho.at = t; cpuWho.sunMaps = 0; cpuWho.seqWas = seqCounter;
    }

void App::DrawF3() {
        CpuWhoStep();
        ImGui::SetNextWindowPos(ImVec2(vx + 8, vy + 8)); ImGui::SetNextWindowBgAlpha(0.45f);   // (the 3D view's corner, not the window's: in the editor that's next to the panels)
        ImGui::Begin("##f3", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav);
        V3 p = player.feet; I3 b{ ifloor(p.x), ifloor(p.y), ifloor(p.z) }; I3 c = chunkOf(b.x, b.y, b.z);
        const char* dirs[4] = { "south (+Z)", "west (-X)", "north (-Z)", "east (+X)" };
        double yd = std::fmod(-player.yaw * 57.29578 + 360 * 1000 + 45, 360.0);
        ImGui::Text("PRIMEngine  build %s   %.0f fps", PRIM_BUILD, fps);
        ImGui::Text("XYZ: %.3f / %.3f / %.3f", p.x, p.y, p.z);
        ImGui::Text("Block: %d %d %d   Chunk: %d %d %d", b.x, b.y, b.z, c.x, c.y, c.z);
        ImGui::Text("Facing: %s   %s", dirs[((int)(yd / 90)) % 4], player.flying ? "flying" : "walking");
        ImGui::Text("Chunks: %zu loaded, %zu with meshes, %d drawn, %d hidden behind walls%s", world->loadedCount(), gpu.size(), drawnChunks, caveHiddenShown, caveOn ? "" : " (off)");
        if (grassDrawn) ImGui::Text("Grass blades: %d on %d grass tops in view", grassBlades, grassDrawn);
        ImGui::Text("Sun shadow maps drawn whole this frame: %d of 4, in slices so far: %d; lamp shadow sides drawn: %d", cascDrawnShown, sunSwaps, lshFacesShown); if (HangShortStops()) ImGui::Text("Short stops after Alt or changing windows: %d (what it was is in hang.txt)", HangShortStops());
        if (settings.hideHidden) ImGui::Text("Hidden behind things (not drawn): %d chunks and far copies", hizHiddenShown);
        if (settings.targetFps > 0) ImGui::Text("Auto resolution: %.0f%% of the render scale (keeping %d FPS)", dynScale * 100, settings.targetFps);
        if (lodK) { size_t waiting = 0; for (int k = 1; k <= lodK; k++) waiting += lodDirty[k].size();
            ImGui::Text("Far copies: to %d chunks, %zu chunks boiled down, %d groups drawn, %zu to build%s", LodReach(), lodSum.size(), lodDrawnShown, waiting, lodQueuePos < lodQueue.size() ? " (still boiling down)" : ""); }
        if (cookHave) {
            if (!cookUse) ImGui::Text("Cooked world: off");
            else ImGui::Text("Cooked world: %s, %d of %d rooms seen, %d chunks skipped, %d room pictures, baked light %s", cookCamRoom ? (cookRes.rooms[cookCamRoom - 1].outside ? "outside" : ("in room " + std::to_string(cookCamRoom)).c_str()) : "not in a room",
                             cookCullOn ? cookSeenRooms : (int)cookRes.rooms.size(), (int)cookRes.rooms.size(), cookHiddenShown, cookProbesReady, cookLitOn ? "on" : "off");
        }
        ImGui::Text("Object parts: %d drawn, %d skipped (off screen or past the fog)", partsDrawnShown, partsCulledShown);
        ImGui::Text("Meshing: %zu waiting, %zu queued", world->dirty.size(), workers->pending());
        for (const std::string& l : cpuWho.lines) ImGui::TextUnformatted(l.c_str());
        if (hoverValid) { BlockId hv = world->get(hover.x, hover.y, hover.z);
            ImGui::Text("Looking at: %s (%s, rotation %d) at %d %d %d", reg.get(hv).name.c_str(), Shapes::get().info(resolveShape(hv, reg.get(hv))).name.c_str(), rotOf(hv), hover.x, hover.y, hover.z); }
        ImGui::Text("Render distance: %d chunks   Undo steps: %zu", settings.renderDistance, history.undoCount());
        ImGui::Text("Environment: %s%s", envTypes()[envState.active].name.c_str(), envState.inZone ? (" (zone \"" + envState.zoneName + "\")").c_str() : "");
        ImGui::Text("Weather: %s%s   rain %.2f snow %.2f wind %.2f   wet %.2f snow cover %.2f", weather.type().name.c_str(), weather.autoChange ? " (changes by itself)" : "", weather.now.rain, weather.now.snow, weather.now.wind, weather.wetness, weather.snowCover);
        ImGui::End();
    }

void App::PresetEditor() {   // (editor) rename the presets, set one from your own settings, add or remove one
        if (!ImGui::TreeNode("Quality presets of this game")) return;
        bool ch = false; int del = -1, cur = matchingPreset(settings, presets);
        for (int i = 0; i < (int)presets.size(); i++) {
            ImGui::PushID(i);
            if (ImGui::RadioButton("##use", cur == i)) { applyPreset(settings, presets[i]); settings.save(settingsPath); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Use it");
            ImGui::SameLine(); ImGui::SetNextItemWidth(170 * settings.uiScale); ch |= ImGui::InputText("##pn", &presets[i].name);
            ImGui::SameLine(); if (ImGui::SmallButton("Set from my settings")) { std::string n = presets[i].name; presets[i] = presetFrom(settings, n); ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("This preset becomes what your graphics options are right now.");
            ImGui::SameLine(); if (ImGui::SmallButton("x")) del = i;
            ImGui::PopID();
        }
        if (del >= 0 && presets.size() > 1) { presets.erase(presets.begin() + del); ch = true; }
        if (ImGui::SmallButton("+ A preset from my settings")) { presets.push_back(presetFrom(settings, "My preset")); ch = true; }
        ImGui::SameLine(); if (ImGui::SmallButton("Back to the starter presets")) { presets = defaultPresets(); ch = true; }
        Hint("Players pick these in Options > Display > Quality preset (in this order, lowest first). Changing one option by hand shows \"Custom\".");
        if (ch) SavePresets();
        ImGui::TreePop();
    }

void App::OptionChanged(const OptionDef& d) {   // after an option changed (here or in the visor menu): kept
        if (d.key == "guess_materials") matsDirty = true;
        if (playMode && paused) PlayUi(1);
        settings.save(settingsPath);
    }

void App::SettingsWindow() {   // the editor's window: the same options as the in-visor Options page (and a few for the editor)
        Center(ImVec2(520 * settings.uiScale, 0));
        ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, ch * 0.85f));
        ImGui::Begin("Settings", &showSettings, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
        PollBindCapture();
        const auto& defs = optionDefs();
        if (ImGui::BeginTabBar("##opt")) {
            for (const std::string& g : optionGroups()) {
                if (!ImGui::BeginTabItem(g.c_str())) continue;
                ImGui::BeginChild("##optlist", ImVec2(500 * settings.uiScale, std::min(ch * 0.62f, 560 * settings.uiScale)), ImGuiChildFlags_None);
                std::string sec = "\x01";
                for (int i = 0; i < (int)defs.size(); i++) {
                    const OptionDef& d = defs[i]; if (d.group != g || !optionShown(settings, d, false)) continue;
                    if (d.section != sec) { sec = d.section; if (!sec.empty()) ImGui::SeparatorText(sec.c_str()); }
                    ImGui::PushID(i); bool ch_ = false; float v = optionGet(settings, d);
                    switch (d.type) {
                    case OptType::Slider: {
                        std::string t; for (char c : optionText(settings, d)) { t += c; if (c == '%') t += '%'; }   // (ImGui reads % as a format)
                        ImGui::SetNextItemWidth(220 * settings.uiScale);
                        if (ImGui::SliderFloat(d.label.c_str(), &v, d.lo, d.hi, t.c_str(), ImGuiSliderFlags_NoInput)) { optionSet(settings, d, d.step >= 1 ? std::round(v) : v); ch_ = true; }
                        break; }
                    case OptType::Toggle: { bool b = v > 0.5f; if (ImGui::Checkbox(d.label.c_str(), &b)) { optionSet(settings, d, b ? 1.f : 0.f); ch_ = true; } break; }
                    case OptType::Choice: {
                        int c = (int)std::lround(v); ImGui::SetNextItemWidth(220 * settings.uiScale);
                        if (ImGui::BeginCombo(d.label.c_str(), optionText(settings, d).c_str())) {
                            for (int k = 0; k < (int)d.choices.size(); k++) if (ImGui::Selectable(d.choices[k].c_str(), k == c)) { optionSet(settings, d, (float)k); ch_ = true; }
                            ImGui::EndCombo();
                        }
                        break; }
                    case OptType::Key: {
                        ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(d.label.c_str()); ImGui::SameLine(200 * settings.uiScale);
                        for (int sl = 0; sl < 2; sl++) {
                            if (sl) ImGui::SameLine(); ImGui::PushID(sl);
                            bool cap = bindCapture == d.act * 2 + sl; int vk = settings.keys.key[d.act][sl];
                            std::string lab = cap ? "press a key..." : vk ? KeyLabel(vk) : "-";
                            if (ImGui::Button((lab + "##k").c_str(), ImVec2(130 * settings.uiScale, 0))) StartBindCapture(d.act, sl);
                            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Click, then press a key or a mouse button (Esc: never mind).\nRight click: no key.");
                            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) { settings.keys.set((Act)d.act, sl, 0); ch_ = true; }
                            ImGui::PopID();
                        }
                        break; }
                    case OptType::Reset: ImGui::Spacing(); if (ImGui::Button(d.label.c_str())) { optionReset(settings, d.group); ch_ = true; } break;
                    case OptType::Preset: {
                        int c = (int)std::lround(v); ImGui::SetNextItemWidth(220 * settings.uiScale);
                        if (ImGui::BeginCombo(d.label.c_str(), optionText(settings, d).c_str())) {
                            for (int k = 0; k < (int)presets.size(); k++) if (ImGui::Selectable(presets[k].name.c_str(), k == c)) { applyPreset(settings, presets[k]); ch_ = true; }
                            ImGui::EndCombo();
                        }
                        if (!d.tip.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", d.tip.c_str());
                        PresetEditor();
                        break; }
                    }
                    if (!d.tip.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", d.tip.c_str());
                    if (ch_) OptionChanged(d);
                    ImGui::PopID();
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        if (ImGui::Button("Done", ImVec2(-1, 0))) { showSettings = false; bindCapture = -1; }
        ImGui::End();
    }

void App::LoadProjectData() {   // every file the project keeps its settings in (each window saves its own); read again when the project opens
        // (the ZS-Engine clean-up took this out with the Metroid HUD: these were saved but never read back - lost at each restart)
        const std::string& d = projectDir;
        LoadItems(); LoadQuests(); LoadSpells(); LoadSkillTrees(); LoadNpcs(); LoadEnemies(); LoadMechs();
        playerSounds = PlayerSounds{}; loadPlayerSounds(d + "/player_sounds.txt", playerSounds);
        materials = Materials{}; loadMaterials(d + "/materials.txt", materials); matsDirty = true;
        surfaces = SurfaceSet{}; if (!loadSurfaces(d + "/surfaces.txt", surfaces)) surfaces = defaultSurfaces();
        looks = LookSet{}; loadLooks(d + "/looks.txt", looks); looksDirty = false;
        ambPresets.clear(); loadAmbientPresets(d + "/ambient_presets.txt", ambPresets); ambPresetsDirty = false;
        assetFolders = AssetFolders{}; loadAssetFolders(d + "/asset_folders.txt", assetFolders);
        animBlends = AnimBlends{}; loadAnimBlends(d + "/anim_blend.txt", animBlends);
        LoadPresets();
        soundCache.clear(); bakedLoops.clear();
        musicLoops = mc::MusicLoops{}; mc::loadMusicLoops(d + "/music_loops.txt", musicLoops);
        LoadMusicMarked(); LoadClipSounds(); clipMissing = -1;
    }

void App::TakeNewFiles() {   // settings that came in from outside while an engine was running: "mechs.txt.new" takes mechs.txt's place now, and the old one stays beside it
        std::error_code ec; std::vector<fs::path> found; for (const auto& e : fs::directory_iterator(fs::u8path(projectDir), ec)) if (e.is_regular_file(ec) && e.path().extension() == ".new" && e.path().stem().extension() == ".txt") found.push_back(e.path());
        for (const fs::path& p : found) { fs::path to = p; to.replace_extension(); fs::path old = to; for (int k = 1; k < 100; k++) { old = to.parent_path() / fs::u8path(to.stem().u8string() + " before update" + (k > 1 ? " " + std::to_string(k) : "") + ".txt"); if (!fs::exists(old, ec)) break; }
            ec.clear(); if (fs::exists(to, ec)) { fs::copy_file(to, old, ec); if (ec) { LogW("Could not put the old " + to.filename().u8string() + " aside: " + ec.message()); continue; } } fs::rename(p, to, ec); if (ec) LogW("Could not take the new " + to.filename().u8string() + ": " + ec.message()); else LogI("New " + to.filename().u8string() + " taken over; the old one is now \"" + old.filename().u8string() + "\""); }
    }
void App::OpenProject(const std::string& dir, int firstWorldType) {
        LogI("Opening the project " + dir); SlowTimer slow{ this, "opening the project" };
        if (world) CloseWorld();
        projectDir = dir; TakeNewFiles();
        library = Library{}; library.dir = dir; library.load(reg); UploadTextures(); ghostKey = 0xFFFFFFFFu;   // this game's blocks and textures
        models.loadAll(dir + "/models"); modelGpu.clear(); LoadMeshModels(); viewerOpen = false;
        game = GameSettings{}; gamePath = dir + "/game.txt"; game.load(gamePath); pics.clear(); vids.clear();
        LoadProjectData();   // (sounds, materials, surfaces, looks, presets...: what the project keeps besides its blocks and worlds)
        UploadTextures(); ApplyEmissionLights(); modelEmit.clear();   // (now with the materials: their emission maps)
        RefreshWorlds(); LoadAssetTree();
        auto has = [&](const std::string& n) { return !n.empty() && std::find(worldList.begin(), worldList.end(), n) != worldList.end(); };
        std::string w = has(game.lastWorld) ? game.lastWorld : has(game.startWorld) ? game.startWorld : worldList.empty() ? "" : worldList[0];
        if (w.empty()) CreateWorld("Level 1", firstWorldType); else OpenWorld(w);
        SetWindowTextA(hwnd, (std::string(kEngineName) + " - " + game.name).c_str());
    }

void App::CloseProject() {
        if (world) CloseWorld();
        if (!gamePath.empty()) game.save(gamePath);
        screen = Screen::Title; Capture(false); editorOpen = false; sel = Sel::World; RefreshProjects();
        SetWindowTextA(hwnd, kEngineName);
    }

ImU32 App::NameColor(const std::string& s) {   // a steady colour per project name
        uint32_t h = 2166136261u; for (char c : s) h = (h ^ (uint8_t)c) * 16777619u;
        static const ImU32 cols[] = { IM_COL32(86, 156, 214, 255), IM_COL32(220, 120, 80, 255), IM_COL32(120, 190, 100, 255), IM_COL32(190, 110, 210, 255), IM_COL32(230, 180, 60, 255), IM_COL32(80, 190, 180, 255), IM_COL32(220, 90, 130, 255) };
        return cols[h % 7];
    }

void App::ProjectManager() {
        float ui = settings.uiScale; const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos); ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(28 * ui, 22 * ui));
        ImGui::Begin("##projects", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::PopStyleVar();
        ImGui::PushFont(nullptr, ImGui::GetFontSize() * 2.2f); ImGui::TextUnformatted("PRIMEngine"); ImGui::PopFont();
        ImGui::TextDisabled("Your game projects. Each one is a whole game: its blocks, textures, worlds and rules.");
        ImGui::Spacing();
        float side = 240 * ui, sp = ImGui::GetStyle().ItemSpacing.x;
        ImGui::BeginChild("list", ImVec2(-side - sp, 0), ImGuiChildFlags_Borders);
        std::time_t now = std::time(nullptr);
        if (projects.empty()) {
            ImGui::Dummy(ImVec2(0, 60 * ui)); ImGui::TextDisabled("No projects yet.");
            if (ImGui::Button("Make your first game", ImVec2(240 * ui, 40 * ui))) { newProjName = "My Game"; wantPopup = "New project"; }
        }
        for (int i = 0; i < (int)projects.size(); i++) {
            const ProjectEntry& p = projects[i]; ImGui::PushID(i);
            float h = 64 * ui;
            if (ImGui::Selectable("##card", projSel == i, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, h))) {
                projSel = i; if (ImGui::IsMouseDoubleClicked(0)) pending = [this, f = p.folder] { OpenProject(f); };
            }
            if (ImGui::BeginPopupContextItem("ctx")) {
                projSel = i;
                if (ImGui::MenuItem("Open")) pending = [this, f = p.folder] { OpenProject(f); };
                if (ImGui::MenuItem("Rename...")) { newProjName = p.name; wantPopup = "Rename project"; }
                if (ImGui::MenuItem("Show the folder")) ShellExecuteA(nullptr, "open", p.folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                ImGui::Separator();
                if (ImGui::MenuItem("Delete...")) wantPopup = "Delete project?";
                ImGui::EndPopup();
            }
            ImVec2 a = ImGui::GetItemRectMin(); ImDrawList* dl = ImGui::GetWindowDrawList();
            float ic = h - 12 * ui; ImVec2 i0(a.x + 6 * ui, a.y + 6 * ui);
            dl->AddRectFilled(i0, ImVec2(i0.x + ic, i0.y + ic), NameColor(p.name), 8.f * ui);
            std::string ini; for (size_t k = 0; k < p.name.size() && ini.size() < 2; k++) if (std::isalnum((unsigned char)p.name[k]) && (k == 0 || p.name[k - 1] == ' ')) ini += (char)std::toupper((unsigned char)p.name[k]);
            ImGui::PushFont(nullptr, ImGui::GetFontSize() * 1.6f);
            ImVec2 ts = ImGui::CalcTextSize(ini.c_str()); dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(i0.x + (ic - ts.x) * 0.5f, i0.y + (ic - ts.y) * 0.5f), IM_COL32(255, 255, 255, 240), ini.c_str());
            ImGui::PopFont();
            float tx = i0.x + ic + 14 * ui;
            ImGui::PushFont(nullptr, ImGui::GetFontSize() * 1.25f);
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(tx, a.y + 8 * ui), IM_COL32(240, 240, 245, 255), p.name.c_str());
            ImGui::PopFont();
            std::string line = std::to_string(p.worlds) + (p.worlds == 1 ? " world" : " worlds") + "   -   opened " + Projects::ago(p.opened, now);
            dl->AddText(ImVec2(tx, a.y + 34 * ui), IM_COL32(160, 165, 175, 255), line.c_str());
            dl->AddText(ImVec2(tx + ImGui::CalcTextSize(line.c_str()).x + 24 * ui, a.y + 34 * ui), IM_COL32(110, 115, 125, 255), fs::path(p.folder).filename().string().c_str());
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("side", ImVec2(side, 0));
        ImVec2 bw(-1, 34 * ui);
        if (ImGui::Button("New project", bw)) { newProjName = "My Game"; newWorldType = 0; wantPopup = "New project"; }
        bool ok = projSel >= 0 && projSel < (int)projects.size();
        ImGui::BeginDisabled(!ok);
        if (ImGui::Button("Open", bw)) pending = [this, f = projects[projSel].folder] { OpenProject(f); };
        if (ImGui::Button("Rename...", ImVec2(-1, 0))) { newProjName = projects[projSel].name; wantPopup = "Rename project"; }
        if (ImGui::Button("Show the folder", ImVec2(-1, 0))) ShellExecuteA(nullptr, "open", projects[projSel].folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (ImGui::Button("Delete...", ImVec2(-1, 0))) wantPopup = "Delete project?";
        ImGui::EndDisabled();
        ImGui::Separator();
        if (ImGui::Button("Open the projects folder", ImVec2(-1, 0))) ShellExecuteA(nullptr, "open", ProjectsRoot().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (ImGui::Button("Settings", ImVec2(-1, 0))) showSettings = true;
        if (ImGui::Button("Quit", ImVec2(-1, 0))) PostQuitMessage(0);
        ImGui::Spacing(); ImGui::TextDisabled("Double-click a project to open it.\nRight-click for more.");
        ImGui::EndChild();
        ImGui::End();
    }

void App::StartPlay(bool grabMouse) {
        SlowTimer slow{ this, "starting to play" };
        {   // every sound but the music read in the background now (each one read when first played was a hitch: 10 ms a footstep)
            std::vector<std::string> fs_; for (const std::string& f : SoundFiles()) if (Lower(f).rfind("music/", 0) != 0 && !musicMarked.count(f)) fs_.push_back(f); SoundsInBackground(fs_, false); }
        if (screen != Screen::Game || playMode) return;
        mechOn = false; mechHintT = 0; hg.deployed = hg.deploying; hg.deploying = false;
        EndStroke(); brushMenu = false; placing.clear(); dupFrom = -1; platRun.clear(); previewPlatforms = false; if (movingObj >= 0) { movingObj = -1; RebuildSolids(); }
        if (shotDir.empty()) SaveWorld();   // (while he plays there is no autosave: it was a hitch every minute)
        editCam = player; playMode = true; paused = false; inventory = false; shapeMenu = false; editorOpen = false; RebuildSolids(); finisherNoDataSaid = false; keeper = KeeperLook{}; journeyHard = kNormal; journeyFell = false; shifterMem.clear(); habits = Habits{}; shiftMore = 0; shiftRun = ShifterRun{}; shiftRun.rng = GetTickCount() | 1; shiftZone.clear(); shiftTries = -1; objects.reserve(objects.size() + 64); if (std::any_of(info.zones.begin(), info.zones.end(), [](const EnvZone& z) { return z.dark && z.shifter; })) ShifterReady();   // (made now, while it loads, not when it first appears)
        editClock = settings.timeOfDay; if (!info.keepClock) settings.timeOfDay = info.startHour;   // play starts at the world's start time
        inv = PlayInventory{}; bag.startWith(items); journeySlot = -1; if (flowGo < 0 && GearTest()) bag.wear(items, game.playGear, true); menuOn = false; menuHeld = MenuHeld{}; journeySlot = -1; playedSecs = 0; npcMet.clear(); DeathReset(); deathBlack = 0; deathShownT = 0; deathSkip = false; LoadDeathFinishers(); codexHas = CodexKnown{}; codexNew.clear(); codexAt = 0; codexFor = "\x01"; signId = 0; signT = 0; npcFrozen.clear(); npcLastMinute = -1; npcLastSaid.clear(); talk = TalkState{};   // (a journey: set by the title flow right after)
        breakRt.clear(); brkGone.clear(); physRt.clear(); physHome.clear(); CablesReset(); cableDraft.clear();
        debris.clear(); goneForGood.clear(); playerInvuln = 0; camShake = 0; countdownT = -1;
        takenByWorld.clear(); insideNow.clear(); firedOnce.clear(); teleportLock = 0; bigMsgT = 0; playStartWorld = CurrentWorld(); startEditCam = editCam;
        playSpawn = info.hasSpawn ? info.spawn : player.feet; playYaw = info.hasSpawn ? info.spawnYaw : player.yaw;
        UpdatePlayRules(); play = PlayState{}; play.start(player, playRules, playSpawn, playYaw);
        stepDist = 0; player.dashT = 0; LoadClipSounds(); clipPlayed.clear(); drawStageWas = WeaponDraw::Away; landWait = landHeard = 0; hitSoundSwing = -1; swingTrail.clear(); SoundsInBackground(clipSounds.files(), false);
        broken.clear(); heroCamSet = false; heroYawSet = false; heroSt = HeroState{}; heroRollOn = false; heroLedge = 0; heroCrouchOn = false; player.crouched = false; heroTargetOn = false; heroDraw = WeaponDraw{}; heroDrawIdle = 0; heroCombat = CombatState{}; heroFin = FinisherRun{}; dummyRt.clear(); looseParts.clear(); blood.clear(); swingTrail.clear(); arrows.clear(); heroBow = BowState{}; heroResting = false; zoneRun = ZoneRun{}; zoneTold = 0; bossEnd = BossEnd{}; bossId = 0; bossIn = 0; capeShapes.clear(); LoadEnemyMoves(); ContraptionsStop(); enemyRt.clear(); enemyEyesFx.clear(); heroUse = HeroUseRun{}; useAnim.clear(); found.clear(); foundT = 0; heroDrinkItem.clear(); heroFallTop = player.feet.y; heroKeysPrev = false; aimZoom = 0; finFlash = 0; finCamW = 0; finishersLoaded = false; bladePrevHas = false;
        stam.reset(playRules.maxStamina); mana = playRules.maxMana; hudHealthLag = play.health; hudStaminaLag = stam.value; quest = QuestNow{}; questLog = QuestLog{}; worldMaps.clear(); mapPicWorld.clear(); mapJobWorld.clear(); placesFound.clear(); ownMarkerOn = false; mapDirty = true;
        spellsKnown = SpellKnowledge{}; for (const SpellDef& sd : spellBook.defs) if (spellsKnown.learned.size() < 7) spellsKnown.learn(sd.id);   // (a play test from the editor: every spell; a journey: its talent's, set right after)
        doorWalk = DoorWalk{}; doorWalkNext = 0; shrines.clear(); shrineTo.clear(); shrineOpen = shrineArriving = false; shrineSayT = 0; shrineGlowT = -1; journeySavedAt = 0; skillProg = SkillProgress{}; skillProg.points = 5; menuSkill.clear(); webSel = webBowWas = -1; afterParryT = afterRollT = afterSpellT = afterSwapT = afterBladeT = 0; heroSwingMul = 1; heroSinceRoll = 9; heroGuardBroke = heroRollCut = heroRollAtk = webParryWas = false; WebBegin("swordsman"); if (flowGo < 0 && skillWeb.on()) { bag.gold = std::max(bag.gold, 5000); if (game.playGear.skills) WebAll(); }   // (a play test from the editor: 5 points to try; a journey: its own, set right after)
        wheelOn = false; wheelAmt = 0; wheelSel = -1; spellCool = wardLeft = lightLeft = manaWait = 0; heroLockId = 0; heroSwingSeen = -1; heroMoveSeen = Move::None;
        hudMapBuild = MinimapImage{}; hudMapShown = MinimapImage{}; hudMapRow = 0;
        if (flowGo < 0) EvStart();   // (a saved journey: LoadJourney starts them, right after this, with what already ran)
        if (grabMouse) { Capture(false); captureNext = true; }   // grabbed next frame, once the picture fills the window
        Toast(info.hasSpawn ? "Playing. Esc: menu, F5: back to the editor" : "Playing from where the camera was (set a spawn point in the Outliner). F5: back to the editor");
        BeginLoading();
    }

void App::StopPlay(bool quitBuilt) {
        SlowTimer slow{ this, "stopping play" };
        if (!playMode) return;
        MechStop(); menuOn = shrineOpen = false; menuHeld = MenuHeld{}; talk = TalkState{};
        StopRecording(true);   // (recording a replay: stopping play ends it - kept)
        if (bench.replay && (bench.on || bench.loading)) { bench.on = bench.loading = false; replayHeld = nullptr; weather.autoChange = playWeatherAuto; Toast("Replay benchmark stopped"); }   // (stopped by hand: no report)
        if (gameOnly && quitBuilt) { PostMessageA(hwnd, WM_CLOSE, 0, 0); return; }   // (a built game: stopping is quitting)
        if (!playStartWorld.empty() && playStartWorld != CurrentWorld()) {   // went through a teleporter: back to the world you were editing
            travelling = true; SaveWorld(); OpenWorld(playStartWorld); travelling = false; editCam = startEditCam;
        }
        RestoreBroken(); world->holds.clear(); CablesReset();   // broken blocks come back (cables hang still again)
        PhysicsHome();   // (what physics moved: back where it was put)
        for (LshSlot& sl : lshSlots) sl.staticOk = false; for (bool& o : cascStaticOk) o = false; edObjSig.clear();   // (the editor: every object stands still again - the baked shadows drawn with them)
        camShake = 0; countdownT = -1;
        playMode = false; paused = false; player = editCam; Capture(false); captureNext = false; platRun.clear();
        if (editClock >= 0) { settings.timeOfDay = editClock; editClock = -1; }   // (the editor's clock as it was)
        evHidden.clear(); evOff.clear(); evLocked.clear(); evHeld.clear(); evKick.clear(); evFlash.clear(); turnPlace.clear(); turnWait.clear(); pressT.clear(); plateDown.clear(); RebuildSolids(); worldMem.clear();
        if (!gameOnly) Toast("Back in the editor");
    }

void App::PlayHud(ImDrawList* dl) {
        const float W = (float)rw, H = (float)rh, ui = settings.uiScale;
        DummyHud(dl);
        if (finFlash > 0.001f) dl->AddRectFilled(ImVec2(vx, vy), ImVec2(vx + W, vy + H), IM_COL32(255, 255, 255, (int)(std::min(1.f, finFlash * 2.5f) * settings.flashes * 255)));   // (a finisher's white flash)
        const bool dsMsg = false;
        if (play.hurtFlash > 0) {   // red edges when hurt
            ImU32 r = IM_COL32(200, 0, 0, (int)(play.hurtFlash / 0.4 * 120 * (0.35 + 0.65 * settings.flashes))), z = IM_COL32(200, 0, 0, 0); float e = 90 * ui;
            dl->AddRectFilledMultiColor(ImVec2(vx, vy), ImVec2(vx + W, vy + e), r, r, z, z);
            dl->AddRectFilledMultiColor(ImVec2(vx, vy + H - e), ImVec2(vx + W, vy + H), z, z, r, r);
            dl->AddRectFilledMultiColor(ImVec2(vx, vy), ImVec2(vx + e, vy + H), r, z, z, r);
            dl->AddRectFilledMultiColor(ImVec2(vx + W - e, vy), ImVec2(vx + W, vy + H), z, r, r, z);
        }
        if (deathFin.which < 0 && !play.dead()) { ShrineSays(dl); GameHud(dl); }   // (Lorey's HUD: health, stamina, mana, the minimap and quest, lock-on, the finisher prompt; app_hud.cpp)
        if (playMode && talk.fade > 0) TalkDraw(dl);   // (talking: the dialogue box; app_talk.cpp)
        SceneDraw(dl);   // (a boss's scene: his name, skipping it; app_cutscene.cpp)
        if (bigMsgT > 0 && !bigMsg.empty() && !dsMsg) {   // a trigger zone's message, big in the middle
            float a = std::min(1.f, bigMsgT / 0.6f);
            ImGui::PushFont(nullptr, ImGui::GetFontSize() * 1.8f); ImVec2 ts = ImGui::CalcTextSize(bigMsg.c_str()); ImVec2 p(vx + (W - ts.x) * 0.5f, vy + H * 0.25f);
            dl->AddRectFilled(ImVec2(p.x - 18, p.y - 10), ImVec2(p.x + ts.x + 18, p.y + ts.y + 10), IM_COL32(0, 0, 0, (int)(130 * a)), 6.f);
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), p, IM_COL32(255, 255, 255, (int)(255 * a)), bigMsg.c_str()); ImGui::PopFont();
        }
        DeathScreen(dl);
    }

bool App::Tile(const char* id, ImVec2& p, float s, bool selected) {   // a square button; returns true when clicked
        p = ImGui::GetCursorScreenPos();
        bool clicked = ImGui::InvisibleButton(id, ImVec2(s, s), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        bool hov = ImGui::IsItemHovered();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + s, p.y + s), hov ? IM_COL32(80, 90, 120, 255) : IM_COL32(45, 45, 50, 255), 3.f);
        if (selected) dl->AddRect(p, ImVec2(p.x + s, p.y + s), IM_COL32(255, 255, 255, 255), 3.f, 2.f, 0);
        return clicked;
    }

void App::TextureImage(int layer, ImVec2 p, float s, float pad) {
        ImDrawList* dl = ImGui::GetWindowDrawList(); dl->AddCallback(PointSampling, nullptr);
        dl->AddImage(Icon(layer), ImVec2(p.x + pad, p.y + pad), ImVec2(p.x + s - pad, p.y + s - pad));
        dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    }

void App::MakeBlockFrom(const std::string& tex, ImportAs as) {
        BlockId id = AIR; ChangeBlocks([&] { id = reg.add(Library::blockFromTexture(reg, tex, as)); });
        library.saveBlocks(reg);
        if (id && screen == Screen::Game) hotbar[hotSel] = id;
        if (id) Toast("Made the block \"" + reg.get(id).name + "\"" + (screen == Screen::Game ? " (it is in your hotbar)" : ""));
    }

void App::EditBlock(BlockId id) {
        draftId = id; draft = reg.get(id); pickSlot = -1; editorOpen = true;
        const auto& f = draft.faces; const auto& vy = draft.vary; const auto& gl = draft.glow;   // (faces only count as the same with the same variation and glow too)
        auto same = [&](int a, int b) { return f[a] == f[b] && vy[a] == vy[b] && gl[a] == gl[b]; };
        bool sidesSame = same(F_PX, F_NX) && same(F_PX, F_PZ) && same(F_PX, F_NZ);
        faceMode = sidesSame && same(F_PY, F_PX) && same(F_NY, F_PX) ? 0 : sidesSame ? 1 : 2;
    }

void App::NewBlock() {
        draftId = AIR; draft = BlockDef{}; draft.name = reg.uniqueName("New block"); pickSlot = -1; faceMode = 0; editorOpen = true;
        std::string first = reg.textureCount() > 1 ? reg.image(1).name : "";
        for (auto& f : draft.faces) f = first;
    }


void App::EnvCombo(const char* label, std::string& key) {
        const auto& types = envTypes(); int cur = std::max(0, findEnv(key));
        if (ImGui::BeginCombo(label, types[cur].name.c_str())) {
            for (int i = 0; i < (int)types.size(); i++) if (ImGui::Selectable(types[i].name.c_str(), i == cur)) key = types[i].key;
            ImGui::EndCombo();
        }
    }

bool App::ZoneFields(EnvZone& z) {   // returns true when "Delete" was clicked
        float ui = settings.uiScale; I3 here = Here(); bool del = false;
        Prop("Name"); ImGui::InputText("##name", &z.name);
        Prop("Air"); { std::string was = z.env; EnvCombo("##air", z.env); if (z.env == "dark" && was != "dark" && !z.dark) { z.dark = true; if (z.look.empty()) z.look = "Dark zone"; } }   // (picking the dark air ticks Dark zone)
        Prop("Look"); LookCombo("##look", z.look, true);
        Prop("Dark zone"); if (ImGui::Checkbox("##dark", &z.dark) && z.dark) { z.env = "dark"; z.look = "Dark zone"; }   // (Lorey's swallowed lands: its air and look to start from)
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lorey's dark zones: the colour drains out, fog thickens toward its middle, a wall of fog\nwhere it starts, outlines and a violet rim on everything, Wren's lantern pushing it back.");
        if (z.dark) {
            Prop("Deepest after"); ImGui::SliderFloat("##deep", &z.deep, 4, 200, "%.0f blocks from its side");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The edge is like the Twilight Realm (you see far, everything grey); the fog\nthickens into Silent Hill fog this far in from its sides.");
            Prop("The Shifter"); ImGui::Checkbox("hunts him in here", &z.shifter); if (ImGui::IsItemHovered()) ImGui::SetTooltip("It watches from behind trees and walls, never moves while he looks, comes nearer\nand turns into him. Its numbers: the Enemies window, The Shifter.");
            Prop("Outlines"); { const char* oc[2] = { "Purple", "Black" }; ImGui::SetNextItemWidth(160 * ui); ImGui::Combo("##dkol", &info.darkOutline, oc, 2); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Every dark zone's outline colour (Lorey's two pictures).");
        }
        if (z.dark) { Prop("Its beacon"); BeaconField(z); }
        if (z.drawn()) {
            Prop("From height"); ImGui::InputInt("##fromy", &z.lo.y); Prop("Up to height"); ImGui::InputInt("##toy", &z.hi.y);
            Hint("Its outline is drawn on the map (%d corners).", (int)z.pts.size());
            if (ImGui::SmallButton("Open the Map editor")) { mapEdWin = true; mapEdTool = 0; mapEdSelKind = 4; mapEdSel = (int)(&z - info.zones.data()); }
            if (FlowButton("Back to a box", true)) z.pts.clear();
        } else {
            Prop("From"); ImGui::InputInt3("##from", &z.lo.x);
            Prop("To"); ImGui::InputInt3("##to", &z.hi.x);
            if (ImGui::SmallButton("From = here")) z.lo = here;
            if (FlowButton("To = here", true)) z.hi = here;
        }
        if (FlowButton("Go there", true)) { player.feet = { (z.lo.x + z.hi.x) * 0.5 + 0.5, (double)std::min(z.lo.y, z.hi.y), (z.lo.z + z.hi.z) * 0.5 + 0.5 }; player.flying = true; }
        if (FlowButton("Delete", true)) del = true;
        if (!z.look.empty()) { ImGui::Separator(); LookEditor(z.look); }
        if (z.lo.x > z.hi.x) std::swap(z.lo.x, z.hi.x);
        if (z.lo.y > z.hi.y) std::swap(z.lo.y, z.hi.y);
        if (z.lo.z > z.hi.z) std::swap(z.lo.z, z.hi.z);
        return del;
    }

void App::AddZoneHere() {
        I3 here = Here();
        info.zones.push_back({ "Zone " + std::to_string(info.zones.size() + 1), "space", { here.x - 8, here.y - 4, here.z - 8 }, { here.x + 8, here.y + 12, here.z + 8 } });
        sel = Sel::Zone; selIndex = (int)info.zones.size() - 1;
    }

void App::SetLightStyle(LightStyle s) {
        if (s == info.lightStyle) return;
        info.lightStyle = s; lampScanAge = 99;
        for (LshSlot& sl : lshSlots) { sl.staticOk = false; sl.valid = false; } for (bool& o : cascStaticOk) o = false; for (bool& v : cascValid) v = false;   // (every shadow drawn again the new way)
        Toast(std::string("Lighting: ") + lightStyleName(s));
    }

void App::EnvBody() {
        Prop("Lighting style");
        if (ImGui::BeginCombo("##lstyle", lightStyleName(info.lightStyle))) {
            for (int k = 0; k < (int)LightStyle::COUNT; k++) { if (ImGui::Selectable(lightStyleName((LightStyle)k), (int)info.lightStyle == k)) SetLightStyle((LightStyle)k); if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", lightStyleHint((LightStyle)k)); }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", lightStyleHint(info.lightStyle));
        Prop("Smooth ground");
        if (ImGui::BeginCombo("##smlook", info.smoothFaceted ? "Faceted" : "Rounded")) {
            if (ImGui::Selectable("Faceted", info.smoothFaceted)) info.smoothFaceted = true;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Flat triangles with sharp edges: the angular, low-poly look of Prime Hunters.");
            if (ImGui::Selectable("Rounded", !info.smoothFaceted)) info.smoothFaceted = false;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Softly shaded, rolling hills: the look of 7 Days to Die.");
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How blocks ticked Smooth (Blocks > edit a block) look in this world.");
        Prop("Air"); { std::string was = info.environment; EnvCombo("##air", info.environment);
            if (info.environment == "dark" && was != "dark") info.look = "Dark zone";   // (the whole world a dark zone: its look too, as a zone gets)
            if (info.environment == "dark") ImGui::TextDisabled("The whole world is a dark zone (its edge: far-seeing). For fog that\nthickens deeper in, add a zone and tick Dark zone."); }
        Hint("The air of this whole world. Zones (in the Outliner) can have their own.");
        Hint("You are in: %s", envState.inZone ? ("the zone \"" + envState.zoneName + "\"").c_str() : "the world's own air");
        Prop("Nights"); ImGui::SliderFloat("##nd", &info.nightDark, 0, 1, info.nightDark < 0.2f ? "bright" : info.nightDark > 0.9f ? "pitch dark" : info.nightDark > 0.6f ? "dark %.2f" : "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How dark nights are: the moon's light, the night sky's glow, and how much the eye (and eye adaptation) brightens them.\nDark: you need lights, glowing blocks and the visor to see.");
        ImGui::Checkbox("True darkness", &info.trueDark);
        Hint("No sky light under roofs and in caves: only lights, lamps and glowing things light them (it fades in near openings).");
        if (info.trueDark) {
            Prop("Least light inside"); ImGui::SliderFloat("##minl", &info.minLight, 0, 1, info.minLight <= 0.001f ? "none (pitch dark)" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Closed spaces (under roofs, in caves) are never darker than this, even with no lights at all.\nThe open air isn't changed.");
            if (info.minLight > 0) {
                float c[3] = { ((info.minLightColor >> 16) & 255) / 255.f, ((info.minLightColor >> 8) & 255) / 255.f, (info.minLightColor & 255) / 255.f }; Prop("... its colour");
                if (ImGui::ColorEdit3("##minlc", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel)) info.minLightColor = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255);
            }
        }
        {   // the clock when the world opens
            int hm = (int)std::lround(info.startHour * 60) % (24 * 60); char lab[32]; snprintf(lab, sizeof lab, "%02d:%02d", hm / 60, hm % 60);
            Prop("Starts at"); ImGui::BeginDisabled(info.keepClock); ImGui::SliderFloat("##sth", &info.startHour, 0, 23.99f, lab); ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("The time of day when the world opens in the editor and when play starts.");
            ImGui::SameLine(); if (ImGui::SmallButton("Now")) info.startHour = settings.timeOfDay;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Use the time it is right now");
            Prop("Keep the clock running"); ImGui::Checkbox("##kclk", &info.keepClock);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: the world opens at whatever time it was when you left it (the day cycle goes on).\nOff: always at the start time.");
        }
        if (ImGui::Button("Add a zone around me")) AddZoneHere();
        ImGui::Separator();
        Prop("Look"); LookCombo("##wlook", info.look, false);
        Hint("How the picture is \"developed\": tone curve, exposure, glow, colours. A zone can have its own (it fades in as you walk in).");
        LookEditor(info.look);
    }

void App::LookCombo(const char* id, std::string& name, bool allowNone) {
        std::string shown = name.empty() ? std::string("(the world's)") : name;
        if (ImGui::BeginCombo(id, shown.c_str())) {
            if (allowNone && ImGui::Selectable("(the world's)", name.empty())) name.clear();
            for (const auto& n : looks.names()) {
                bool own = false; for (const auto& l : looks.looks) if (l.name == n) own = true;
                bool preset = false; for (const auto& p : lookPresets()) if (p.name == n) preset = true;
                std::string lbl = n + (own && preset ? "  (changed)" : own ? "  (yours)" : "");
                if (ImGui::Selectable(lbl.c_str(), n == name)) name = n;
            }
            ImGui::EndCombo();
        }
    }

void App::LookEditor(std::string& name) {
        if (name.empty()) return;
        ImGui::PushID("lookedit"); ImGui::PushID(name.c_str());
        ColorLook* own = OwnLook(name); const ColorLook* preset = nullptr; for (const auto& p : lookPresets()) if (p.name == name) preset = &p;
        ColorLook L = own ? *own : looks.get(name); bool ch = false;
        if (ImGui::TreeNodeEx("Edit this look", ImGuiTreeNodeFlags_SpanAvailWidth)) {
            auto col = [&](const char* id, uint32_t& c) {
                float f[3] = { ((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f };
                if (ImGui::ColorEdit3(id, f, ImGuiColorEditFlags_NoInputs)) { c = ((uint32_t)std::lround(f[0] * 255) << 16) | ((uint32_t)std::lround(f[1] * 255) << 8) | (uint32_t)std::lround(f[2] * 255); ch = true; }
            };
            int cv = (int)L.curve; Prop("Tone curve");
            if (ImGui::Combo("##curve", &cv, "Classic (the old one)\0Film (bright colours turn white, like film)\0Neutral (true colours)\0")) { L.curve = (ToneCurve)cv; ch = true; }
            Prop("Exposure"); ch |= ImGui::SliderFloat("##exp", &L.exposure, -3, 3, "%+.2f stops");
            Prop("Eye adaptation"); ch |= ImGui::SliderFloat("##adapt", &L.adapt, 0, 1, L.adapt <= 0 ? "off" : "%.2f");
            if (L.adapt > 0) { Prop("... how fast"); ch |= ImGui::SliderFloat("##adsp", &L.adaptSpeed, 0.1f, 6, "%.1f"); }
            Prop("Contrast"); ch |= ImGui::SliderFloat("##con", &L.contrast, 0.5f, 1.8f, "%.2f");
            Prop("Colourfulness"); ch |= ImGui::SliderFloat("##sat", &L.saturation, 0, 2, "%.2f");
            Prop("Warmth"); ch |= ImGui::SliderFloat("##warm", &L.warmth, -1, 1, "%+.2f");
            Prop("Shadows colour"); col("##shc", L.shadows); ImGui::SameLine(); ImGui::SetNextItemWidth(-1); ch |= ImGui::SliderFloat("##sha", &L.shadowsAmount, 0, 1, L.shadowsAmount <= 0 ? "none" : "%.2f");
            Prop("Highlights colour"); col("##hic", L.highlights); ImGui::SameLine(); ImGui::SetNextItemWidth(-1); ch |= ImGui::SliderFloat("##hia", &L.highlightsAmount, 0, 1, L.highlightsAmount <= 0 ? "none" : "%.2f");
            Prop("Glow strength"); ch |= ImGui::SliderFloat("##bl", &L.bloom, 0, 3, "%.2f");
            Prop("Glow size"); ch |= ImGui::SliderFloat("##bls", &L.bloomSize, 0.5f, 2, "%.2f");
            Prop("Lens fringes"); ch |= ImGui::SliderFloat("##fr", &L.fringes, 0, 1, L.fringes <= 0 ? "none" : "%.2f");
            Prop("Film grain"); ch |= ImGui::SliderFloat("##gr", &L.grain, 0, 1, L.grain <= 0 ? "none" : "%.2f");
            Prop("Dark corners"); ch |= ImGui::SliderFloat("##vig", &L.vignette, 0, 1, "%.2f");
            ImGui::SeparatorText("The air");
            Prop("Fog"); ch |= ImGui::SliderFloat("##fog", &L.fog, 0, 0.15f, L.fog <= 0 ? "none" : "%.3f");
            if (L.fog > 0) {
                Prop("Fog colour"); col("##fogc", L.fogColor); ImGui::SameLine(); ImGui::SetNextItemWidth(-1); ch |= ImGui::SliderFloat("##fogg", &L.fogGlow, 0, 1, L.fogGlow <= 0 ? "no glow" : "glows %.2f");
                Prop("Thins out above"); ch |= ImGui::SliderFloat("##fogh", &L.fogHeight, -64, 256, "Y %.0f");
                Prop("... over"); ch |= ImGui::SliderFloat("##fogt", &L.fogThin, 0, 64, L.fogThin <= 0 ? "the same everywhere" : "%.0f blocks");
            }
            Prop("Lights in the air"); ch |= ImGui::SliderFloat("##lfog", &L.lightFog, 0, 3, L.lightFog <= 0 ? "none" : "%.2f");
            Hint("Lights glow in the fog and haze; spotlights make beams (with their shadows).");
            Prop("Bounce light"); ch |= ImGui::SliderFloat("##bnc", &L.bounce, 0, 3, L.bounce <= 0 ? "none" : "%.2f");
            Prop("Lens flare"); ch |= ImGui::SliderFloat("##flr", &L.flare, 0, 2, L.flare <= 0 ? "none" : "%.2f");
            if (ch) { L.name = name; if (own) *own = L; else looks.looks.push_back(L); looksDirty = true; own = OwnLook(name); }
            static char newName[64] = "";
            if (ImGui::SmallButton("Copy as a new look")) { ColorLook c = L; int n = 1; do c.name = name + " " + std::to_string(++n); while (looks.find(c.name)); looks.looks.push_back(c); name = c.name; looksDirty = true; }
            if (own && preset && FlowButton("Back to the preset", true)) { looks.looks.erase(looks.looks.begin() + (own - looks.looks.data())); looksDirty = true; own = nullptr; }
            if (own && !preset) {
                ImGui::SetNextItemWidth(150 * settings.uiScale); ImGui::InputTextWithHint("##rn", "new name", newName, sizeof newName); ImGui::SameLine();
                if (ImGui::SmallButton("Rename") && newName[0] && !looks.find(newName)) {
                    std::string old = name, nn = newName; own->name = nn; newName[0] = 0;
                    if (info.look == old) info.look = nn; for (auto& z : info.zones) if (z.look == old) z.look = nn;
                    name = nn; looksDirty = true;
                }
                if (FlowButton("Delete look", true)) {
                    std::string old = name; looks.looks.erase(looks.looks.begin() + (own - looks.looks.data()));
                    if (info.look == old) info.look = "Natural"; for (auto& z : info.zones) if (z.look == old) z.look.clear();
                    looksDirty = true;
                }
            }
            ImGui::TreePop();
        }
        ImGui::PopID(); ImGui::PopID();
    }

void App::WeatherBody() {
        Hint("This world's weather (it fades over in about 20 seconds):");
        const auto& types = weatherTypes();
        for (int i = 0; i < (int)types.size(); i++) if (ImGui::RadioButton(types[i].name.c_str(), weather.target == i)) weather.set(i, false);
        ImGui::Separator();
        ImGui::Checkbox("Weather changes by itself", &weather.autoChange);
        if (weather.autoChange) Hint("Next change in about %d minutes.", (int)(weather.secondsToChange() / 60) + 1);
        ImGui::SeparatorText("Fog in the hills"); HillFog& H = info.hillFog; ImGui::PushID("hillfog");
        Hint("Banks of cloud hanging on the slopes: the valley below stays clear, the ridges look out above.");
        Prop("How thick"); if (ImGui::SliderFloat("##amt", &H.amount, 0, 1, H.amount <= 0 ? "none" : "%.2f") && H.amount > 0 && settings.groundFog <= 0) Toast("Ground fog is off in the options: no fog shows at all");
        ImGui::BeginDisabled(H.amount <= 0);
        Prop("From height"); if (ImGui::DragFloat("##lo", &H.low, 0.5f, -200, 400, "%.0f")) H.high = std::max(H.high, H.low + 2);
        Prop("To height"); if (ImGui::DragFloat("##hi", &H.high, 0.5f, -198, 500, "%.0f")) H.low = std::min(H.low, H.high - 2);
        const float y = (float)std::floor(player.eye().y); if (ImGui::SmallButton("From where I am")) { const float t = H.high - H.low; H.low = y; H.high = y + std::max(8.f, t); } ImGui::SameLine(0, 4); if (ImGui::SmallButton("Up to where I am")) { H.high = y; H.low = std::min(H.low, y - 8); } ImGui::SameLine(); ImGui::TextDisabled("(you: %.0f)", y);
        Prop("Closed"); ImGui::SliderFloat("##cov", &H.cover, 0.1f, 1, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Left: a few torn scraps. Right: one long bank all around.");
        Prop("Banks"); ImGui::SliderFloat("##pat", &H.patch, 20, 400, "%.0f blocks wide"); Prop("Creeps"); ImGui::SliderFloat("##dri", &H.drift, 0, 5, "%.1f");
        Prop("Comes and goes"); ImGui::Checkbox("##com", &H.comes); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Only in the morning, a little in the evening, and in or after rain");
        ImGui::EndDisabled(); ImGui::PopID();
    }

void App::ShapeMenu() {
        float ui = settings.uiScale, s = 64 * ui; const int cols = 9; const Shapes& S = Shapes::get();
        Center(ImVec2(0, 0));
        ImGui::Begin("Shapes###shapes", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize);
        BlockId held = hotbar[hotSel];
        if (!reg.has(held)) { ImGui::Text("Put a block into this hotbar slot first (press E)."); ImGui::End(); return; }
        const BlockDef& d = reg.get(held); int cur = resolveShape(held, d);
        ImGui::Text("Shapes for %s", d.name.c_str()); ImGui::SameLine(); ImGui::TextDisabled("(%d shapes, each in 24 rotations)", Shapes::get().count() - 1);
        ImGui::SetNextItemWidth(260 * ui); ImGui::InputTextWithHint("##search", "Search shapes...", &shapeSearch);
        std::vector<std::string> cats = S.categories(); cats.insert(cats.begin(), "All");
        if (ImGui::BeginTabBar("cats")) {
            for (int i = 0; i < (int)cats.size(); i++) if (ImGui::BeginTabItem(cats[i].c_str())) { shapeCat = i; ImGui::EndTabItem(); }
            ImGui::EndTabBar();
        }
        auto lower = [](std::string t) { for (auto& ch : t) ch = (char)std::tolower((unsigned char)ch); return t; };
        std::string q = lower(shapeSearch);
        ImGui::BeginChild("grid", ImVec2(GridChildWidth(s, cols), (s + ImGui::GetStyle().ItemSpacing.y) * 5 + 12), ImGuiChildFlags_Borders);
        int n = 0;
        for (int id = 1; id < S.count(); id++) {
            const ShapeInfo& si = S.info(id);
            if (shapeCat > 0 && shapeCat < (int)cats.size() && si.category != cats[shapeCat] && q.empty()) continue;
            if (!q.empty() && lower(si.name).find(q) == std::string::npos) continue;
            ImGui::PushID(id); ImVec2 p;
            if (Tile("s", p, s, id == cur)) { hotbar[hotSel] = makeBlock(typeOf(held), id); manualRot = false; shapeMenu = false; Capture(true); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", si.name.c_str());
            ShapeIcon(ImGui::GetWindowDrawList(), d, makeBlock(typeOf(held), id), ImVec2(p.x + s * 0.5f, p.y + s * 0.5f), s * 0.72f);
            ImGui::PopID();
            if (++n % cols) ImGui::SameLine();
        }
        if (!n) ImGui::TextDisabled("No shape is called that.");
        ImGui::EndChild();
        ImGui::TextDisabled("Click a shape to build with it.   In the world: R turns it, Shift+R tips it over, G back to automatic,\nCtrl + middle click copies a placed block's shape and rotation.   Q or Esc closes this.");
        ImGui::End();
    }

void App::BlockEditor() {
        float W = 460 * settings.uiScale; Center(ImVec2(W, 0)); ImGui::SetNextWindowSizeConstraints(ImVec2(W, 0), ImVec2(W, FLT_MAX));
        ImGui::Begin(draftId ? "Edit block###editor" : "New block###editor", &editorOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize);
        BlockEditorBody();
        ImGui::End();
    }

void App::BlockEditorBody() {
        float ui = settings.uiScale;
        for (int f = 0; f < 6; f++) { int t = reg.textureIndex(draft.faces[f]); draft.tex[f] = t < 0 ? 0 : t; int o = draft.overlay[f].empty() ? -1 : reg.textureIndex(draft.overlay[f]); draft.overlayTex[f] = o > 0 ? o : 0; }
        // the preview on top (in the middle), then one row per setting: label left, field right
        float pv = std::min(120 * ui, ImGui::GetContentRegionAvail().x);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, (ImGui::GetContentRegionAvail().x - pv) * 0.5f));
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + pv, p.y + pv), IM_COL32(30, 32, 38, 255), 4.f);
        ShapeIcon(ImGui::GetWindowDrawList(), draft, AIR, ImVec2(p.x + pv * 0.5f, p.y + pv * 0.5f), pv * 0.75f);
        ImGui::Dummy(ImVec2(pv, pv));
        Prop("Name"); ImGui::InputText("##name", &draft.name);
        Prop("Folder");
        { float bw = ImGui::GetFrameHeight(); ImGui::SetNextItemWidth(std::max(20.f, ImGui::GetContentRegionAvail().x - bw - 2)); ImGui::InputText("##cat", &draft.category); ImGui::SameLine(0, 2);
          if (ImGui::BeginCombo("##folders", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft)) {   // the block's folder in the asset browser
              for (const std::string& c : BlockCategories()) if (ImGui::Selectable(c.c_str(), c == draft.category)) draft.category = c;
              ImGui::EndCombo();
          } }
        int shape = (int)draft.shape; const char* shapes[] = { "Full block", "Cross plane (flowers, tall grass)", "Flat plane (ladders, vines, posters)" };
        Prop("Shape");
        if (ImGui::Combo("##shape", &shape, shapes, 3)) {
            draft.shape = (Shape)shape;
            if (draft.shape != Shape::Cube) { draft.render = Render::Cutout; draft.solid = false; faceMode = 0; for (auto& f : draft.faces) f = draft.faces[0]; }
            else { draft.solid = true; draft.render = reg.image(draft.tex[0]).transparent ? Render::Cutout : Render::Opaque; }
        }
        if (draft.shape == Shape::Cube) {
            bool see = draft.render == Render::Cutout;
            Prop("See-through"); if (ImGui::Checkbox("##see", &see)) draft.render = see ? Render::Cutout : Render::Opaque;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The picture's transparent pixels are see-through.");
            if (see) { Prop("Hide inner sides"); ImGui::Checkbox("##cull", &draft.cullSame); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Hide the sides between two of these, like glass."); }
            Prop("Solid"); ImGui::Checkbox("##solid", &draft.solid); if (ImGui::IsItemHovered()) ImGui::SetTooltip("You bump into it.");
        }
        Prop("Glows"); ImGui::SliderInt("##light", &draft.light, 0, 15, draft.light ? "light level %d" : "no");
        if (!draft.light && draft.autoLight && !draft.liquid) Hint(draft.autoReal ? "It glows from its texture's emission map, as a real-time light: switch that in the texture's material (Real-time light)." : "It glows from its texture's emission map, with the classic spreading light: switch that in the texture's material (Real-time light).");
        if (draft.light && !draft.liquid) {
            Prop("Real light"); ImGui::Checkbox("##reallight", &draft.realLight);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: with the game's \"Lamp blocks\" set to real light, it lights things like a lamp, by direction, with shadows.\nOff: the classic light that spreads block by block (good for big glowing areas, many lights at once).");
        }
        if (draft.light) {
            float col[3] = { ((draft.lightColor >> 16) & 255) / 255.f, ((draft.lightColor >> 8) & 255) / 255.f, (draft.lightColor & 255) / 255.f };
            Prop("Light colour");
            if (ImGui::ColorEdit3("##lcol", col, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel))
                draft.lightColor = ((uint32_t)std::lround(col[0] * 255) << 16) | ((uint32_t)std::lround(col[1] * 255) << 8) | (uint32_t)std::lround(col[2] * 255);
        }
        Prop("Surface");
        if (ImGui::BeginCombo("##surf", draft.surface.empty() ? "(none)" : draft.surface.c_str())) {
            if (ImGui::Selectable("(none)", draft.surface.empty())) draft.surface.clear();
            for (const Surface& x : surfaces.list) if (ImGui::Selectable(x.name.c_str(), draft.surface == x.name)) draft.surface = x.name;
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("What it is made of: Samus's steps, jumps, landings and rolling on it sound like it (Player > Surfaces).");
        Prop("Sways in the wind"); ImGui::Checkbox("##waves", &draft.waves);
        Prop("Path"); ImGui::Checkbox("##pathblock", &draft.path);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A path: NPCs walking somewhere look for blocks like this and follow them, and only leave them for the last part.");
        Prop("Climbable"); ImGui::Checkbox("##climbable", &draft.climbable);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The hero can climb its sides, in any shape (vines, rough rock): walk into it or jump at it, two blocks high or more.\nBlocks in the Ladder shape can always be climbed.");
        Prop("Can be shot to pieces"); ImGui::DragFloat("##breaks", &draft.breaks, 0.5f, 0, 10000, draft.breaks <= 0 ? "no" : "takes %.0f damage"); draft.breaks = std::max(0.f, draft.breaks);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How much damage it takes until it breaks (0: never). A mech's minigun does a little with every shot, a flak shell a lot, and less to the blocks around.\nWhat no longer hangs together with a block that can't break falls down. Everything comes back when play ends.");
        Prop("Mechs walk through"); ImGui::Checkbox("##flimsy", &draft.flimsy); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Leaves, wood: a mech simply walks through it, and it breaks.");
        Prop("Smooth"); ImGui::Checkbox("##smooth", &draft.smooth);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Smooth terrain: next to each other these melt into slopes and hills (like 7 Days to Die), and you walk and roll on the real slopes.\nOther blocks next to them stay square, so buildings still look built. For ground: dirt, grass, rock, sand, snow...\nThe look (faceted or rounded) is per world: in its Air (environment) settings, under the lighting style.");
        { Prop("Show on map"); bool on = shownOnMap(draft); if (ImGui::Checkbox("##onmap", &on)) draft.onMap = on ? 1 : 0;
          if (draft.onMap >= 0) { ImGui::SameLine(); if (ImGui::SmallButton("auto##onmap")) draft.onMap = -1; }
          if (ImGui::IsItemHovered() || ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) ImGui::SetTooltip("Whether it shows on the map. Left alone, trees and leaves don't (swaying see-through blocks, and blocks named log, leaves, trunk, bark, branch); everything else does.\nThe ground under a hidden block still shows, and looking around goes through it."); }
        Prop("Connects to neighbours"); ImGui::Checkbox("##conn", &draft.connects);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Its texture creeps over the blocks beside it (any block, on the same surface) with a jagged border in its own pixels.\nTwo connecting blocks creep into each other; two that don't keep a straight seam. (Graphics: Connected textures)");
        if (draft.connects) { Prop("Connect width"); ImGui::SliderInt("##connw", &draft.connectWidth, 1, 8, "%d pixels"); }
        Prop("Grass blades"); ImGui::Checkbox("##grassb", &draft.grass);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Blades grow on its top: one pixel wide, coloured like the top texture's pixels, swaying, leaning out over edges. (Graphics: Grass blades)");
        if (draft.grass) { Prop("Blade height"); ImGui::SliderFloat("##grassh", &draft.grassHeight, 0.05f, 1.5f, "%.2f blocks"); Prop("Blade density"); ImGui::SliderFloat("##grassd", &draft.grassDensity, 0.05f, 1, "%.2f"); }
        Prop("Shininess"); ImGui::SliderFloat("##shine", &draft.shine, 0, 1, draft.shine <= 0 ? "matt" : "%.2f");
        {   // roughness: its own, or what its textures say (Materials)
            bool own = draft.roughness >= 0; Prop("Own roughness");
            if (ImGui::Checkbox("##ownrough", &own)) draft.roughness = own ? 0.3f : -1.f;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: the roughness its textures have (Materials).\nOn: this block's own, for every side.");
            if (own) { Prop("Roughness"); ImGui::SliderFloat("##rough", &draft.roughness, 0, 1, draft.roughness <= 0.001f ? "sharp" : "%.2f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("How blurry its reflections are: 0 sharp (polished stone, glass), higher: glossy and soft (brushed metal, wet rock, plastic)."); }
        }
        {   // its textures' own material (shiny, metal ...): shown here, so a "matt" block that still reflects isn't a mystery
            std::vector<std::string> seen;
            for (const std::string& t : draft.faces) if (!t.empty() && std::find(seen.begin(), seen.end(), t) == seen.end()) seen.push_back(t);
            for (const std::string& t : seen) {
                TexMaterial m = materials.of(t); if (m.shine <= 0 && m.metal <= 0) continue;
                bool guessed = !materials.set.count(t);
                ImGui::PushID(t.c_str());
                ImGui::TextColored(ImVec4(1, 0.8f, 0.4f, 1), "Its texture \"%s\" is %s%s%s", t.c_str(), m.metal > 0 ? "metal" : "", m.metal > 0 && m.shine > 0 ? ", " : "", m.shine > 0 ? "shiny" : "");
                if (guessed) { ImGui::SameLine(); ImGui::TextDisabled("(guessed from its name)"); }
                Prop("Texture: shiny"); if (ImGui::SliderFloat("##tsh", &m.shine, 0, 1, m.shine <= 0 ? "matt" : "%.2f")) { materials.put(t, m); SaveMaterials(); }
                Prop("Texture: metal"); if (ImGui::SliderFloat("##tme", &m.metal, 0, 1, m.metal <= 0 ? "no" : "%.2f")) { materials.put(t, m); SaveMaterials(); }
                if (ImGui::SmallButton("Make it matt")) { m.shine = 0; m.metal = 0; materials.put(t, m); SaveMaterials(); }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("No shine and no metal on this texture (every block using it).");
                ImGui::PopID();
            }
        }
        Prop("Mirror"); ImGui::Checkbox("##mirror", &draft.mirror);
        Prop("Textures turn with it"); ImGui::Checkbox("##texturns", &draft.texTurns);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: a turned block (R while placing) turns its textures too: a log on its side shows its rings at the ends.\nOff: the textures stay lined up with the world (grass stays on top).");
        if (draft.shape != Shape::Cube) Hint(draft.shape == Shape::Cross ? "Stands in the middle of its block. You walk through it." : "Sticks to the side of the block you click on. You walk through it.");

        ImGui::Separator();
        // texture slots
        struct Slot { const char* label; std::vector<int> faces; };
        std::vector<Slot> slots;
        if (draft.shape != Shape::Cube) slots = { { "Picture", { 0, 1, 2, 3, 4, 5 } } };
        else {
            const char* modes[] = { "Same picture on every side", "Top, bottom and sides", "Every side different" };
            Prop("Textures"); ImGui::Combo("##faces", &faceMode, modes, 3);
            if (faceMode == 0) slots = { { "All sides", { 0, 1, 2, 3, 4, 5 } } };
            else if (faceMode == 1) slots = { { "Top", { F_PY } }, { "Sides", { F_PX, F_NX, F_PZ, F_NZ } }, { "Bottom", { F_NY } } };
            else slots = { { "Top", { F_PY } }, { "Bottom", { F_NY } }, { "North (-Z)", { F_NZ } }, { "South (+Z)", { F_PZ } }, { "East (+X)", { F_PX } }, { "West (-X)", { F_NX } } };
        }
        float ts = 64 * ui;
        for (int i = 0; i < (int)slots.size(); i++) {
            if (i) Flow(ts);   // texture slots wrap to the next line when the panel is narrow
            ImGui::PushID(i); ImGui::BeginGroup();
            ImVec2 tp; if (Tile("slot", tp, ts)) { pickSlot = i; ImGui::OpenPopup("pick"); }
            TextureImage(draft.tex[slots[i].faces[0]], tp, ts, 4);
            if (int ov = draft.overlayTex[slots[i].faces[0]]; ov > 0) TextureImage(ov, tp, ts, 4);   // (its overlay, on top)
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s\nClick to choose a texture", draft.faces[slots[i].faces[0]].empty() ? "(no texture)" : draft.faces[slots[i].faces[0]].c_str());
            ImGui::TextDisabled("%s", slots[i].label);
            {   // this face glowing on its own (only this block's face, not the texture everywhere)
                FaceGlow& g0 = draft.glow[slots[i].faces[0]];
                if (g0.on()) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.55f, 0.1f, 0.85f));
                if (ImGui::SmallButton(g0.on() ? "Glows" : "Glow")) ImGui::OpenPopup("glow");
                if (g0.on()) ImGui::PopStyleColor();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Make this face glow (only on this block - other blocks with the same texture don't).");
                if (ImGui::BeginPopup("glow")) { FaceGlow g = g0; if (FaceGlowUI(g, slots[i].label)) for (int f : slots[i].faces) draft.glow[f] = g; ImGui::EndPopup(); }
            }
            {   // this face varying from block to block: turned, mirrored, other textures
                int f0 = slots[i].faces[0]; FaceVary& v0 = draft.vary[f0];
                ImGui::SameLine();
                if (v0.on()) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.5f, 0.85f, 0.85f));
                if (ImGui::SmallButton(v0.on() ? "Varies" : "Vary")) ImGui::OpenPopup("vary");
                if (v0.on()) ImGui::PopStyleColor();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Make this face vary from block to block: random turns and / or other textures mixed in\n(so big floors and walls don't look like one tile over and over).");
                if (ImGui::BeginPopup("vary")) { FaceVary v = v0; if (FaceVaryUI(v, slots[i].label, draft.tex[f0], draft.faces[f0])) for (int f : slots[i].faces) draft.vary[f] = v; ImGui::EndPopup(); }
            }
            if (draft.shape == Shape::Cube) {   // a picture over several blocks: this face shows one tile of it
                int f0 = slots[i].faces[0]; FaceMulti& m0 = draft.multi[f0]; bool on = m0.on();
                ImGui::SameLine();
                if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.35f, 0.8f, 0.85f));
                if (ImGui::SmallButton(on ? (std::to_string(m0.w) + "x" + std::to_string(m0.h)).c_str() : "Multi")) ImGui::OpenPopup("multi");
                if (on) ImGui::PopStyleColor();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Spread this texture over several blocks: it is cut into a grid of tiles (a 48 x 48 picture at 3 x 3: nine tiles)\nand blocks side by side each show their own tile - together the whole picture (floor markings, murals, carvings).");
                if (ImGui::BeginPopup("multi")) {
                    ImGui::TextDisabled("One picture over several blocks: %s", slots[i].label);
                    FaceMulti m = m0; bool ch = false;
                    Prop("Across (blocks)"); ch |= ImGui::SliderInt("##mw", &m.w, 1, 16);
                    Prop("Down (blocks)"); ch |= ImGui::SliderInt("##mh", &m.h, 1, 16);
                    for (int q : { 2, 3, 4, 5 }) { if (q > 2) ImGui::SameLine(); if (ImGui::SmallButton((std::to_string(q) + "x" + std::to_string(q)).c_str())) { m = { q, q }; ch = true; } }
                    ImGui::SameLine(); if (ImGui::SmallButton("Off")) { m = {}; ch = true; }
                    if (draft.tex[f0] > 0) { const TexImage& im = reg.image(draft.tex[f0]); ImGui::TextDisabled("The picture: %d x %d pixels -> tiles of %d x %d", im.w, im.h, im.w / std::max(1, m.w), im.h / std::max(1, m.h)); }
                    if (ch) for (int f : slots[i].faces) draft.multi[f] = m;
                    Prop("Lines up with"); int al = draft.multiWorld ? 1 : 0;
                    if (ImGui::RadioButton("each group's corner", al == 0)) draft.multiWorld = false;
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Build a group of these anywhere: the picture starts at its corner (top left) and repeats every few blocks.");
                    ImGui::SameLine(); if (ImGui::RadioButton("the world grid", al == 1)) draft.multiWorld = true;
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("The picture is fixed to the world: every block's tile comes from its place (lines up only on multiples of the grid).");
                    Hint("(For the whole block: every multi face of it.) Multi faces never turn or vary.");
                    ImGui::EndPopup();
                }
            }
            {   // a texture laid over this face (its see-through parts show the face below), never turned or varied
                int f0 = slots[i].faces[0]; bool has = !draft.overlay[f0].empty();
                if (has) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.65f, 0.3f, 0.85f));
                if (ImGui::SmallButton(has ? "Overlay on" : "Overlay")) ImGui::OpenPopup("overlay");
                if (has) ImGui::PopStyleColor();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lay a see-through texture over this face, as a layer above it: it never turns or varies,\nso a dirt side can vary and turn while the grass hanging over it stays put.%s%s", has ? "\nNow: " : "", has ? draft.overlay[f0].c_str() : "");
                if (ImGui::BeginPopup("overlay")) {
                    ImGui::TextDisabled("A texture over: %s (its see-through parts show the face below)", slots[i].label);
                    ImGui::TextDisabled("In the world: Ctrl+R on a placed block turns its overlay on the side you point at (Ctrl+Shift+R: the other way).");
                    if (ImGui::Selectable("(no overlay)", !has)) { for (int f : slots[i].faces) { draft.overlay[f].clear(); draft.overlayTex[f] = 0; } ImGui::CloseCurrentPopup(); }
                    float s = 48 * ui; int n = 0;
                    ImGui::BeginChild("ovgrid", ImVec2(GridChildWidth(s, 8), (s + ImGui::GetStyle().ItemSpacing.y) * 4 + 12), ImGuiChildFlags_Borders);
                    for (int t = 1; t < (int)reg.textureCount(); t++) {
                        if (reg.image(t).variant()) continue;
                        ImGui::PushID(t); ImVec2 q;
                        if (Tile("o", q, s)) { for (int f : slots[i].faces) { draft.overlay[f] = reg.image(t).name; draft.overlayTex[f] = t; } ImGui::CloseCurrentPopup(); }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s%s", reg.image(t).name.c_str(), reg.image(t).transparent ? "" : "\n(no see-through parts: it hides the face below)");
                        TextureImage(t, q, s, 3);
                        ImGui::PopID(); if (++n % 8) ImGui::SameLine();
                    }
                    ImGui::EndChild(); ImGui::EndPopup();
                }
            }
            ImGui::EndGroup();
            if (ImGui::BeginPopup("pick")) {   // choose a texture for this slot
                ImGui::TextDisabled("Choose a texture for: %s", slots[i].label);
                float s = 48 * ui; int n = 0;
                ImGui::BeginChild("pickgrid", ImVec2(GridChildWidth(s, 8), (s + ImGui::GetStyle().ItemSpacing.y) * 4 + 12), ImGuiChildFlags_Borders);
                for (int t = 1; t < (int)reg.textureCount(); t++) {
                    if (reg.image(t).variant()) continue;
                    ImGui::PushID(t); ImVec2 q;
                    if (Tile("t", q, s)) { for (int f : slots[i].faces) draft.faces[f] = reg.image(t).name; if (draft.shape == Shape::Cube && faceMode == 0 && reg.image(t).transparent) draft.render = Render::Cutout; ImGui::CloseCurrentPopup(); }
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", reg.image(t).name.c_str());
                    TextureImage(t, q, s, 3);
                    ImGui::PopID(); if (++n % 8) ImGui::SameLine();
                }
                ImGui::EndChild();
                if (ImGui::Button("Import images...")) { auto f = PickImages(); if (!f.empty()) { int add = 0; ChangeBlocks([&] { add = (int)library.import(f, ImportAs::TexturesOnly, reg).textures.size(); }); Toast(std::to_string(add) + " textures imported"); } }
                ImGui::EndPopup();
            }
            ImGui::PopID();
        }

        ImGui::Separator();
        bool ok = !draft.name.empty(); float bw = Cols(draftId ? 3 : 2);
        ImGui::BeginDisabled(!ok);
        if (ImGui::Button(draftId ? "Save" : "Create", ImVec2(bw, 0))) {
            draft.name = reg.uniqueName(draft.name, draftId); bool isNew = draftId == AIR;
            ChangeBlocks([&] { if (draftId) reg.put(draftId, draft); else draftId = reg.add(draft); });
            library.saveBlocks(reg);
            if (isNew && draftId && screen == Screen::Game) hotbar[hotSel] = draftId;
            Toast(isNew ? "Made the block \"" + draft.name + "\"" : "Saved \"" + draft.name + "\"");
            editorOpen = false; if (sel == Sel::Block) selIndex = (int)draftId;
        }
        ImGui::EndDisabled();
        ImGui::SameLine(); if (ImGui::Button("Cancel", ImVec2(bw, 0))) editorOpen = false;
        if (draftId) { ImGui::SameLine(); if (ImGui::Button("Delete...", ImVec2(bw, 0))) { deleteBlockAsk = draftId; wantPopup = "Delete block?"; } }
    }

std::vector<std::string> App::BlockCategories() const {
        std::vector<std::string> c;
        for (BlockId id = 1; id < reg.count(); id++) if (reg.has(id)) { const std::string& k = reg.get(id).category; if (std::find(c.begin(), c.end(), k) == c.end()) c.push_back(k); }
        std::sort(c.begin(), c.end()); return c;
    }

void App::Select(Sel s, int i) {
        sel = s; selIndex = i;
        if (s == Sel::Block && reg.has((BlockId)i)) EditBlock((BlockId)i); else if (s != Sel::Block) editorOpen = false;
    }

void App::BuildLayout(ImGuiID dock) {   // the default arrangement: Outliner left, Inspector right, Assets below, the viewport in the middle
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::DockBuilderRemoveNode(dock);
        ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dock, vp->WorkSize);
        ImGuiID mid = dock, left, right, bottom;
        left = ImGui::DockBuilderSplitNode(mid, ImGuiDir_Left, 0.17f, nullptr, &mid);
        right = ImGui::DockBuilderSplitNode(mid, ImGuiDir_Right, 0.27f, nullptr, &mid);
        bottom = ImGui::DockBuilderSplitNode(mid, ImGuiDir_Down, 0.30f, nullptr, &mid);
        ImGui::DockBuilderDockWindow("Outliner", left);
        ImGui::DockBuilderDockWindow("Inspector", right);
        ImGui::DockBuilderDockWindow("Assets", bottom);
        ImGui::DockBuilderDockWindow("Events", bottom);
        ImGui::DockBuilderDockWindow("Viewport", mid);
        if (ImGuiDockNode* n = ImGui::DockBuilderGetNode(mid)) n->LocalFlags |= ImGuiDockNodeFlags_NoTabBar;
        ImGui::DockBuilderFinish(dock);
    }

bool App::PlayButton(bool stop) {   // a button with a drawn triangle (or square)
        float h = ImGui::GetFrameHeight();
        ImGui::PushStyleColor(ImGuiCol_Button, stop ? ImVec4(0.55f, 0.18f, 0.16f, 1) : ImVec4(0.16f, 0.42f, 0.22f, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, stop ? ImVec4(0.7f, 0.25f, 0.2f, 1) : ImVec4(0.2f, 0.55f, 0.28f, 1));
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool c = ImGui::Button(stop ? "      Stop  (F5)" : "      Play  (F5)");
        ImGui::PopStyleColor(2);
        ImDrawList* dl = ImGui::GetWindowDrawList(); float s = h * 0.32f; ImVec2 m(p.x + h * 0.6f, p.y + h * 0.5f);
        if (stop) dl->AddRectFilled(ImVec2(m.x - s, m.y - s), ImVec2(m.x + s, m.y + s), IM_COL32(255, 255, 255, 255));
        else dl->AddTriangleFilled(ImVec2(m.x - s * 0.8f, m.y - s), ImVec2(m.x - s * 0.8f, m.y + s), ImVec2(m.x + s, m.y), IM_COL32(255, 255, 255, 255));
        return c;
    }

void App::MenuBar() {
        if (!ImGui::BeginMainMenuBar()) return;
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Save", "Ctrl+S")) { SaveWorld(); Toast("Saved"); }
            if (ImGui::MenuItem("Import images...")) { auto f = PickImages(); if (!f.empty()) { importFiles = f; wantPopup = "Import images"; } }
            if (ImGui::MenuItem("Import 3D models...")) ImportModelsDialog();
            if (ImGui::MenuItem("Open textures folder")) ShellExecuteA(nullptr, "open", library.texturesDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            ImGui::Separator();
            if (ImGui::MenuItem("New world...")) { newName = "New World"; newType = 0; wantPopup = "New world"; }
            if (ImGui::MenuItem("Show the project folder")) ShellExecuteA(nullptr, "open", projectDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            ImGui::Separator();
            if (ImGui::MenuItem("Build the game...")) buildOpen = true;
            ImGui::Separator();
            if (ImGui::MenuItem("Close project (back to the projects)")) pending = [this] { CloseProject(); };
            if (ImGui::MenuItem("Quit")) PostMessageA(hwnd, WM_CLOSE, 0, 0);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z")) { if (history.undo(*world)) Toast("Undo"); }
            if (ImGui::MenuItem("Redo", "Ctrl+Y")) { if (history.redo(*world)) Toast("Redo"); }
            ImGui::Separator();
            if (ImGui::MenuItem("New block")) { NewBlock(); sel = Sel::Block; selIndex = 0; }
            if (ImGui::MenuItem("Settings...")) showSettings = true;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Game")) {
            if (ImGui::MenuItem("Play", "F5")) StartPlay();
            if (ImGui::MenuItem("Game settings")) Select(Sel::Game);
            if (ImGui::MenuItem("Player (body, moves, health)")) { playerEdOpen = true; focusPlayerEd = true; }
            if (ImGui::MenuItem("Echo and reverb")) { playerEdOpen = true; focusPlayerEd = true; playerTabWant = "Echo"; }
            if (ImGui::MenuItem("Animation sounds (sound packs)")) { playerEdOpen = true; focusPlayerEd = true; playerTabWant = "Animation sounds"; }
            if (ImGui::MenuItem("Screens (title, pause, options, HUD)")) { screensOpen = true; focusScreens = true; }
            if (ImGui::MenuItem("Item maker (weapons, armor, everything he carries)")) itemsWin = true;
            if (ImGui::MenuItem("Quests (stories, objectives, rewards)")) questsWin = true;
            if (ImGui::MenuItem("Spells (the magic wheel)")) spellsWin = true;
            if (ImGui::MenuItem("Skill trees")) skillsWin = true;
            if (ImGui::MenuItem("Set the spawn point here")) { info.hasSpawn = true; info.spawn = player.feet; info.spawnYaw = player.yaw; Select(Sel::Spawn); }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Show zones", nullptr, &showZones);
            ImGui::MenuItem("Show position info", "F3", &showF3);
            ImGui::MenuItem("Hide the hotbar and crosshair", "F1", &hideHud);
            ImGui::Separator();
            if (ImGui::MenuItem("Reset the panel layout")) resetLayout = true;
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }

void App::Toolbar() {
        ImGuiViewport* vp = ImGui::GetMainViewport(); float ui = settings.uiScale;
        ImGuiWindowFlags fl = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 5));
        if (ImGui::BeginViewportSideBar("##toolbar", vp, ImGuiDir_Up, ImGui::GetFrameHeight() + 10, fl)) {
            if (PlayButton(false)) StartPlay();
            if (kE1) { ImGui::SameLine(); if (ImGui::Button("Mech")) mechWin = !mechWin; if (ImGui::IsItemHovered()) ImGui::SetTooltip("The mechs: model, sockets, guns, damage zones - with a live picture"); }
            ImGui::SameLine(); if (ImGui::Button("Player")) { playerEdOpen = !playerEdOpen; focusPlayerEd = playerEdOpen; }
            ImGui::SameLine(); if (ImGui::Button("Screens")) { screensOpen = !screensOpen; focusScreens = screensOpen; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The title screen, pause menu, options and HUD: their sounds");
            if (!kE1) { ImGui::SameLine(); if (ImGui::Button("Item maker")) itemsWin = !itemsWin;
            ImGui::SameLine(); if (ImGui::Button("NPCs")) npcWin = !npcWin;
            ImGui::SameLine(); if (ImGui::Button("Enemies")) enemyWin = !enemyWin; }
            ImGui::SameLine(); if (ImGui::Button("Log")) logWin = !logWin;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The NPCs: their look, home and bed, their day and what they say");
            ImGui::SameLine(); if (ImGui::Button("Map")) { mapEdWin = !mapEdWin; if (mapEdWin) { mapEdQueued = 0; mapEdQueue.clear(); } }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The map editor: the whole world from above; mark areas (houses, shops ...), paths and names - shown on the in-game map");
            if (!kE1) { ImGui::SameLine(); if (ImGui::Button("Quests")) questsWin = !questsWin;
            ImGui::SameLine(); if (ImGui::Button("Spells")) spellsWin = !spellsWin;
            ImGui::SameLine(); if (ImGui::Button("Skill trees")) skillsWin = !skillsWin;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The game's items: weapons, armor, potions ... their size in the pack, numbers, icons; what a new game starts with"); }
            ImGui::SameLine(); if (ImGui::Button("Cook")) { cookOpenW = !cookOpenW; focusCook = cookOpenW; if (cookOpenW) { cookMapX0 = (int)std::floor(camPos.x) - COOKMAP / 2; cookMapZ0 = (int)std::floor(camPos.z) - COOKMAP / 2; cookY0 = (int)std::floor(camPos.y) - 64; cookY1 = (int)std::floor(camPos.y) + 96; cookLayer = (int)std::floor(camPos.y) + 1; cookMapDirty = true; } }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Cooking for export: a map of the world from above, pick the chunks, Test-cook");
            ImGui::SameLine(); if (ImGui::Button(bench.on || bench.loading ? "Benchmark ..." : "Benchmark") && !bench.on && !bench.loading) ImGui::OpenPopup("flatbench");
            if (ImGui::BeginPopup("flatbench")) {
                ImGui::TextUnformatted("30 seconds of flight, drawn at a real screen's size:");
                for (int i = 0; i < 4; i++) { char b[32]; snprintf(b, sizeof b, "%d x %d", BENCH_RES[i][0], BENCH_RES[i][1]); if (i) ImGui::SameLine(); ImGui::RadioButton(b, &benchRes, i); }
                if (ImGui::Button("Start")) { ImGui::CloseCurrentPopup(); StartBench(); }
                ImGui::SameLine(); if (ImGui::Button("Cost check")) { ImGui::CloseCurrentPopup(); StartBench(false, true); }
                ImGui::SameLine(); if (ImGui::Button("Driver test")) { ImGui::CloseCurrentPopup(); DriverTestStart(0); }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Why the graphics driver keeps the processor busy: about 7 minutes, hands off. The program restarts by itself\nand shows the result at the end (also in logs/driver_test.txt). The window has to stay in front.");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("What each effect costs: standing at the start, every effect turned off in turn\n(about a minute) - what the graphics card and the processor save. Your settings stay as they are.");
                ImGui::SeparatorText("Replays: your own play, played back");
                if (ImGui::Button("Record a replay")) { ImGui::CloseCurrentPopup(); StartRecording(); }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("The game starts at the spawn; play as usual (walk, shoot, roll, open the map...).\nF8 ends the recording (stopping play does too) and keeps it in the project's replays folder.\nThe weather stays as it is while recording, and a replay plays back with the same weather.");
                std::vector<std::string> reps = ReplayFiles();
                if (reps.empty()) ImGui::TextDisabled("No replays yet.");
                for (size_t i = 0; i < reps.size() && i < 12; i++) {
                    std::string nm = fs::u8path(reps[i]).stem().u8string();
                    if (ImGui::Button((nm + "##rp" + std::to_string(i)).c_str())) { ImGui::CloseCurrentPopup(); StartReplay(reps[i]); }
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Play it back as a benchmark: the same route and actions, the game running around it,\ndrawn at the size picked above. The report goes into benchmarks.txt with its name.");
                }
                ImGui::EndPopup();
            }
            ImGui::SameLine(); if (ImGui::Button("VR benchmark") && !bench.on && !bench.loading) ImGui::OpenPopup("vrbench");
            if (ImGui::BeginPopup("vrbench")) {
                ImGui::TextUnformatted("The same flight, drawn as a headset needs it:"); ImGui::TextDisabled("both eyes every frame, at a headset's size (no headset needed)");
                if (ImGui::BeginCombo("Headset", VR_SETS[vrSet].name)) { for (int i = 0; i < 4; i++) if (ImGui::Selectable(VR_SETS[i].name, vrSet == i)) vrSet = i; ImGui::EndCombo(); }
                ImGui::SliderFloat("Headset render scale", &vrScale, 0.6f, 1.6f, "%.2f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Headsets usually draw bigger than their screens (for the lens).\nSteamVR often picks around 1.2 - 1.4.");
                ImGui::Text("Each eye: %d x %d (both together: %.1f x the pixels of 1080p)", VrW(), VrH(), 2.0 * VrW() * VrH() / (1920.0 * 1080.0));
                ImGui::SliderFloat("Drawn at", &vrDraw, 0.5f, 1.0f, "%.2f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Each eye drawn smaller, then the PrimeScaler brings it up to full size\n(it uses the frames before for the missing detail). 1.00: drawn at full size.");
                if (ImGui::Button("Start")) { ImGui::CloseCurrentPopup(); StartBench(true); }
                ImGui::SameLine(); if (ImGui::Button("Cost check")) { ImGui::CloseCurrentPopup(); StartBench(true, true); }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("What each effect costs in VR (both eyes): every effect turned off in turn, standing at the start.");
                ImGui::EndPopup();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("30 seconds, the same flight every time (from the spawn point): every frame measured.\nThe result is kept in benchmarks.txt, to compare with the next run.");
            ImGui::SameLine(); if (ImGui::Button("Audio")) { if (audioEdOpen) audioEdOpen = false; else OpenAudioEditor(""); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The Audio editor: each piece of music's loop points (an intro, then a loop), its tempo as a grid, the seam");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The Screens editor: main menu, options, death screen, credits, your own screens, their compositor");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The Player editor: HUD (more later)");
            ImGui::SameLine(); if (ImGui::Button("Save")) { SaveWorld(); Toast("Saved"); }
            ImGui::SameLine(); if (ImGui::Button("Undo")) { if (history.undo(*world)) Toast("Undo"); }
            ImGui::SameLine(); if (ImGui::Button("Redo")) { if (history.redo(*world)) Toast("Redo"); }
            ImGui::SameLine(); ImGui::TextDisabled("|");
            ImGui::SameLine(); ImGui::AlignTextToFramePadding(); ImGui::Text("Time");
            ImGui::SameLine(); ImGui::SetNextItemWidth(120 * ui); ImGui::SliderFloat("##time", &settings.timeOfDay, 0, 24, "%.1f h");
            ImGui::SameLine(); ImGui::Checkbox("Sun moves", &settings.dayCycle);
            ImGui::SameLine(); ImGui::TextDisabled("|");
            ImGui::SameLine(); ImGui::Text("Weather");
            ImGui::SameLine(); ImGui::SetNextItemWidth(150 * ui);
            { const auto& types = weatherTypes();
              if (ImGui::BeginCombo("##weather", types[weather.target].name.c_str())) {
                  for (int i = 0; i < (int)types.size(); i++) if (ImGui::Selectable(types[i].name.c_str(), weather.target == i)) weather.set(i, false);
                  ImGui::EndCombo();
              } }
            ImGui::SameLine(); ImGui::TextDisabled("|");
            ImGui::SameLine(); bool fly = player.flying; if (ImGui::Checkbox("Fly", &fly)) player.toggleFly();
        }
        ImGui::End();
        if (ImGui::BeginViewportSideBar("##status", vp, ImGuiDir_Down, ImGui::GetFrameHeight(), fl)) {
            I3 b = Here();
            std::string held = reg.has(hotbar[hotSel]) ? reg.get(hotbar[hotSel]).name : "(empty hand)";
            if (reg.has(hotbar[hotSel]) && shapeOf(hotbar[hotSel]) && shapeOf(hotbar[hotSel]) != Shapes::FULL) held += " - " + Shapes::get().info(shapeOf(hotbar[hotSel])).name;
            if (toolMode) held = ToolName();
            ImGui::Text("%s   |   %s   |   %s   |   Block %d %d %d   |   %zu chunks   |   %.0f fps",
                info.name.c_str(), captured ? "In the viewport (Esc frees the mouse)" : "Editing", (toolMode ? held : "Building with: " + held).c_str(), b.x, b.y, b.z, gpu.size(), fps);
            if (toastT > 0) { ImGui::SameLine(); ImGui::TextColored(ImVec4(1, 0.85f, 0.4f, 1), "   %s", toast.c_str()); }
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }

bool App::Leaf(const char* label, Sel s, int i) {
        ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth | (sel == s && selIndex == i ? ImGuiTreeNodeFlags_Selected : 0);
        ImGui::TreeNodeEx((void*)(intptr_t)((int)s * 100000 + i), f, "%s", label);
        bool c = ImGui::IsItemClicked(); if (c) Select(s, i); return c;
    }

void App::Outliner() {
        ImGui::Begin("Outliner");
        ImGuiTreeNodeFlags open = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (ImGui::TreeNodeEx("Worlds", open, "Worlds (%d)", (int)worldList.size())) {   // every world (level) of this game
            std::string cur = CurrentWorld();
            for (const std::string& w : worldList) {
                ImGui::PushID(w.c_str());
                bool isCur = w == cur;
                ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth | (isCur ? ImGuiTreeNodeFlags_Selected : 0);
                std::string label = w + (w == game.startWorld ? "   (start)" : "") + (isCur ? "   - open" : "");
                ImGui::TreeNodeEx("w", f, "%s", label.c_str());
                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0) && !isCur) pending = [this, w] { OpenWorld(w); };
                if (ImGui::IsItemHovered() && !isCur) ImGui::SetTooltip("Double-click to open it");
                if (ImGui::BeginPopupContextItem("wctx")) {
                    if (ImGui::MenuItem("Open", nullptr, false, !isCur)) pending = [this, w] { OpenWorld(w); };
                    if (ImGui::MenuItem("The game starts here", nullptr, w == game.startWorld)) { game.startWorld = w == game.startWorld ? "" : w; game.save(gamePath); }
                    if (ImGui::MenuItem("Rename...")) { renameFrom = w; newName = w; wantPopup = "Rename world"; }
                    ImGui::Separator();
                    if (ImGui::MenuItem("Delete...", nullptr, false, !isCur)) { deleteAsk = w; wantPopup = "Delete world?"; }
                    ImGui::EndPopup();
                }
                ImGui::PopID();
            }
            if (ImGui::SmallButton("+ New world")) { newName = "New World"; newType = 0; wantPopup = "New world"; }
            ImGui::TreePop();
        }
        if (ImGui::TreeNodeEx("World", open, "This world: %s", info.name.c_str())) {
            Leaf("World settings", Sel::World);
            Leaf("Weather", Sel::Weather);
            Leaf("Air (environment)", Sel::Environment);
            Leaf(info.hasSpawn ? "Spawn point" : "Spawn point (not set)", Sel::Spawn);
            Leaf("Editor camera", Sel::Player);
            bool zo = ImGui::TreeNodeEx("zones", open, "Zones (%d)", (int)info.zones.size());
            if (ImGui::BeginPopupContextItem("zonesctx")) { if (ImGui::MenuItem("Add a zone around me")) AddZoneHere(); ImGui::EndPopup(); }
            if (zo) {
                int del = -1;
                for (int i = 0; i < (int)info.zones.size(); i++) {
                    ImGui::PushID(i); Leaf((info.zones[i].name + "  (" + envTypes()[std::max(0, findEnv(info.zones[i].env))].name + ")").c_str(), Sel::Zone, i);
                    if (ImGui::BeginPopupContextItem("zctx")) {
                        if (ImGui::MenuItem("Go there")) { const EnvZone& z = info.zones[i]; player.feet = { (z.lo.x + z.hi.x) * 0.5 + 0.5, (double)z.lo.y, (z.lo.z + z.hi.z) * 0.5 + 0.5 }; player.flying = true; }
                        if (ImGui::MenuItem("Delete")) del = i;
                        ImGui::EndPopup();
                    }
                    ImGui::PopID();
                }
                if (del >= 0) { info.zones.erase(info.zones.begin() + del); if (sel == Sel::Zone) sel = Sel::Environment; }
                if (ImGui::SmallButton("+ Zone around me")) AddZoneHere();
                ImGui::TreePop();
            }
            ImGui::TreePop();
        }
        if (ImGui::TreeNodeEx("Objects", open, "Objects (%d)", (int)objects.size())) {   // by folder (folders inside folders too)
            FolderKind k = ObjectFolders();
            FolderDrop(k, ""); FolderMenu(k, "");
            int act = -1, what = 0;
            std::function<void(const std::string&)> items = [&](const std::string& folder) {   // the objects right in this folder
                for (int i = 0; i < (int)objects.size(); i++) {
                    if (FolderTree::clean(objects[i].folder) != folder) continue;
                    ImGui::PushID(i); Leaf(objects[i].name.c_str(), Sel::Object, i);
                    if (ImGui::BeginDragDropSource()) { ImGui::SetDragDropPayload("PRIM_OBJ", objects[i].name.c_str(), objects[i].name.size() + 1); ImGui::Text("%s", objects[i].name.c_str()); ImGui::EndDragDropSource(); }
                    if (ImGui::BeginPopupContextItem("octx")) {
                        if (ImGui::MenuItem("Save as a prefab")) MakePrefab({ objects[i] }, !assetDir.empty() && assetDir[0] == '\t' ? "" : assetDir);
                        if (ImGui::MenuItem("Go there")) { sel = Sel::Object; selIndex = i; const WorldObject& o = objects[i]; player.feet = { o.pos.x, o.pos.y + 3, o.pos.z - 5 }; player.flying = true; player.yaw = 0; player.pitch = -0.4; }
                        if (ImGui::MenuItem("Move")) { act = i; what = 1; }
                        if (ImGui::MenuItem("Copy")) { act = i; what = 2; }
                        if (ImGui::BeginMenu("Move to folder")) {
                            std::string cur = FolderTree::clean(objects[i].folder);
                            if (ImGui::MenuItem("(no folder)", nullptr, cur.empty())) { objects[i].folder.clear(); SaveObjectsNow(); }
                            for (const std::string& c : assetFolders.objects.all()) if (ImGui::MenuItem(c.c_str(), nullptr, c == cur)) { objects[i].folder = c; SaveObjectsNow(); }
                            ImGui::EndMenu();
                        }
                        ImGui::Separator(); if (ImGui::MenuItem("Delete")) { act = i; what = 3; }
                        ImGui::EndPopup();
                    }
                    ImGui::PopID();
                }
            };
            std::function<void(const std::string&)> nodes = [&](const std::string& parent) {
                for (const std::string& f : assetFolders.objects.children(parent)) {
                    ImGui::PushID(f.c_str());
                    bool node = ImGui::TreeNodeEx("of", open | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick, "%s  (%d)", FolderTree::leaf(f).c_str(), k.count(f));
                    if (ImGui::BeginDragDropSource()) { ImGui::SetDragDropPayload("PRIM_FOLDER9", f.c_str(), f.size() + 1); ImGui::Text("Folder %s", FolderTree::leaf(f).c_str()); ImGui::EndDragDropSource(); }
                    FolderDrop(k, f); FolderMenu(k, f);
                    if (node) { nodes(f); items(f); ImGui::TreePop(); }
                    ImGui::PopID();
                }
            };
            nodes(""); items("");
            if (act >= 0) { if (what == 1) PickUpObject(act); else if (what == 2) DuplicateObject(act); else DeleteObject(act); }
            if (objects.empty()) Hint("Press T, take the Selection box (slot 2), box some blocks and press \"Make into object\".");
            else Hint("Right-click Objects or a folder: new folders. Drag objects (and folders) onto folders.");
            RunFolderAction();
            ImGui::TreePop();
        }
        if (ImGui::TreeNodeEx("Game", open, "Game: %s", game.name.c_str())) {
            Leaf("Game settings and player rules", Sel::Game);
            ImGui::TreePop();
        }
        ImGui::End();
    }

void App::Inspector() {
        ImGui::Begin("Inspector");
        float ui = settings.uiScale;
        auto title = [](const char* t) { ImGui::SeparatorText(t); };
        switch (sel) {
        case Sel::World: {
            title("World");
            Prop("Name"); ImGui::InputText("##Name", &info.name);
            Prop("Time of day"); ImGui::SliderFloat("##Time of day", &settings.timeOfDay, 0, 24, "%.1f h");
            Prop("The sun moves"); ImGui::Checkbox("##daycycle", &settings.dayCycle);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The time of day goes on by itself.");
            Prop("A day lasts"); ImGui::BeginDisabled(!settings.dayCycle); ImGui::SliderFloat("##daylen", &settings.dayMinutes, 10, 480, "%.0f min", ImGuiSliderFlags_AlwaysClamp); ImGui::EndDisabled();
            Hint("Folder: %s", fs::path(worldDir).filename().string().c_str());
            if (info.genKind == Generator::Terrain) Hint("Generated: %s, seed %u%s", info.terrain.type.c_str(), info.terrain.seed, info.terrain.size > 0 ? (", " + std::to_string(info.terrain.size) + " blocks from the middle").c_str() : "");
            else Hint("%s", info.genKind == Generator::Void ? "Empty world (void)" : "Flat world");
            if (ImGui::Button("World generator...")) OpenGenerator(false);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("See this world's generator settings - or give a flat world generated land (made again from scratch).");
            if (ImGui::Button("Save the world now")) { SaveWorld(); Toast("Saved"); }
            break; }
        case Sel::Weather: title("Weather"); WeatherBody(); break;
        case Sel::Environment: title("Air (environment)"); EnvBody(); break;
        case Sel::Zone:
            if (selIndex < (int)info.zones.size()) {
                title("Zone"); ImGui::PushID(selIndex);
                if (ZoneFields(info.zones[selIndex])) { info.zones.erase(info.zones.begin() + selIndex); sel = Sel::Environment; }
                ImGui::PopID();
                Hint("A zone has its own air: a space station, a cave of ice, a volcano ...\nIf zones overlap, the smallest one wins.");
            } else sel = Sel::Environment;
            break;
        case Sel::Spawn:
            title("Spawn point");
            if (!info.hasSpawn) Hint("No spawn point yet. Playing starts wherever the editor camera is.");
            else {
                Prop("Position"); ImGui::InputScalarN("##Position", ImGuiDataType_Double, &info.spawn.x, 3, nullptr, nullptr, "%.1f");
                float deg = (float)(info.spawnYaw * 57.29578); Prop("Looks towards");
                if (ImGui::SliderFloat("##looks", &deg, -180, 180, "%.0f deg")) info.spawnYaw = deg / 57.29578;
            }
            if (ImGui::Button("Put it where I am")) { info.hasSpawn = true; info.spawn = player.feet; info.spawnYaw = player.yaw; }
            if (info.hasSpawn) {
                if (FlowButton("Go there")) { player.feet = info.spawn; player.yaw = info.spawnYaw; player.pitch = 0; }
                if (FlowButton("Remove")) info.hasSpawn = false;
            }
            Hint("The green box in the viewport. The player starts here,\nand comes back here after dying.");
            break;
        case Sel::Player:
            title("Editor camera");
            Prop("Position"); ImGui::InputScalarN("##Position", ImGuiDataType_Double, &player.feet.x, 3, nullptr, nullptr, "%.1f");
            { bool fly = player.flying; Prop("Flying"); if (ImGui::Checkbox("##fly", &fly)) player.toggleFly(); }
            Hint("This is you while building. Double-tap Space to fly or walk.");
            break;
        case Sel::Game: {
            title("Game"); bool ch_ = false;
            Prop("Name"); ch_ |= ImGui::InputText("##Name", &game.name);
            Prop("Starts in world");
            if (ImGui::BeginCombo("##startworld", game.startWorld.empty() ? "(the open world)" : game.startWorld.c_str())) {
                if (ImGui::Selectable("(the open world)", game.startWorld.empty())) { game.startWorld.clear(); ch_ = true; }
                for (auto& w : worldList) if (ImGui::Selectable(w.c_str(), w == game.startWorld)) { game.startWorld = w; ch_ = true; }
                ImGui::EndCombo();
            }
            title("Title screen");
            if (ImGui::Button("Show the title screen")) OpenTitle(true);
            ImGui::SameLine(); if (ImGui::Button("Its sounds...")) { screensOpen = true; focusScreens = true; screensPage = ScreenTitle; }
            Hint("Esc goes back to the editor. The first time it plays whole; after that any key skips the splash.");
            Prop("Built game starts with it"); ch_ |= ImGui::Checkbox("##titleon", &game.titleScreen);
            Prop("Splash 1"); ch_ |= ImGui::InputText("##ts1", &game.titleSplash1);
            Prop("Splash 2"); ch_ |= ImGui::InputText("##ts2", &game.titleSplash2);
            Prop("Series"); ch_ |= ImGui::InputText("##tsf", &game.titleFranchise);
            Prop("Title"); ch_ |= ImGui::InputText("##tst", &game.titleName);
            {   // the font (fonts folder) and the music (sounds folder)
                std::vector<std::string> fonts, sounds;
                for (const VfsEntry& e : vfsList(projectDir + "/fonts")) if (!e.dir) { std::string x = Lower(fs::u8path(e.name).extension().u8string()); if (x == ".otf" || x == ".ttf") fonts.push_back(e.name); }
                for (const VfsEntry& e : vfsList(SoundsDir())) if (!e.dir) sounds.push_back(e.name);
                std::sort(fonts.begin(), fonts.end()); std::sort(sounds.begin(), sounds.end());
                std::string fNow = TitleFontFile(), mNow = TitleMusicFile(); fNow = fNow.empty() ? "" : fs::u8path(fNow).filename().u8string();
                Prop("Font");
                if (ImGui::BeginCombo("##tfont", fNow.empty() ? "(none in the fonts folder)" : fNow.c_str())) {
                    for (auto& f : fonts) if (ImGui::Selectable(f.c_str(), f == fNow)) { game.titleFont = f; ch_ = true; }
                    if (ImGui::Selectable("Open the fonts folder...")) { std::error_code ec; fs::create_directories(fs::u8path(projectDir + "/fonts"), ec); ShellExecuteW(nullptr, L"open", fs::u8path(projectDir + "/fonts").wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
                    ImGui::EndCombo();
                }
                Prop("Music");
                if (ImGui::BeginCombo("##tmusic", mNow.empty() ? "(none: a sound called menu... or title...)" : mNow.c_str())) {
                    for (auto& f : sounds) if (ImGui::Selectable(f.c_str(), f == mNow)) { game.titleMusic = f; ch_ = true; }
                    ImGui::EndCombo();
                }
                const mc::MusicLoop* ml = mNow.empty() ? nullptr : musicLoops.find(mNow);
                if (ml && ml->on) { Prop("Loops"); ImGui::Text("by its loop points: %.2f s to %s", ml->loopStart, ml->loopEnd > 0 ? (std::to_string(ml->loopEnd).substr(0, 6) + " s").c_str() : "the end"); }
                else { Prop("Music loops back to"); ch_ |= ImGui::DragFloat("##tloop", &game.titleLoop, 0.01f, 0.f, 3600.f, "%.2f s");
                    Hint("Where the music starts again after its end (the theme's entry: 9.60 s). Or give it loop points:"); }
                {   // the world behind it
                    const std::string wNow = TitleWorldName(); Prop("World behind it");
                    if (ImGui::BeginCombo("##tworld", wNow.empty() ? "(none: the fog)" : wNow.c_str())) {
                        if (ImGui::Selectable("(none: the fog)", wNow.empty())) { game.titleWorld = "none"; ch_ = true; }
                        for (auto& w : worldList) if (ImGui::Selectable(w.c_str(), w == wNow)) { game.titleWorld = w; ch_ = true; }
                        ImGui::EndCombo();
                    }
                    if (!wNow.empty()) {
                        Hint("Seen from that world's spawn point. The hero's model placed there becomes the keeper: he sits, dressed, before the nearest thing that gives light.");
                        TitleNight& n = game.titleNight; bool m = false; auto at = [&](const char* name, const char* id, float& v) { Prop(name); m |= ImGui::DragFloat(id, &v, 0.02f, 0.f, 240.f, "%.2f s"); };
                        at("The night fades in at", "##tn0", n.nightIn); at("The lantern lights at", "##tn1", n.lantern); at("The series comes at", "##tn2", n.series); at("The title burns in at", "##tn3", n.burn); at("The menu appears at", "##tn4", n.menu); at("The music's big entry", "##tn5", n.entry);
                        if (ImGui::Button("Times as delivered")) { n = TitleNight{}; m = true; }
                        if (m) { n.tidy(); ch_ = true; }
                    }
                }
                if (TitleWorldName().empty()) {
                Prop("Series blooms in at"); ch_ |= ImGui::DragFloat("##tbloom", &game.titleBloom, 0.01f, 7.f, 120.f, "%.2f s");
                Prop("LIGHTKEEPER burns in at"); ch_ |= ImGui::DragFloat("##tburn", &game.titleBurnIn, 0.01f, game.titleBloom + 0.5f, 180.f, "%.2f s");
                Prop("The menu appears at"); ch_ |= ImGui::DragFloat("##tmenu", &game.titleMenuIn, 0.01f, game.titleBurnIn + 1.f, 240.f, "%.2f s");
                Hint("Timed to the music's hits. current_final_sound.wav: 8.86 / 13.10 / 17.65. The first theme (menu_theme_-_final.wav): 9.60 / 11.00 / 13.20.");
                }
                if (!mNow.empty() && ImGui::Button("Loop points in the Audio editor...")) { if (mNow.rfind("music/", 0) != 0 && !musicMarked.count(mNow)) MakeMusic(mNow, true); OpenAudioEditor(mNow); }
            }
            title("Player");
            if (ImGui::Button("Body and movement...")) { playerEdOpen = true; focusPlayerEd = true; }
            Hint("The hero's size, body model, moves and health are in the Player window.");
            if (ch_) game.save(gamePath);
            Hint("Saved by itself. Press F5 to try it.");
            break; }
        case Sel::Block:
            if (!editorOpen && reg.has((BlockId)selIndex)) EditBlock((BlockId)selIndex);
            if (editorOpen) { title(draftId ? "Block" : "New block"); BlockEditorBody(); }
            else Hint("Pick something in the Outliner or the Assets.");
            break;
        case Sel::Texture:
            if (selIndex > 0 && selIndex < (int)reg.textureCount()) {
                const TexImage& im = reg.image(selIndex); std::string name = im.name;
                title("Texture");
                float s = std::min(ImGui::GetContentRegionAvail().x, 200 * ui); ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + s, p.y + s), IM_COL32(30, 32, 38, 255), 4.f);
                TextureImage(selIndex, p, s, 6); ImGui::Dummy(ImVec2(s, s));
                ImGui::Text("%s", name.c_str()); Hint("%d x %d pixels%s", im.w, im.h, im.transparent ? ", see-through parts" : "");
                if (ImGui::Button("Make a block")) MakeBlockFrom(name, ImportAs::Blocks);
                if (FlowButton("Cross plane")) MakeBlockFrom(name, ImportAs::CrossPlanes);
                if (FlowButton("Flat plane")) MakeBlockFrom(name, ImportAs::FlatPlanes);
                if (ImGui::Button("Delete texture...")) { deleteTexAsk = name; wantPopup = "Delete texture?"; }
            } else Hint("Pick something in the Outliner or the Assets.");
            break;
        case Sel::Shape:
            if (selIndex > 0 && selIndex < Shapes::get().count()) {
                const ShapeInfo& si = Shapes::get().info(selIndex); title("Shape");
                BlockId held = reg.has(hotbar[hotSel]) ? hotbar[hotSel] : reg.find("stone");
                float s = std::min(ImGui::GetContentRegionAvail().x, 160 * ui); ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + s, p.y + s), IM_COL32(30, 32, 38, 255), 4.f);
                if (held) ShapeIcon(ImGui::GetWindowDrawList(), reg.get(held), makeBlock(typeOf(held), selIndex), ImVec2(p.x + s * 0.5f, p.y + s * 0.5f), s * 0.75f);
                ImGui::Dummy(ImVec2(s, s));
                ImGui::Text("%s", si.name.c_str()); Hint("Folder: %s.  Every shape turns 24 ways (R, T in the viewport).", si.category.c_str());
                if (reg.has(hotbar[hotSel]) && ImGui::Button("Build with this shape")) { hotbar[hotSel] = makeBlock(typeOf(hotbar[hotSel]), selIndex); manualRot = false; }
            }
            break;
        case Sel::Tool:
            if (!toolMode) { Hint("Press T in the viewport for the tools."); break; }
            ImGui::SeparatorText(toolSel == 0 ? "Terrain brush" : toolSel == 1 ? "Tools" : toolSel == 2 ? "Objects" : toolSel == 3 ? "Platform path" : toolSel == 4 ? "Breakable blocks" : toolSel == 5 ? "Fill with water / lava" : toolSel == 6 ? "Flicker" : toolSel == 7 ? "Cables" : toolSel == 8 ? "Loose cables" : toolSel == 9 ? "Forest" : toolSel == 10 ? "Contraption" : "Tools");
            if (toolSel == 4) BreakToolInspector();
            if (toolSel == 5) FillToolInspector();
            if (toolSel == 6) FlickToolInspector();
            if (toolSel == 7 || toolSel == 8) CableToolInspector();
            if (toolSel == 9) ForestBody();
            if (toolSel == 10) TurnToolInspector();
            if (toolSel == 0) BrushBody();
            else if (toolSel == 1) SelectionInspector();
            else if (toolSel == 3) {
                if (sel == Sel::Object && selIndex >= 0 && selIndex < (int)objects.size() && objects[selIndex].kind == ObjKind::Platform) { bool c = false; PlatformInspector(objects[selIndex], c); }
                else Hint("Click any object in the viewport: it becomes a platform. Then click the blocks where it should go, one point after the other.");
            }
            else if (toolSel == 2) {
                ImGui::SeparatorText("Add");
                const std::pair<const char*, const char*> add[] = { { "Light", "@light" }, { "Particles", "@emitter" }, { "Health", "@health" }, { "Key", "@key" }, { "Gem", "@gem" }, { "Chest", "@chest" }, { "Lever", "@lever" }, { "Sign", "@sign" }, { "Button", "@button" }, { "Button (wall)", "@button-wall" }, { "Floor plate", "@plate" }, { "Beacon", "@beacon" }, { "Checkpoint", "@checkpoint" }, { "Loading zone", "@loadzone" }, { "Teleporter", "@teleporter" }, { "Trigger zone", "@zone" }, { "Map Station", "@map-station" }, { "Enemy", "@enemy-walker" }, { "Save Station", "@save-station" }, { "Ambient light", "@ambient" }, { "Grapple point", "@grapple-point" }, { "Training dummy", "@dummy" } };
                for (int a = 0; a < (int)(sizeof add / sizeof add[0]); a++) { if (a) Flow(ButtonW(add[a].first)); if (ImGui::Button(add[a].first)) StartPlacing(add[a].second); }
                Hint("Click an object in the viewport to pick it. To place a model (props, doors: a model with an \"open\" animation), drag it from the Assets into the viewport, or right-click it there > Place it. A placed object's Kind (Inspector) makes it a door, a platform, a pickup ..."); if (!placing.empty()) Hint("Placing: %s. R turns it, Alt puts it off the grid, right click stops.", placing.c_str()); }
            else Hint("More tools are coming to this slot.");
            break;
        case Sel::Object: ObjectInspector(); break;
        case Sel::Selection: SelectionInspector(); break;
        case Sel::Model: ModelInspector(); break;
        case Sel::Asset: AssetInspector(); break;
        default: Hint("Pick something in the Outliner or the Assets."); break;
        }
        ImGui::End();
    }

bool App::FaceVaryUI(FaceVary& v, const char* label, int baseLayer, const std::string& baseName) {   // a block face that varies from block to block (block editor)
        bool ch = false; float ui = settings.uiScale;
        ImGui::SeparatorText((std::string("Variation: ") + label).c_str());
        const char* tn[] = { "No", "Half turns (0 or 180 degrees)", "Quarter turns (any way)" };
        Prop("Random turns"); ImGui::SetNextItemWidth(230 * ui); ch |= ImGui::Combo("##fvt", &v.turns, tn, 3);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Half turns: for textures with a direction (bricks, panels) - they stay lying the right way.\nQuarter turns: for textures without one (stone, dirt, sand, grates).");
        Prop("Mirrored too"); ch |= ImGui::Checkbox("##fvm", &v.mirror);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("About half of them are mirrored as well (with quarter turns: 8 looks out of one texture).");
        ImGui::SeparatorText("Other textures");
        Prop(baseName.empty() ? "Its own" : baseName.c_str()); ImGui::SetNextItemWidth(160 * ui); ch |= ImGui::SliderFloat("##fvo", &v.ownWeight, 0, 10, "how often: %.1f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How often its own texture comes up, against the others below (e.g. 7 : 2 : 1).");
        v.weights.resize(v.others.size(), 1.f);
        for (size_t i = 0; i < v.others.size(); i++) {
            ImGui::PushID((int)i);
            int t = reg.textureIndex(v.others[i]); ImVec2 q = ImGui::GetCursorScreenPos(); float s = 22 * ui;
            ImGui::Dummy(ImVec2(s, s)); if (t > 0) TextureImage(t, q, s, 1); ImGui::SameLine();
            ImGui::TextUnformatted(t > 0 ? v.others[i].c_str() : (v.others[i] + " (not there)").c_str()); ImGui::SameLine(200 * ui);
            ImGui::SetNextItemWidth(130 * ui); ch |= ImGui::SliderFloat("##fvw", &v.weights[i], 0, 10, "how often: %.1f"); ImGui::SameLine();
            bool drop = ImGui::SmallButton("x");
            ImGui::PopID();
            if (drop) { v.others.erase(v.others.begin() + i); v.weights.erase(v.weights.begin() + i); ch = true; break; }
        }
        if (ImGui::Button("+ Add a texture")) ImGui::OpenPopup("fvpick");
        if (ImGui::BeginPopup("fvpick")) {
            float s = 48 * ui; int n = 0;
            ImGui::BeginChild("fvgrid", ImVec2(GridChildWidth(s, 8), (s + ImGui::GetStyle().ItemSpacing.y) * 4 + 12), ImGuiChildFlags_Borders);
            for (int t = 1; t < (int)reg.textureCount(); t++) {
                if (reg.image(t).variant()) continue;
                ImGui::PushID(t); ImVec2 q;
                if (Tile("t", q, s)) { v.others.push_back(reg.image(t).name); v.weights.push_back(1.f); ch = true; ImGui::CloseCurrentPopup(); }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", reg.image(t).name.c_str());
                TextureImage(t, q, s, 3);
                ImGui::PopID(); if (++n % 8) ImGui::SameLine();
            }
            ImGui::EndChild(); ImGui::EndPopup();
        }
        ImGui::SeparatorText("How it looks");
        {   // a 6 x 6 patch of this face, picked exactly as the world picks it
            BlockDef tmp; tmp.vary[F_PY] = v; reg.resolveVary(tmp);
            const int N = 6; float cell = 30 * ui; ImVec2 o = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
            ImGui::Dummy(ImVec2(cell * N, cell * N));
            dl->AddCallback(PointSampling, nullptr);
            for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
                float cu[4] = { 0, 1, 1, 0 }, cv[4] = { 0, 0, 1, 1 }; int layer = baseLayer;
                for (int k = 0; k < 4; k++) layer = varyFace(tmp, F_PY, x, 0, z, baseLayer, cu[k], cv[k]);
                ImVec2 p0(o.x + x * cell, o.y + z * cell);
                dl->AddImageQuad(Icon(layer), p0, ImVec2(p0.x + cell, p0.y), ImVec2(p0.x + cell, p0.y + cell), ImVec2(p0.x, p0.y + cell),
                                 ImVec2(cu[0], cv[0]), ImVec2(cu[1], cv[1]), ImVec2(cu[2], cv[2]), ImVec2(cu[3], cv[3]));
            }
            dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
            ImGui::SameLine();
            ImGui::BeginGroup();
            if (ImGui::Button("Shuffle")) { v.seed = v.seed * 1103515245u + 12345u + (uint32_t)(uiClock * 1000); ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Another pick for every block (if a wall turned out with a pattern you don't like).");
            if (v.on() && ImGui::Button("Turn it off")) { v = FaceVary{}; ch = true; }
            ImGui::EndGroup();
        }
        Hint("Each block picks by its place in the world: the same spot always looks the same. Costs no speed (it is picked when the chunk is built). Save the block to see it.");
        return ch;
    }

bool App::FaceGlowUI(FaceGlow& g, const char* label) {   // a block face's own glow (block editor)
        bool ch = false; float ui = settings.uiScale;
        ImGui::SeparatorText((std::string("Glow: ") + label).c_str());
        const char* modes[] = { "Off (the texture's own)", "The whole face", "Only its bright parts", "An emission picture" };
        Prop("Glows"); ImGui::SetNextItemWidth(220 * ui); ch |= ImGui::Combo("##fgm", &g.mode, modes, 4);
        if (g.on()) {
            float c[3] = { ((g.color >> 16) & 255) / 255.f, ((g.color >> 8) & 255) / 255.f, (g.color & 255) / 255.f }; Prop("Colour");
            if (ImGui::ColorEdit3("##fgc", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel)) { g.color = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); ch = true; }
            ImGui::SameLine(); if (ImGui::SmallButton("Its own")) { g.color = 0xFFFFFF; ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("White: it glows in the texture's own colours. Any other colour tints the glow.");
            Prop("Brightness"); ImGui::SetNextItemWidth(220 * ui); ch |= ImGui::SliderFloat("##fgs", &g.strength, 0.05f, 6, "%.2f");
            if (g.mode == 2) { Prop("Brighter than"); ImGui::SetNextItemWidth(220 * ui); ch |= ImGui::SliderFloat("##fgf", &g.from, 0, 1, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Only the texture's pixels brighter than this glow (like a lamp's bulb, or runes)."); }
            if (g.mode == 3) {
                Prop("Picture"); ImGui::SetNextItemWidth(220 * ui);
                if (ImGui::BeginCombo("##fgp", g.map.empty() ? "(choose one)" : g.map.c_str())) {
                    std::error_code ec; std::vector<std::string> files;
                    for (auto& e : fs::directory_iterator(fs::u8path(EmissionDir()), ec)) if (e.is_regular_file(ec)) { std::string x = ExtOf(e.path().u8string()); if (x == ".png" || x == ".jpg" || x == ".jpeg") files.push_back(e.path().filename().u8string()); }
                    std::sort(files.begin(), files.end());
                    for (const std::string& f : files) if (ImGui::Selectable(f.c_str(), g.map == f)) { g.map = f; ch = true; }
                    ImGui::Separator();
                    if (ImGui::Selectable("Pick a picture...")) {
                        auto pick = PickFiles("Pictures\0*.png;*.jpg;*.jpeg\0", "The emission picture (black: nothing glows)");
                        if (!pick.empty()) {
                            fs::create_directories(fs::u8path(EmissionDir()), ec);
                            std::string to = fs::u8path(pick[0]).filename().u8string();
                            fs::copy_file(fs::u8path(pick[0]), fs::u8path(EmissionDir() + "/" + to), fs::copy_options::overwrite_existing, ec);
                            g.map = to; ch = true;
                        }
                    }
                    if (ImGui::Selectable("Open the emission folder")) { fs::create_directories(fs::u8path(EmissionDir()), ec); ShowInExplorer(EmissionDir()); }
                    ImGui::EndCombo();
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("A picture laid out like the texture: black where nothing glows, colours where it does.");
            }
            Prop("Lights up around it"); ImGui::SetNextItemWidth(220 * ui); ch |= ImGui::SliderInt("##fgl", &g.lights, 0, 15, g.lights ? "light level %d" : "no");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The block lights up what is around it, in the colour this face glows (the block's own \"Glows\" setting comes first).");
        }
        Hint("Only this block's face glows. Other blocks with the same texture stay as they are. Save the block to see it.");
        return ch;
    }

