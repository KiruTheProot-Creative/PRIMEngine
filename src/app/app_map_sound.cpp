// app_map_sound.cpp : part of App (app.h)
#include "app.h"

bool App::DoorRect(const WorldObject& o, V3& c, V3& across) {   // a door's middle and the way its width runs
        FrameRef f = ModelOf(o); if (!f) return false;
        Box3 b = objectBounds(o, *f); c = (b.lo + b.hi) * 0.5;
        double a = o.yaw * 3.14159265358979 / 180; across = { std::cos(a), 0, -std::sin(a) }; return true;
    }

void App::UpdateMapSight() {   // every frame in play: what you look at goes on the map by itself, and the rooms you walk into (RoomsInPlay), a bit each frame
        if (!playMode || !world || play.dead()) return;
        mapFrame++; UpdateRoomReveals();
        if (cutRun.on) return;
        SeenMap& m = Seen(); double now = MapClock();
        { I3 cp = chunkOf((int)std::floor(player.feet.x), (int)std::floor(player.feet.y + 0.5), (int)std::floor(player.feet.z));   // entering a chunk: it and the chunks around it (3 x 3, a layer above and below) on the map whole
          if (!(cp == mapChunkIn)) { mapChunkIn = cp; for (int y = -1; y <= 1; y++) for (int z = -1; z <= 1; z++) for (int x = -1; x <= 1; x++) mapChunkOnce(*world, m, mapPulse, { cp.x + x, cp.y + y, cp.z + z }, now); } }
        UpdateMapLooks();
    }

void App::UpdateMapLooks() {   // map cameras a Map Station fired: each looks all around (downloaded), a share each frame - also while the map is open
        if (mapLooks.empty() || !world) return;
        SeenMap& m = Seen(); double now = MapClock(); int budget = 4000;   // (~3 ms a frame: the map is open and the game paused meanwhile)
        while (!mapLooks.empty() && budget > 0) {
            MapLook& L = mapLooks.front(); int n = std::min(L.left, budget);
            mapSight(*world, m, L.eye, { 0, 0, 1 }, -1, L.range, n, L.seq, now, false, MAP_LOOK_DIRS);
            L.left -= n; budget -= n; if (L.left <= 0) mapLooks.pop_front();
        }
    }

WorldObject* App::StationInReach() {   // the Map Station you are standing at and facing, or the Save Station you stand in (E uses it)
        if (!playMode || player.ball || play.dead()) return nullptr;
        V3 eye = player.eye(), f = player.forward(); WorldObject* best = nullptr; double bestD = 1e9;
        for (WorldObject& o : objects) {
            if (o.kind == ObjKind::SaveStation) {   // standing on its pad is enough
                double dx = player.feet.x - o.pos.x, dz = player.feet.z - o.pos.z, dy = player.feet.y - o.pos.y;
                if (dx * dx + dz * dz < 1.1 * 1.1 && dy > -0.5 && dy < 1.5 && world && canSee(*world, player.feet + V3{ 0, 0.5, 0 }, o.pos + V3{ 0, 0.5, 0 }, 4)) return &o;   // (not through a wall or floor)
                continue;
            }
            if (o.kind != ObjKind::MapStation) continue;
            V3 c = o.pos + V3{ 0, 1.0, 0 }, d = c - eye; double l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            if (l > 2.8 || l < 1e-3) continue;
            double hx = d.x / l, hz = d.z / l, fl = std::sqrt(f.x * f.x + f.z * f.z); if (fl < 1e-3) continue;
            if ((hx * f.x + hz * f.z) / fl < 0.55 * std::sqrt(hx * hx + hz * hz) && l > 1.0) continue;   // roughly facing it (sideways is fine when very close)
            if (world && !canSee(*world, eye, c, 4) && !canSee(*world, eye, c + V3{ 0, 0.6, 0 }, 4)) continue;   // (never through a wall)
            if (l < bestD) { bestD = l; best = &o; }
        }
        return best;
    }

void App::UseMapStation(const WorldObject& st) {   // every map camera with its ID looks all around (no camera: the station itself), and their rooms go on the map whole
        std::string key = CurrentWorld() + "#" + std::to_string(st.id);
        if (stationsUsed.count(key)) { OpenMap(); return; }   // already downloaded: it just shows the map
        stationsUsed.insert(key);
        std::vector<uint32_t> ids = st.map.rooms;   // (rooms picked by hand in older projects: still revealed too)
        double farthest = 0; V3 firstFrom = st.pos + V3{ 0, 1.2, 0 }; int cams = 0;
        auto look = [&](V3 eye, double range) {
            MapLook L; L.eye = eye; L.range = std::max(4.0, range); L.left = (int)MAP_LOOK_DIRS; mapLooks.push_back(L);
            uint32_t r = rooms.roomAt(ifloor(eye.x), ifloor(eye.y), ifloor(eye.z)); if (r && std::find(ids.begin(), ids.end(), r) == ids.end()) ids.push_back(r);
            if (!cams++) firstFrom = eye; farthest = std::max(farthest, L.range);
        };
        for (const WorldObject& o : objects) if (o.kind == ObjKind::MapCamera && o.map.id == st.map.id) { I3 b = CameraBlock(o); look({ b.x + 0.5, b.y + 0.5, b.z + 0.5 }, o.map.range); }
        if (!cams) look(st.pos + V3{ 0, 1.2, 0 }, std::max(64.f, st.map.range));   // (no camera with its ID: it looks around itself)
        pulseFrom = firstFrom; pulseT0 = MapClock(); pulseEnd = pulseT0 + farthest / PULSE_SPEED + 0.6;   // (the map's ring runs out from the first camera)
        int n = 0;
        for (uint32_t id : ids) {
            if (RoomRevealed(id) || evRun.flags.count(RoomFlag("roomdl", id))) continue;
            evRun.flags.insert(RoomFlag("roomdl", id)); QueueRoomReveal(id, false); n++;
        }
        Log("map station " + std::to_string(st.id) + ": " + std::to_string(n) + " room(s) revealed");
        Toast("Map data downloaded");
        OpenMap();   // like in Prime: the map opens and shows what was added
    }

void App::OpenMap() {
        if (!playMode) return;
        mapOpen = true; paused = true; Capture(false); GameSnd(&PlayerSounds::mapOpen);
        mapCenter = player.feet + V3{ 0, 1, 0 }; mapYaw = (float)(player.yaw + 3.14159265358979); mapPitch = 0.75f; mapDist = 34; mapOpenT = MapClock();
    }

void App::BuildMapChunk(I3 cp, const SeenMap& m) {   // the hologram of one chunk: its seen surfaces (yours, then downloaded), then the lines where they bend
        MapSurface ms = mapSurface(*world, m, cp);
        MapGpuChunk& g = mapGpu[cp]; g.vb.Reset(); g.count = g.mine = g.lineFirst = g.lineCount = g.lineMine = 0;
        if (ms.tris.empty() && ms.lines.empty()) return;
        std::stable_partition(ms.tris.begin(), ms.tris.end(), [](const MapTri& t) { return t.mine; });
        std::stable_partition(ms.lines.begin(), ms.lines.end(), [](const MapLine& l) { return l.mine; });
        std::vector<MapVert> v; v.reserve(ms.tris.size() * 3 + ms.lines.size() * 2);
        auto put = [&](const float p[3], const float n[3], bool mine, float kind) {
            uint32_t tc = mine ? MAP_TINT : MAP_DOWN; MapVert x{};
            for (int j = 0; j < 3; j++) { x.p[j] = p[j]; x.n[j] = n[j]; }
            x.born = ms.born; x.col[0] = ((tc >> 16) & 255) / 255.f; x.col[1] = ((tc >> 8) & 255) / 255.f; x.col[2] = (tc & 255) / 255.f; x.col[3] = kind + (mine ? 0.f : 0.25f); v.push_back(x);
        };
        for (const MapTri& t : ms.tris) { for (int k = 0; k < 3; k++) put(t.p[k], t.n, t.mine, 0); if (t.mine) g.mine += 3; }
        g.count = (UINT)v.size(); g.lineFirst = g.count;
        static const float none[3] = { 0, 0, 0 };
        for (const MapLine& l : ms.lines) { put(l.a, none, l.mine, 3); put(l.b, none, l.mine, 3); if (l.mine) g.lineMine += 2; }
        g.lineCount = (UINT)v.size() - g.lineFirst;
        D3D11_BUFFER_DESC d{}; d.ByteWidth = (UINT)(v.size() * sizeof(MapVert)); d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA sd{ v.data(), 0, 0 }; HR(dev->CreateBuffer(&d, &sd, &g.vb));
    }

void App::MapMarkQuad(std::vector<MapVert>& v, V3 c, V3 u, V3 w, double hu, double hw, uint32_t rgb, float kind) {   // a rectangle: middle, two directions, half sizes
        V3 n = Norm(cross(u, w)); float col[4] = { ((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, kind };
        const V3 P[4] = { c - u * hu - w * hw, c + u * hu - w * hw, c + u * hu + w * hw, c - u * hu + w * hw };
        const float UV[4][2] = { { 0, 0 }, { (float)(hu * 2), 0 }, { (float)(hu * 2), (float)(hw * 2) }, { 0, (float)(hw * 2) } };
        for (int k : { 0, 1, 2, 0, 2, 3 }) { MapVert x{}; x.p[0] = (float)P[k].x; x.p[1] = (float)P[k].y; x.p[2] = (float)P[k].z; x.n[0] = (float)n.x; x.n[1] = (float)n.y; x.n[2] = (float)n.z;
            x.uv[0] = UV[k][0]; x.uv[1] = UV[k][1]; x.size[0] = (float)(hu * 2); x.size[1] = (float)(hw * 2); x.born = -100; for (int j = 0; j < 4; j++) x.col[j] = col[j]; v.push_back(x); }
    }

void App::MapMarkTri(std::vector<MapVert>& v, V3 a, V3 b, V3 c, uint32_t rgb) {
        V3 n = Norm(cross(b - a, c - a)); float col[4] = { ((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, 2 };
        for (V3 p : { a, b, c }) { MapVert x{}; x.p[0] = (float)p.x; x.p[1] = (float)p.y; x.p[2] = (float)p.z; x.n[0] = (float)n.x; x.n[1] = (float)n.y; x.n[2] = (float)n.z; x.uv[0] = x.uv[1] = 1; x.size[0] = x.size[1] = 2; x.born = -100; for (int j = 0; j < 4; j++) x.col[j] = col[j]; v.push_back(x); }
    }

void App::UpdateMapGpu() {
        if (playMode) { UpdateRoomReveals(); UpdateMapLooks(); }   // (rooms a Map Station just revealed, its cameras looking around: also while the map is open)
        SeenMap& m = Seen();
        if (mapGpuWorld != CurrentWorld()) { mapGpu.clear(); mapGpuWorld = CurrentWorld(); for (auto& kv : m.chunks) m.dirty.insert(kv.first); }
        int built = 0; auto t0 = std::chrono::steady_clock::now();
        for (auto it = m.dirty.begin(); it != m.dirty.end() && built < 24;) {   // build the panels of what changed (only chunks that are loaded: their open faces need the blocks around); a millisecond and a half a frame at most
            if (built > 0 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() > (mapOpen ? 6.0 : 0.75)) break;   // (in play: the minimap catches up over a few more frames instead)
            if (world->loaded(it->x * CS, it->y * CS, it->z * CS)) { BuildMapChunk(*it, m); it = m.dirty.erase(it); built++; } else ++it;
        }
    }

UINT App::UploadMapMarks(UINT& total, double youSize) {
        SeenMap& m = Seen();
        std::vector<MapVert> marks;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Door || !m.doors.count(o.id)) continue;
            V3 c, ac; if (!DoorRect(o, c, ac)) continue;
            MapMarkQuad(marks, c, ac, { 0, 1, 0 }, o.door.w * 0.5, o.door.h * 0.5, o.door.color, 1);
        }
        UINT doorVerts = (UINT)marks.size();
        {   // you: an arrow pointing where you look, and a little pillar under it
            V3 f{ std::sin(player.yaw), 0, std::cos(player.yaw) }, r{ f.z, 0, -f.x }, b = player.feet + V3{ 0, 0.15, 0 }; double s = youSize;
            V3 tip = b + f * (s * 1.1), l = b - f * (s * 0.7) - r * (s * 0.7), rr = b - f * (s * 0.7) + r * (s * 0.7), mid = b - f * (s * 0.3), top = b + V3{ 0, s * 0.45, 0 };
            uint32_t col = MAP_YOU;
            MapMarkTri(marks, tip, l, top, col); MapMarkTri(marks, tip, top, rr, col); MapMarkTri(marks, l, mid, top, col); MapMarkTri(marks, mid, rr, top, col);
            MapMarkTri(marks, tip, mid, l, col); MapMarkTri(marks, tip, rr, mid, col);
        }
        UINT markVerts = (UINT)marks.size();
        if (markVerts > mapMarksCap) {
            mapMarksCap = markVerts + 64; D3D11_BUFFER_DESC d{}; d.ByteWidth = (UINT)(mapMarksCap * sizeof(MapVert)); d.Usage = D3D11_USAGE_DYNAMIC; d.BindFlags = D3D11_BIND_VERTEX_BUFFER; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            mapMarks.Reset(); HR(dev->CreateBuffer(&d, nullptr, &mapMarks));
        }
        { D3D11_MAPPED_SUBRESOURCE ms; if (SUCCEEDED(ctx->Map(mapMarks.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) { memcpy(ms.pData, marks.data(), markVerts * sizeof(MapVert)); ctx->Unmap(mapMarks.Get(), 0); } }
        total = markVerts; return doorVerts;
    }

void App::RenderMap() {
        if (!world || mapWant.x < 16 || mapWant.y < 16) return;
        UpdateMapGpu(); UINT markVerts = 0, doorVerts = UploadMapMarks(markVerts);

        int w = (int)mapWant.x, h = (int)mapWant.y; if (w != mapDW || h != mapDH) { MakeTarget(mapView, w, h, &mapDSV); mapDW = w; mapDH = h; }
        const float bg[4] = { 0.006f, 0.014f, 0.03f, 1 };
        ctx->OMSetRenderTargets(1, mapView.rtv.GetAddressOf(), mapDSV.Get()); ctx->ClearRenderTargetView(mapView.rtv.Get(), bg); ctx->ClearDepthStencilView(mapDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        D3D11_VIEWPORT vp{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &vp);
        V3 dir{ std::sin(mapYaw) * std::cos(mapPitch), std::sin(mapPitch), std::cos(mapYaw) * std::cos(mapPitch) }, eye = mapCenter + dir * mapDist;
        XMMATRIX view = XMMatrixLookAtLH(XMVectorSet((float)eye.x, (float)eye.y, (float)eye.z, 1), XMVectorSet((float)mapCenter.x, (float)mapCenter.y, (float)mapCenter.z, 1), XMVectorSet(0, 1, 0, 0));
        XMMATRIX proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(45.f), (float)w / h, 0.3f, 4000.f);
        MapCB mc{}; XMStoreFloat4x4((XMFLOAT4X4*)mc.vp, view * proj);
        mc.pulse[0] = (float)pulseFrom.x; mc.pulse[1] = (float)pulseFrom.y; mc.pulse[2] = (float)pulseFrom.z; mc.pulse[3] = (float)pulseT0; mc.pulse2[0] = (float)pulseEnd; mc.pulse2[1] = (float)PULSE_SPEED;
        mc.eye[0] = (float)eye.x; mc.eye[1] = (float)eye.y; mc.eye[2] = (float)eye.z; mc.eye[3] = (float)MapClock();
        mc.center[0] = (float)player.feet.x; mc.center[1] = (float)player.feet.y; mc.center[2] = (float)player.feet.z; mc.center[3] = (float)mapOpenT;
        ctx->VSSetConstantBuffers(5, 1, cbMap.GetAddressOf()); ctx->PSSetConstantBuffers(5, 1, cbMap.GetAddressOf());
        ctx->IASetInputLayout(layoutMap.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsMap.Get(), nullptr, 0); ctx->PSSetShader(psMap.Get(), nullptr, 0); ctx->RSSetState(rsNoCull.Get());
        UINT stride = sizeof(MapVert), off = 0;
        auto drawPanels = [&](int which) {   // 0 yours, 1 downloaded, 2 all
            for (auto& kv : mapGpu) { const MapGpuChunk& g = kv.second; UINT a = which == 1 ? g.mine : 0, b = which == 0 ? g.mine : g.count; if (b <= a) continue;
                ctx->IASetVertexBuffers(0, 1, g.vb.GetAddressOf(), &stride, &off); ctx->Draw(b - a, a); }
        };
        auto drawLines = [&](int which) {   // 0 yours, 1 downloaded, 2 all (lines: only where the surface bends)
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
            for (auto& kv : mapGpu) { const MapGpuChunk& g = kv.second; UINT a = which == 1 ? g.lineMine : 0, b = which == 0 ? g.lineMine : g.lineCount; if (b <= a) continue;
                ctx->IASetVertexBuffers(0, 1, g.vb.GetAddressOf(), &stride, &off); ctx->Draw(b - a, g.lineFirst + a); }
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        };
        auto drawDoors = [&]() { if (doorVerts) { ctx->IASetVertexBuffers(0, 1, mapMarks.GetAddressOf(), &stride, &off); ctx->Draw(doorVerts, 0); } };
        auto state = [&](float mode, ID3D11BlendState* bs, ID3D11DepthStencilState* ds) { mc.mode[0] = mode; ctx->UpdateSubresource(cbMap.Get(), 0, nullptr, &mc, 0, 0); ctx->OMSetBlendState(bs, nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(ds, 0); };
        state(0, bsOff.Get(), dsOn.Get()); drawPanels(0); drawDoors();          // yours: solid (the nearest surface wins)
        state(0, bsAdd.Get(), dsTestOnly.Get()); drawLines(0);                  // ... their bends
        drawPanels(1); drawLines(1);                                            // downloaded, not visited: see-through glow
        state(1, bsAdd.Get(), dsOff.Get()); drawLines(2); drawDoors();          // every bend again, faintly: you see through the walls a little
        mc.mode[0] = 0; ctx->UpdateSubresource(cbMap.Get(), 0, nullptr, &mc, 0, 0);   // you: always on top
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOff.Get(), 0);
        ctx->IASetVertexBuffers(0, 1, mapMarks.GetAddressOf(), &stride, &off); ctx->Draw(markVerts - doorVerts, doorVerts);
        ctx->RSSetState(rsCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

void App::RenderMapScreen(ID3D11RenderTargetView* out) {
        ctx->OMSetRenderTargets(1, &out, DisplayDSV()); ctx->ClearDepthStencilView(DisplayDSV(), D3D11_CLEAR_DEPTH, 1.f, 0);
        const float bg[4] = { 0.006f, 0.014f, 0.03f, 1 }; ctx->ClearRenderTargetView(out, bg);
        D3D11_VIEWPORT v{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &v);
        if (mapView.srv) {   // the map, full screen
            ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ctx->VSSetShader(vsBlit.Get(), nullptr, 0); ctx->PSSetShader(psBlit.Get(), nullptr, 0);
            ctx->PSSetShaderResources(0, 1, mapView.srv.GetAddressOf()); ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf());
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->RSSetState(rsNoCull.Get());
            ctx->Draw(3, 0);
            ID3D11ShaderResourceView* none = nullptr; ctx->PSSetShaderResources(0, 1, &none);
        }
        if (hudListsReady && !(hud.empty() && weapons.empty())) DrawHudScene(HudProj((float)rw / rh), hudSway, false, DisplayDSV(), true);   // the visor stays (what is set to stay on the map)
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
    }

void App::MapScreen() {   // the map, full screen: drag turns it, right-drag moves it, the wheel zooms
        const ImGuiViewport* vpt = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vpt->Pos); ImGui::SetNextWindowSize(vpt->Size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0)); ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::Begin("###map", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
        ImGui::PopStyleVar(2);
        ImVec2 p = ImGui::GetCursorScreenPos(), sz = ImGui::GetContentRegionAvail(); mapWant = sz;
        ImGui::InvisibleButton("##mapview", sz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        // (the map itself is drawn under this window, with the visor over it: RenderMapScreen)
        ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0)) { mapYaw += io.MouseDelta.x * 0.008f; mapPitch = std::clamp(mapPitch + io.MouseDelta.y * 0.008f, -1.45f, 1.52f); }
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0)) {   // slide along the ground
            V3 f{ -std::sin(mapYaw), 0, -std::cos(mapYaw) }, r{ -f.z, 0, f.x }; double k = mapDist * 0.0016;
            mapCenter = mapCenter + r * (io.MouseDelta.x * k) + f * (io.MouseDelta.y * k);
        }
        if (ImGui::IsItemHovered() && io.MouseWheel != 0) mapDist = std::clamp(mapDist * std::pow(0.88f, io.MouseWheel), 6.f, 400.f);
        float ui = settings.uiScale; const SeenMap& m = Seen();
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 1.6f, ImVec2(p.x + 26 * ui, p.y + 20 * ui), IM_COL32(120, 220, 255, 255), "MAP");
        char line[200]; snprintf(line, sizeof line, "%s  -  %zu blocks charted (%zu seen yourself), %zu door(s)", CurrentWorld().c_str(), m.total, m.mineTotal, m.doors.size());
        float ly = p.y + 20 * ui + ImGui::GetFontSize() * 1.8f; dl->AddText(ImVec2(p.x + 28 * ui, ly), IM_COL32(150, 200, 230, 220), line);
        {   // the legend
            auto key = [&](float y, uint32_t c, const char* t) { float s = ImGui::GetFontSize() * 0.7f; ImVec2 a(p.x + 30 * ui, y + 3 * ui); dl->AddRect(a, ImVec2(a.x + s, a.y + s), IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, 255), 0, 1.5f, 0);
                dl->AddText(ImVec2(a.x + s + 8 * ui, y), IM_COL32(150, 200, 230, 200), t); };
            float lh = ImGui::GetFontSize() * 1.35f; ly += lh * 1.2f;
            key(ly, MAP_TINT, "Seen"); key(ly + lh, MAP_DOWN, "From a Map Station, not visited yet"); key(ly + lh * 2, MAP_YOU, "You");
        }
        const char* help = "Drag: turn    Right-drag: move    Wheel: zoom    C: back to you    M / Esc: close";
        ImVec2 hs = ImGui::CalcTextSize(help); dl->AddText(ImVec2(p.x + (sz.x - hs.x) * 0.5f, p.y + sz.y - hs.y - 18 * ui), IM_COL32(150, 200, 230, 200), help);
        if (ImGui::IsKeyPressed(ImGuiKey_C, false)) { mapCenter = player.feet + V3{ 0, 1, 0 }; mapYaw = (float)(player.yaw + 3.14159265358979); }
        if (m.total == 0) { const char* e = "Nothing charted yet: look around, or find a Map Station."; ImVec2 es = ImGui::CalcTextSize(e); dl->AddText(ImVec2(p.x + (sz.x - es.x) * 0.5f, p.y + sz.y * 0.5f), IM_COL32(150, 200, 230, 220), e); }
        ImGui::End();
    }

void App::DrawRadarElement(ImDrawList* dl, const HudElement& e, ImVec2 p0, ImVec2 p1, float a) {
        auto rgba = [&](uint32_t c, float k) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)std::clamp(a * k * 255, 0.f, 255.f)); };
        const float PI = 3.14159265f, px = hudPx; double range = std::max(4.f, e.mapRange);
        struct Blip { double fx, fz, dy; uint32_t col; bool boss; uint32_t id; };
        std::vector<Blip> blips;
        double yaw = player.yaw; V3 fwd{ std::sin(yaw), 0, std::cos(yaw) }, rgt{ std::cos(yaw), 0, -std::sin(yaw) };
        if (playMode) {
            std::set<int> now;
            for (const WorldObject& o : objects) {
                if (o.kind != ObjKind::Enemy) continue;
                auto it = enemyRt.find(o.id); if (it == enemyRt.end() || !it->second.alive()) continue;
                const EnemyType* t = enemies.find(it->second.type); if (!t || !t->onRadar) continue;
                V3 d = it->second.pos - player.feet; double fx = dot(d, rgt), fz = dot(d, fwd);
                if (fx * fx + fz * fz > range * range) continue;
                blips.push_back({ fx, fz, d.y, t->color, bosses.forType(t->id) != nullptr, o.id }); now.insert(o.id);
            }
            bool fresh = false; for (int id : now) if (!radarIn.count(id)) fresh = true;
            if (fresh && !e.radarSound.empty() && animTime - radarSoundAt > 0.25 && !paused) { PlaySoundIn(SND_MENUS, e.radarSound); radarSoundAt = animTime; }
            radarIn = now;
        } else {   // the editor's preview: a few made-up ones
            blips = { { range * 0.3, range * 0.5, 0, 0xFF5040, false, 1 }, { -range * 0.55, range * 0.2, 6, 0xFFB040, false, 2 }, { range * 0.15, -range * 0.6, -6, 0xFF5040, false, 3 }, { -range * 0.2, range * 0.75, 0, 0xFF3060, true, 4 } };
        }
        double period = 2.4, ph = std::fmod(animTime / period, 1.0);
        auto bright = [&](double ang) {   // ang: 0 straight ahead, clockwise, 0..1 of a turn - lit up as the line passes
            if (!e.radarSweep) return 1.f;
            double age = std::fmod(ph - ang + 2.0, 1.0) * period; return (float)(0.45 + 0.55 * std::exp(-age * 2.2)); };
        auto dot = [&](ImVec2 c, float r, const Blip& b, float k) {
            dl->AddCircleFilled(c, r, rgba(b.col, k), 12);
            if (b.boss) dl->AddCircle(c, r * 1.9f, rgba(b.col, k * 0.9f), 16, 1.5f * px);
            if (std::fabs(b.dy) > 2.5) {   // far above / below: a little arrow
                float s = r * 0.9f, y = b.dy > 0 ? c.y - r - s * 0.4f : c.y + r + s * 0.4f, dir = b.dy > 0 ? -1.f : 1.f;
                dl->AddTriangleFilled(ImVec2(c.x - s, y), ImVec2(c.x + s, y), ImVec2(c.x, y + dir * s * 1.2f), rgba(b.col, k));
            }
        };
        float lw = std::max(1.f, e.thickness * px);
        if (e.radarShape == 2) {   // a bar: left to right all around you (straight ahead in the middle), nearer: bigger
            float cy = (p0.y + p1.y) * 0.5f, wdt = p1.x - p0.x, cx = (p0.x + p1.x) * 0.5f, hh = p1.y - p0.y;
            if (e.filled) dl->AddRectFilled(p0, p1, rgba(e.color, 0.12f));
            dl->AddRect(p0, p1, rgba(e.color, 0.7f), 0, lw, 0);
            dl->AddLine(ImVec2(cx, p0.y), ImVec2(cx, p0.y + hh * 0.25f), rgba(e.color, 0.8f), lw); dl->AddLine(ImVec2(cx, p1.y), ImVec2(cx, p1.y - hh * 0.25f), rgba(e.color, 0.8f), lw);
            if (e.radarSweep) { float sx = p0.x + (float)(0.5 - 0.5 * std::cos(ph * 2 * PI)) * wdt; dl->AddLine(ImVec2(sx, p0.y), ImVec2(sx, p1.y), rgba(e.color, 0.35f), lw); }
            for (const Blip& b : blips) {
                double ang = std::atan2(b.fx, b.fz), dist = std::sqrt(b.fx * b.fx + b.fz * b.fz) / range;
                float x = cx + (float)(ang / PI) * wdt * 0.5f, r = hh * (0.32f - 0.17f * (float)dist);
                float k = e.radarSweep ? (float)(0.45 + 0.55 * std::exp(-std::fabs((x - (p0.x + (float)(0.5 - 0.5 * std::cos(ph * 2 * PI)) * wdt)) / wdt) * 6)) : 1.f;
                dot(ImVec2(x, cy), r, b, k * (1 - 0.6f * (float)dist));
            }
            return;
        }
        bool arc = e.radarShape == 1;
        ImVec2 c = arc ? ImVec2((p0.x + p1.x) * 0.5f, p1.y) : ImVec2((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
        float R = arc ? std::min((p1.x - p0.x) * 0.5f, p1.y - p0.y) : std::min(p1.x - p0.x, p1.y - p0.y) * 0.5f;
        float a0 = arc ? PI : 0, a1 = arc ? 2 * PI : 2 * PI;
        if (e.filled) { dl->PathArcTo(c, R, a0, a1, 48); if (arc) dl->PathLineTo(c); dl->PathFillConvex(rgba(e.color, 0.12f)); }
        dl->PathArcTo(c, R, a0, a1, 48); if (arc) { dl->PathLineTo(c); dl->PathStroke(rgba(e.color, 0.7f), ImDrawFlags_Closed, lw); } else dl->PathStroke(rgba(e.color, 0.7f), ImDrawFlags_Closed, lw);
        dl->PathArcTo(c, R * 0.5f, a0, a1, 32); dl->PathStroke(rgba(e.color, 0.25f), arc ? 0 : ImDrawFlags_Closed, std::max(1.f, lw * 0.5f));   // half the reach
        dl->AddCircleFilled(c, std::max(2.f, R * 0.04f), rgba(e.color, 0.9f), 10);   // you
        if (e.radarSweep) {   // the line going round (the arc: back and forth), with a fading tail
            for (int t = 0; t < 6; t++) {
                double ang = arc ? (0.5 - 0.5 * std::cos((ph - t * 0.012) * 2 * PI)) * 0.5 - 0.25 : ph - t * 0.012;
                float s = (float)(ang * 2 * PI); dl->AddLine(c, ImVec2(c.x + std::sin(s) * R, c.y - std::cos(s) * R), rgba(e.color, 0.4f * (1 - t / 6.f)), lw);
            }
        }
        for (const Blip& b : blips) {
            if (arc && b.fz < 0) continue;   // (the arc: only what is in front)
            double dist = std::sqrt(b.fx * b.fx + b.fz * b.fz) / range; float fade = 1 - std::clamp(((float)dist - 0.85f) / 0.15f, 0.f, 1.f);
            ImVec2 q(c.x + (float)(b.fx / range) * R, c.y - (float)(b.fz / range) * R);
            double ang = std::fmod(std::atan2(b.fx, b.fz) / (2 * PI) + 1.0, 1.0);
            float k = arc && e.radarSweep ? (float)(0.45 + 0.55 * std::exp(-std::fabs(std::atan2(b.fx, b.fz) / (2 * PI) - ((0.5 - 0.5 * std::cos(ph * 2 * PI)) * 0.5 - 0.25)) * 12)) : bright(ang);
            dot(q, R * (0.075f - 0.035f * (float)dist), b, k * fade);
        }
    }

void App::DrawMinimapElement(ImDrawList* dl, const HudElement& e, ImVec2 p0, ImVec2 p1, float a) {
        miniUsed = true; miniEl = e; miniWantW = std::clamp((int)((p1.x - p0.x) * 2), 16, 2048); miniWantH = std::clamp((int)((p1.y - p0.y) * 2), 16, 2048);   // (twice its size: smooth edges)
        if (!miniView.srv) return;
        int k = (int)std::clamp(a * 255, 0.f, 255.f);
        dl->AddCallback(PremulBlend, nullptr); dl->AddImage((ImTextureID)(intptr_t)miniView.srv.Get(), p0, p1, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(k, k, k, k)); dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    }

void App::RenderMinimap() {
        if (!miniUsed || !world || mapOpen) { miniUsed = false; return; }
        miniUsed = false;
        int w = miniWantW, h = miniWantH; if (w != miniDW || h != miniDH) { MakeTarget(miniView, w, h, &miniDSV); miniDW = w; miniDH = h; }
        const HudElement& e = miniEl; double range = std::max(4.f, e.mapRange), tilt = std::clamp(e.mapTilt, 10.f, 90.f) * 3.14159265358979 / 180;
        UpdateMapGpu(); UINT markVerts = 0, doorVerts = UploadMapMarks(markVerts, std::max(1.1, range / 10));
        const float clear[4] = { 0, 0, 0, 0 };
        ctx->OMSetRenderTargets(1, miniView.rtv.GetAddressOf(), miniDSV.Get()); ctx->ClearRenderTargetView(miniView.rtv.Get(), clear); ctx->ClearDepthStencilView(miniDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        D3D11_VIEWPORT vp{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &vp);
        double yaw = e.mapTurns ? player.yaw + 3.14159265358979 : 3.14159265358979;   // turning: you always point up; else north is up
        V3 c = player.feet + V3{ 0, 0.5, 0 }, dir{ std::sin(yaw) * std::cos(tilt), std::sin(tilt), std::cos(yaw) * std::cos(tilt) }, eye = c + dir * 300.0;
        V3 up = tilt > 1.55 ? V3{ -std::sin(yaw), 0, -std::cos(yaw) } : V3{ 0, 1, 0 };
        XMMATRIX view = XMMatrixLookAtLH(XMVectorSet((float)eye.x, (float)eye.y, (float)eye.z, 1), XMVectorSet((float)c.x, (float)c.y, (float)c.z, 1), XMVectorSet((float)up.x, (float)up.y, (float)up.z, 0));
        float asp = (float)w / h, vh = (float)range * 2.05f, vw = vh * asp; if (asp < 1) { vw = (float)range * 2.05f; vh = vw / asp; }
        XMMATRIX proj = XMMatrixOrthographicLH(vw, vh, 1.f, 600.f);
        MapCB mc{}; XMStoreFloat4x4((XMFLOAT4X4*)mc.vp, view * proj);
        mc.pulse[0] = (float)pulseFrom.x; mc.pulse[1] = (float)pulseFrom.y; mc.pulse[2] = (float)pulseFrom.z; mc.pulse[3] = (float)pulseT0; mc.pulse2[0] = (float)pulseEnd; mc.pulse2[1] = (float)PULSE_SPEED;
        mc.eye[0] = (float)eye.x; mc.eye[1] = (float)eye.y; mc.eye[2] = (float)eye.z; mc.eye[3] = (float)MapClock();
        mc.center[0] = (float)player.feet.x; mc.center[1] = (float)player.feet.y; mc.center[2] = (float)player.feet.z; mc.center[3] = -1000;   // (no build-up sweep here)
        mc.mode[2] = 1; mc.mode[3] = (float)range;
        ctx->VSSetConstantBuffers(5, 1, cbMap.GetAddressOf()); ctx->PSSetConstantBuffers(5, 1, cbMap.GetAddressOf());
        ctx->IASetInputLayout(layoutMap.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsMap.Get(), nullptr, 0); ctx->PSSetShader(psMap.Get(), nullptr, 0); ctx->RSSetState(rsNoCull.Get());
        UINT stride = sizeof(MapVert), off = 0;
        auto nearMini = [&](I3 cp) { double dx = (cp.x + 0.5) * CS - player.feet.x, dz = (cp.z + 0.5) * CS - player.feet.z, dy = (cp.y + 0.5) * CS - player.feet.y, R = range * 1.5 + CS;
            return dx * dx + dz * dz < R * R && std::fabs(dy) < 24 + CS; };   // (the minimap only shows what is around you, your level)
        auto drawPanels = [&](bool yours) { for (auto& kv : mapGpu) { if (!nearMini(kv.first)) continue; const MapGpuChunk& g = kv.second; UINT a = yours ? 0 : g.mine, b = yours ? g.mine : g.count; if (b <= a) continue; ctx->IASetVertexBuffers(0, 1, g.vb.GetAddressOf(), &stride, &off); ctx->Draw(b - a, a); } };
        auto state = [&](ID3D11BlendState* bs, ID3D11DepthStencilState* ds) { ctx->UpdateSubresource(cbMap.Get(), 0, nullptr, &mc, 0, 0); ctx->OMSetBlendState(bs, nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(ds, 0); };
        state(bsNoColor.Get(), dsOn.Get()); drawPanels(true);                         // where your panels are (depth only)
        state(bsAdd.Get(), dsTestOnly.Get()); drawPanels(true); drawPanels(false);    // then all of it as see-through light, nearest surfaces only
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);                 // ... and where they bend
        for (auto& kv : mapGpu) { if (!nearMini(kv.first)) continue; const MapGpuChunk& g = kv.second; if (!g.lineCount) continue; ctx->IASetVertexBuffers(0, 1, g.vb.GetAddressOf(), &stride, &off); ctx->Draw(g.lineCount, g.lineFirst); }
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        if (doorVerts) { ctx->IASetVertexBuffers(0, 1, mapMarks.GetAddressOf(), &stride, &off); ctx->Draw(doorVerts, 0); }
        state(bsOff.Get(), dsOff.Get()); ctx->IASetVertexBuffers(0, 1, mapMarks.GetAddressOf(), &stride, &off); ctx->Draw(markVerts - doorVerts, doorVerts);   // you, on top
        ctx->RSSetState(rsCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

void App::RoomViewUpdate() {
        if (rooms.generation != rvGen) {   // the rooms changed: all again (a bit each frame)
            rvGen = rooms.generation; rvMap.clear(); rvGpu.clear(); rvJobs.clear();
            for (const RoomDef& d : rooms.list.rooms) {
                const RoomSet::Live* L = rooms.liveOf(d.id); if (!L || L->shape.empty()) continue;
                RoomReveal r; r.id = d.id; L->shape.forEach([&](int x, int y, int z) { r.cells.push_back({ x, y, z }); }); rvJobs.push_back(std::move(r));
            }
        }
        size_t budget = 60000;
        while (!rvJobs.empty() && budget) {
            RoomReveal& r = rvJobs.front(); const RoomSet::Live* L = rooms.liveOf(r.id);
            for (; r.at < r.cells.size() && budget; r.at++, budget--) {
                I3 c = r.cells[r.at];
                for (const auto& d : { I3{ 1, 0, 0 }, I3{ -1, 0, 0 }, I3{ 0, 1, 0 }, I3{ 0, -1, 0 }, I3{ 0, 0, 1 }, I3{ 0, 0, -1 } }) {
                    int x = c.x + d.x, y = c.y + d.y, z = c.z + d.z; if (L && L->shape.has(x, y, z)) continue;
                    BlockId v = world->get(x, y, z); if (v == AIR) continue; const BlockDef& bd = reg.get(v); if (bd.liquid || !bd.solid) continue;
                    rvMap.mark(x, y, z, -100, true);
                }
            }
            if (r.at >= r.cells.size()) rvJobs.pop_front();
        }
        if (rvSelBuilt != roomSel) { rvSelBuilt = roomSel; for (auto& kv : rvMap.chunks) rvMap.dirty.insert(kv.first); }   // (the picked one stands out)
        uint32_t selId = roomSel >= 0 && roomSel < (int)rooms.list.rooms.size() ? rooms.list.rooms[roomSel].id : 0;
        int built = 0;
        for (auto it = rvMap.dirty.begin(); it != rvMap.dirty.end() && built < 32;) {
            if (!world->loaded(it->x * CS, it->y * CS, it->z * CS)) { ++it; continue; }
            I3 cp = *it; it = rvMap.dirty.erase(it); built++;
            std::vector<MapQuad> qs = mapPanels(*world, rvMap, cp);
            MapGpuChunk& g = rvGpu[cp]; g.vb.Reset(); g.count = g.mine = 0;
            std::vector<MapVert> v; v.reserve(qs.size() * 6);
            static const int idx[6] = { 0, 1, 2, 0, 2, 3 };
            for (const MapQuad& q : qs) {
                float cx = (q.p[0][0] + q.p[2][0]) * 0.5f + q.n[0] * 0.5f, cy = (q.p[0][1] + q.p[2][1]) * 0.5f + q.n[1] * 0.5f, cz = (q.p[0][2] + q.p[2][2]) * 0.5f + q.n[2] * 0.5f;
                uint32_t rid = rooms.roomAt((int)std::floor(cx), (int)std::floor(cy), (int)std::floor(cz)); if (!rid) continue;   // (the outer sides of the walls: no)
                const RoomDef* d = rooms.list.find(rid); uint32_t c = d ? d->color : 0x60C0FF; float k = selId && rid != selId ? 0.4f : 1.f;
                float tint[3] = { ((c >> 16) & 255) / 255.f * k, ((c >> 8) & 255) / 255.f * k, (c & 255) / 255.f * k };
                const float uv[4][2] = { { 0, 0 }, { q.w, 0 }, { q.w, q.h }, { 0, q.h } };
                for (int kk : idx) { MapVert x{}; for (int j = 0; j < 3; j++) { x.p[j] = q.p[kk][j] + q.n[j] * 0.002f; x.n[j] = q.n[j]; } x.uv[0] = uv[kk][0]; x.uv[1] = uv[kk][1]; x.size[0] = q.w; x.size[1] = q.h; x.born = -100;
                    x.col[0] = tint[0]; x.col[1] = tint[1]; x.col[2] = tint[2]; x.col[3] = 0; v.push_back(x); }
            }
            if (v.empty()) continue;
            D3D11_BUFFER_DESC bd{}; bd.ByteWidth = (UINT)(v.size() * sizeof(MapVert)); bd.Usage = D3D11_USAGE_IMMUTABLE; bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            D3D11_SUBRESOURCE_DATA sd{ v.data(), 0, 0 }; HR(dev->CreateBuffer(&bd, &sd, &g.vb)); g.count = g.mine = (UINT)v.size();
        }
    }

void App::RoomViewCamera(V3& eye, V3& fwd) const {
        V3 dir{ std::sin(rvYaw) * std::cos(rvPitch), std::sin(rvPitch), std::cos(rvYaw) * std::cos(rvPitch) };
        eye = rvCenter + dir * rvDist; fwd = Norm(rvCenter - eye);
    }

void App::RenderRoomView() {
        if (!rvShown || !world || rvWant.x < 16 || rvWant.y < 16) return;
        rvShown = false;
        RoomViewUpdate();
        int w = (int)rvWant.x, h = (int)rvWant.y; if (w != rvW || h != rvH) { MakeTarget(rvTarget, w, h, &rvDSV); rvW = w; rvH = h; }
        const float bg[4] = { 0.006f, 0.014f, 0.03f, 1 };
        ctx->OMSetRenderTargets(1, rvTarget.rtv.GetAddressOf(), rvDSV.Get()); ctx->ClearRenderTargetView(rvTarget.rtv.Get(), bg); ctx->ClearDepthStencilView(rvDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        D3D11_VIEWPORT vp{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &vp);
        V3 eye, fwd; RoomViewCamera(eye, fwd);
        XMMATRIX view = XMMatrixLookAtLH(XMVectorSet((float)eye.x, (float)eye.y, (float)eye.z, 1), XMVectorSet((float)rvCenter.x, (float)rvCenter.y, (float)rvCenter.z, 1), XMVectorSet(0, 1, 0, 0));
        XMMATRIX proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(45.f), (float)w / h, 0.3f, 6000.f);
        MapCB mc{}; XMStoreFloat4x4((XMFLOAT4X4*)mc.vp, view * proj);
        mc.pulse[0] = (float)pulseFrom.x; mc.pulse[1] = (float)pulseFrom.y; mc.pulse[2] = (float)pulseFrom.z; mc.pulse[3] = (float)pulseT0; mc.pulse2[0] = (float)pulseEnd; mc.pulse2[1] = (float)PULSE_SPEED;
        mc.eye[0] = (float)eye.x; mc.eye[1] = (float)eye.y; mc.eye[2] = (float)eye.z; mc.eye[3] = (float)MapClock();
        mc.center[0] = (float)rvCenter.x; mc.center[1] = (float)rvCenter.y; mc.center[2] = (float)rvCenter.z; mc.center[3] = (float)MapClock() - 100;
        ctx->VSSetConstantBuffers(5, 1, cbMap.GetAddressOf()); ctx->PSSetConstantBuffers(5, 1, cbMap.GetAddressOf());
        ctx->IASetInputLayout(layoutMap.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsMap.Get(), nullptr, 0); ctx->PSSetShader(psMap.Get(), nullptr, 0); ctx->RSSetState(rsNoCull.Get());
        UINT stride = sizeof(MapVert), off = 0;
        auto drawAll = [&]() { for (auto& kv : rvGpu) if (kv.second.count) { ctx->IASetVertexBuffers(0, 1, kv.second.vb.GetAddressOf(), &stride, &off); ctx->Draw(kv.second.count, 0); } };
        mc.mode[0] = 0; ctx->UpdateSubresource(cbMap.Get(), 0, nullptr, &mc, 0, 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); drawAll();
        mc.mode[0] = 1; ctx->UpdateSubresource(cbMap.Get(), 0, nullptr, &mc, 0, 0); ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOff.Get(), 0); drawAll();   // the edges through the walls, faintly
        ctx->RSSetState(rsCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

void App::RoomViewCenterOn(uint32_t id) {
        const RoomSet::Live* L = rooms.liveOf(id); if (!L || L->shape.empty()) return;
        rvCenter = { (L->shape.lo.x + L->shape.hi.x + 1) * 0.5, (L->shape.lo.y + L->shape.hi.y + 1) * 0.5, (L->shape.lo.z + L->shape.hi.z + 1) * 0.5 };
        double s = std::max({ L->shape.hi.x - L->shape.lo.x, L->shape.hi.y - L->shape.lo.y, L->shape.hi.z - L->shape.lo.z }) + 4.0;
        rvDist = (float)std::clamp(s * 1.6, 12.0, 1500.0); rvCentered = true;
    }

void App::RoomViewUI(float height) {   // inside the Rooms window
        ImVec2 p = ImGui::GetCursorScreenPos(), sz(ImGui::GetContentRegionAvail().x, height); rvWant = sz; rvShown = true;
        if (!rvCentered) { I3 c = RoomProbe(); rvCenter = { c.x + 0.5, c.y + 0.5, c.z + 0.5 }; rvCentered = true; }
        ImGui::InvisibleButton("##rview", sz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (rvTarget.srv && rvW == (int)sz.x && rvH == (int)sz.y) dl->AddImage((ImTextureID)(intptr_t)rvTarget.srv.Get(), p, ImVec2(p.x + sz.x, p.y + sz.y));
        else dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(2, 4, 8, 255));
        ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0)) { rvYaw += io.MouseDelta.x * 0.008f; rvPitch = std::clamp(rvPitch + io.MouseDelta.y * 0.008f, -1.45f, 1.52f); }
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0)) {   // slide sideways and up / down
            V3 eye, f; RoomViewCamera(eye, f); V3 r = Norm(cross({ 0, 1, 0 }, f)), u = cross(f, r); double k = rvDist * 0.0016;
            rvCenter = rvCenter - r * (io.MouseDelta.x * k) + u * (io.MouseDelta.y * k);
        }
        if (ImGui::IsItemHovered() && io.MouseWheel != 0) rvDist = std::clamp(rvDist * std::pow(0.88f, io.MouseWheel), 4.f, 3000.f);
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {   // pick the room under the mouse: along the ray, the first room's air
            V3 eye, f; RoomViewCamera(eye, f); V3 r = Norm(cross({ 0, 1, 0 }, f)), u = cross(f, r);
            double nx = (io.MousePos.x - p.x) / sz.x * 2 - 1, ny = 1 - (io.MousePos.y - p.y) / sz.y * 2, th = std::tan(22.5 * 3.14159265 / 180);
            V3 d = Norm(f + r * (nx * th * sz.x / sz.y) + u * (ny * th));
            for (double t = 0.5; t < rvDist * 3 + 400; t += 0.3) { V3 q = eye + d * t; uint32_t id = rooms.roomAt(ifloor(q.x), ifloor(q.y), ifloor(q.z));
                if (id) { for (int i = 0; i < (int)rooms.list.rooms.size(); i++) if (rooms.list.rooms[i].id == id) roomSel = i; break; } }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Drag: turn   Right-drag: move   Wheel: zoom   Double-click: pick a room");
        { ImVec2 tp(p.x + 8, p.y + 6); dl->AddText(tp, IM_COL32(150, 210, 255, 200), rvJobs.empty() && rvMap.dirty.empty() ? "3D view" : "3D view (building ...)"); }
    }

void App::MapInspector(WorldObject& o) {
        if (o.kind == ObjKind::MapCamera) {
            ImGui::SeparatorText("Map camera: what a Map Station shows");
            Hint("Rooms and the map need no setup: what Samus looks at goes on the map by itself, and rooms find themselves. A map camera is only for Map Stations: using a Map Station with the same ID, this camera looks all around (as far as its range) and everything it sees goes on the map as downloaded (a pulse runs out from here); the room it stands in goes on whole.");
            I3 b = CameraBlock(o); uint32_t id = rooms.roomAt(b.x, b.y, b.z); const RoomSet::Live* L = id ? rooms.liveOf(id) : nullptr; const RoomDef* d = id ? rooms.list.find(id) : nullptr;
            if (L && L->open) {
                ImGui::TextColored(ImVec4(1, 0.55f, 0.35f, 1), "Its room leaks: %s", L->leak == 1 ? "it opens to the sky" : L->leak == 2 ? "it is too big (no door closes it)" : L->leak == 3 ? "it runs off an edge into the void" : "it runs into parts not loaded");
                Hint("A hole without a door lets the room run out. The Rooms window shows the way it got out and the gaps on it.");
            } else if (d && L && !L->shape.empty()) {
                ImGui::TextColored(ImVec4(0.45f, 1, 0.7f, 1), "Room: %s", d->label().c_str()); ImGui::SameLine(); ImGui::TextDisabled("(%zu blocks of air)", L->shape.cells);
                if (ImGui::SmallButton("Open it in the Rooms window")) { for (int i = 0; i < (int)rooms.list.rooms.size(); i++) if (rooms.list.rooms[i].id == id) roomSel = i; roomsOpenW = true; focusRooms = true; }
            } else ImGui::TextDisabled(rooms.busy() ? "Finding its room ..." : "No room here yet (it stands in a wall, or its room is being found).");
            return;
        }
        ImGui::SeparatorText("Map Station: fires its map cameras");
        Hint("Stand at it and press E: every map camera with the same ID looks all around and what it sees goes on the map (no camera with its ID: the station looks around itself, its range at least 64 blocks); the rooms they stand in go on whole. The map opens. Once per play; after that E just shows the map. Ticking rooms below reveals them too (optional).");
        if (rooms.list.rooms.empty()) ImGui::TextDisabled("No rooms found yet (they find themselves: fly into them, or next to doors).");
        ImGui::BeginChild("##mrooms", ImVec2(0, std::min(260.f, 24.f * (float)rooms.list.rooms.size() + 8) * settings.uiScale), ImGuiChildFlags_Borders);
        for (const RoomDef& r : rooms.list.rooms) {
            bool on = std::find(o.map.rooms.begin(), o.map.rooms.end(), r.id) != o.map.rooms.end();
            ImGui::PushID((int)r.id);
            if (ImGui::Checkbox("##on", &on)) { if (on) o.map.rooms.push_back(r.id); else o.map.rooms.erase(std::remove(o.map.rooms.begin(), o.map.rooms.end(), r.id), o.map.rooms.end()); }
            ImGui::SameLine(); ImVec2 p = ImGui::GetCursorScreenPos(); float hh = ImGui::GetTextLineHeight();
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + 3), ImVec2(p.x + hh - 4, p.y + hh - 1), IM_COL32((r.color >> 16) & 255, (r.color >> 8) & 255, r.color & 255, 255), 2);
            ImGui::SetCursorScreenPos(ImVec2(p.x + hh + 2, p.y)); ImGui::TextUnformatted(r.label().c_str());
            ImGui::PopID();
        }
        ImGui::EndChild();
        if (!rooms.list.rooms.empty()) { if (ImGui::SmallButton("All")) { o.map.rooms.clear(); for (const RoomDef& r : rooms.list.rooms) o.map.rooms.push_back(r.id); } ImGui::SameLine(); if (ImGui::SmallButton("None")) o.map.rooms.clear(); }
        { uint32_t here = rooms.roomAt(ifloor(o.pos.x), ifloor(o.pos.y + 1.2), ifloor(o.pos.z)); const RoomDef* h = rooms.list.find(here); ImGui::TextDisabled("It stands in: %s", h ? h->label().c_str() : "no room"); }
    }

void App::RenderWeaponView() {
        if (!playerEdOpen || !playerTabWeapons || weapWant.x < 16 || weapWant.y < 16 || weapons.empty()) return;
        const Beam& b = weapons.beams[std::clamp(weapSel, 0, (int)weapons.beams.size() - 1)];
        if (!ModelNamed(b.model)) return;
        int w = (int)weapWant.x, h = (int)weapWant.y; if (w != weapDW || h != weapDH) { MakeTarget(weapView, w, h, &weapDSV); weapDW = w; weapDH = h; }
        const float bg[4] = { 0.30f, 0.33f, 0.38f, 1 };
        ctx->OMSetRenderTargets(1, weapView.rtv.GetAddressOf(), weapDSV.Get()); ctx->ClearRenderTargetView(weapView.rtv.Get(), bg); ctx->ClearDepthStencilView(weapDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        D3D11_VIEWPORT v{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &v);
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsNoCull.Get());
        PreviewCB pc{}; XMStoreFloat4x4((XMFLOAT4X4*)pc.vp, weapVP); pc.light[0] = -0.45f; pc.light[1] = 0.8f; pc.light[2] = -0.4f;
        ctx->UpdateSubresource(cbPreview.Get(), 0, nullptr, &pc, 0, 0);
        ctx->VSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->PSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->VSSetConstantBuffers(1, 1, cbChunk.GetAddressOf());
        ctx->IASetInputLayout(layout.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsPreview.Get(), nullptr, 0); ctx->PSSetShader(psPreview.Get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
        WorldObject vo; vo.model = b.model; const ModelGpu* use = weapSel == weapState.current && cannonPosed ? &cannonGpu : nullptr;
        DrawObject(vo, 0, weapEye, use); DrawObject(vo, 1, weapEye, use);
        ID3D11ShaderResourceView* none[10] = {}; ctx->PSSetShaderResources(0, 10, none); ctx->RSSetState(rsCull.Get());
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

bool App::WeapPointEdit(const char* label, WeaponPoint& p, bool dir) {
        bool ch = DragV3(label, p.pos, 0.005f, "%.3f");
        if (dir) { float a[2] = { p.yaw, p.pitch }; Prop("  aims (turn, tilt)"); ImGui::PushID(label); if (ImGui::DragFloat2("##aim", a, 0.5f, -180, 180, "%.0f deg")) { p.yaw = a[0]; p.pitch = std::clamp(a[1], -89.f, 89.f); ch = true; } ImGui::PopID(); }
        return ch;
    }

bool App::LookCombo(const char* id, std::string& v) {
        bool ch = false;
        if (ImGui::BeginCombo(id, v.c_str())) { for (auto& n : particlePresets()) if (ImGui::Selectable(n.c_str(), v == n)) { v = n; ch = true; } ImGui::EndCombo(); }
        return ch;
    }

bool App::ClipCombo(const char* id, const std::string& model, std::string& v) {
        bool ch = false; auto it = meshModels.find(model);
        bool found = !v.empty() && it != meshModels.end() && it->second.findClip(v) >= 0;
        std::string shown = v.empty() ? "(none)" : v; if (!v.empty() && !found) shown += "  (not in the model)";
        float w = ImGui::CalcItemWidth(); if (found) ImGui::SetNextItemWidth(std::max(60.f, w - 90 * settings.uiScale));
        if (ImGui::BeginCombo(id, shown.c_str())) {
            if (ImGui::Selectable("(none)", v.empty())) { v.clear(); ch = true; }
            if (it != meshModels.end()) for (auto& c : it->second.clips) if (ImGui::Selectable(c.name.c_str(), v == c.name)) { v = c.name; ch = true; }
            ImGui::EndCombo();
        }
        if (found) {   // that animation's own speed (the same as in the 3D viewer: everywhere it plays)
            ImGui::SameLine(); ImGui::SetNextItemWidth(84 * settings.uiScale);
            float sp = animBlends.speedOf(model, v); ImGui::PushID(id);
            if (ImGui::DragFloat("##sp", &sp, 0.01f, 0.1f, 4.f, "x %.2f")) { animBlends.setSpeed(model, v, std::round(std::clamp(sp, 0.1f, 4.f) * 100) / 100); SaveAnimBlends(); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("How fast \"%s\" plays, everywhere (x 1: as made).\nDrag, or double-click to type. Right-click: back to x 1.", v.c_str());
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) { animBlends.setSpeed(model, v, 1.f); SaveAnimBlends(); }
            ImGui::PopID();
        }
        return ch;
    }

void App::WeaponsTab() {
        float ui = settings.uiScale; bool ch = false;
        if (weapons.empty()) {
            ImGui::Spacing(); Hint("Beams: each is an arm cannon model with three points (where it turns, where the flash comes from, where shots come out), and what it shoots. Missiles come from the cannon too. Idle, walking and landing movement is made by the engine; the firing animations come from the model.");
            if (ImGui::Button("Start with a Power Beam and a Wave Beam")) { weapons = defaultWeapons(); weapSel = 0; SaveHud(); }
            ImGui::SameLine(); if (ImGui::Button("Start empty (one beam)")) { Beam b; b.model = "@arm-cannon"; weapons.beams.push_back(b); weapSel = 0; SaveHud(); }
            return;
        }
        weapSel = std::clamp(weapSel, 0, (int)weapons.beams.size() - 1); weapState.current = weapSel;
        float listW = 210 * ui, propW = 340 * ui, sp = ImGui::GetStyle().ItemSpacing.x;
        ImGui::BeginChild("weaplist", ImVec2(listW, 0), ImGuiChildFlags_Borders);
        ImGui::TextDisabled("BEAMS (keys 1-9 in the game)");
        for (int i = 0; i < (int)weapons.beams.size(); i++) { ImGui::PushID(i); std::string l = std::to_string(i + 1) + "  " + weapons.beams[i].name; if (ImGui::Selectable(l.c_str(), weapSel == i && weapMis < 0)) { weapSel = i; weapMis = -1; cannonClip = -1; } ImGui::PopID(); }
        if (FlowButton("+ Beam")) { Beam b = weapons.beams[weapSel]; b.name = "Beam " + std::to_string(weapons.beams.size() + 1); weapons.beams.push_back(b); weapSel = (int)weapons.beams.size() - 1; ch = true; }
        if (FlowButton("Duplicate")) { Beam b = weapons.beams[weapSel]; b.name += " copy"; weapons.beams.insert(weapons.beams.begin() + weapSel + 1, b); weapSel++; ch = true; }
        ImGui::BeginDisabled(weapons.beams.size() < 2); if (FlowButton("Delete")) { weapons.beams.erase(weapons.beams.begin() + weapSel); weapSel = std::max(0, weapSel - 1); ch = true; } ImGui::EndDisabled();
        ImGui::BeginDisabled(weapSel == 0); if (FlowButton("Up")) { std::swap(weapons.beams[weapSel], weapons.beams[weapSel - 1]); weapSel--; ch = true; } ImGui::EndDisabled();
        ImGui::Separator(); ImGui::TextDisabled("MISSILES (all beams; Q: next kind)");
        for (int i = 0; i < (int)weapons.missileTypes.size(); i++) { ImGui::PushID(1000 + i); if (ImGui::Selectable(weapons.missileTypes[i].name.c_str(), weapMis == i)) weapMis = i; ImGui::PopID(); }
        if (FlowButton("+ Missile kind")) { MissileType m = weapons.missileTypes.empty() ? MissileType{} : weapons.missileTypes.back(); m.name = weapons.missileTypes.empty() ? "Missile" : "Missile " + std::to_string(weapons.missileTypes.size() + 1); m.startsOwned = weapons.missileTypes.empty(); weapons.missileTypes.push_back(m); weapMis = (int)weapons.missileTypes.size() - 1; ch = true; }
        if (weapMis >= 0) { ImGui::BeginDisabled(weapons.missileTypes.size() < 2); if (FlowButton("Delete##m")) { weapons.missileTypes.erase(weapons.missileTypes.begin() + weapMis); weapMis = std::min(weapMis, (int)weapons.missileTypes.size() - 1); ch = true; } ImGui::EndDisabled(); }
        ImGui::Separator(); ImGui::TextDisabled("ALL WEAPONS");
        { const char* sm[] = { "Freely (1-9, wheel, Q)", "Never: always the best one", "In the pause menu" }; Prop("Switching"); ch |= ImGui::Combo("##swm", &weapons.switchMode, sm, 3); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Freely: number keys and the mouse wheel pick beams, Q the missile kind.\nNever (like Prime 3): the best one you have, the last one in the list, so put the beams in upgrade order.\nPause menu (like Super Metroid): Esc, then pick the beam and missile kind there.");
        WeaponMotion& mo = weapons.motion;
        Prop("Idle breathing"); ch |= ImGui::SliderFloat("##mi", &mo.idle, 0, 3, "%.2f");
        Prop("Walk bob"); ch |= ImGui::SliderFloat("##mw", &mo.walk, 0, 3, "%.2f");
        Prop("Landing dip"); ch |= ImGui::SliderFloat("##ml", &mo.land, 0, 3, "%.2f");
        Prop("Recoil"); ch |= ImGui::SliderFloat("##mr", &mo.recoil, 0, 3, "%.2f");
        { const char* am[] = { "Classic (mouse turns the camera)", "Free aim (Wii style)" }; Prop("Aiming"); ch |= ImGui::Combo("##aim", &weapons.aimMode, am, 2); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Free aim: the mouse moves a cursor on the screen; the cannon and the shots follow it.\nNear the edges the camera turns, faster the closer you get.");
        if (weapons.aimMode == 1) {
            Prop("Dead zone"); ch |= ImGui::SliderFloat("##dz", &weapons.deadZone, 0, 0.9f, "%.2f");
            Prop("Turning speed"); ch |= ImGui::SliderFloat("##ts", &weapons.turnSpeed, 20, 400, "%.0f deg/s");
            Prop("Cursor speed"); ch |= ImGui::SliderFloat("##cs2", &weapons.cursorSpeed, 0.2f, 4, "%.2f");
            Prop("Cannon follows"); ch |= ImGui::SliderFloat("##cfw", &weapons.cannonFollow, 0, 1.5f, "%.2f");
        }
        ImGui::Separator(); ImGui::TextDisabled("LOCK-ON (right mouse button)");
        {   LockOnSettings& L = weapons.lock;
            Prop("Lock-on"); ch |= ImGui::Checkbox("##lkon", &L.on);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Like Prime's L button: the view stays on an enemy, A / D circle around it,\nshots go to it and missiles steer after it. Jump while circling: a dash to the side.");
            ImGui::BeginDisabled(!L.on);
            { const char* lm[] = { "Hold the button (like Prime)", "A press locks, the next lets go" }; Prop("Button"); ch |= ImGui::Combo("##lkm", &L.mode, lm, 2); }
            Prop("Reach (blocks)"); ch |= ImGui::SliderFloat("##lkr", &L.range, 5, 150, "%.0f");
            Prop("Picks within"); ch |= ImGui::SliderFloat("##lkc", &L.cone, 3, 60, "%.0f deg of the crosshair");
            Prop("View swings"); ch |= ImGui::SliderFloat("##lkt", &L.turnSpeed, 2, 40, "%.0f (higher: snappier)");
            Prop("Out of sight for"); ch |= ImGui::SliderFloat("##lkk", &L.keepTime, 0, 3, "%.1f s, then it lets go");
            Prop("Shots go to the target"); ch |= ImGui::Checkbox("##lkba", &L.beamAim);
            Prop("Beam shots steer"); ch |= ImGui::SliderFloat("##lkbh", &L.beamHoming, 0, 10, L.beamHoming <= 0 ? "no" : "%.1f");
            Prop("Missiles steer"); ch |= ImGui::SliderFloat("##lkmh", &L.missileHoming, 0, 15, L.missileHoming <= 0 ? "no" : "%.1f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("How hard shots fired while locked on turn after the target (radians a second).\n0: they fly straight.");
            Prop("A / D circle the target"); ch |= ImGui::Checkbox("##lko", &L.orbit);
            Prop("Dash (jump + A / D)"); ch |= ImGui::Checkbox("##lkd", &L.dash);
            if (L.dash) { Prop("Dash speed"); ch |= ImGui::SliderFloat("##lkds", &L.dashSpeed, 3, 25, "%.1f blocks/s"); }
            Prop("Scan Visor locks too"); ch |= ImGui::Checkbox("##lks", &L.scanLock);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Holding the right mouse button to scan also keeps the view on what you scan.");
            Prop("Nothing to lock: hold the view"); ch |= ImGui::Checkbox("##lkla", &L.holdLooksAhead);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Holding the button with nothing to lock onto:\nOn (like Prime): the view stays still, so you can strafe straight.\nOff: the mouse still turns the view.");
            Prop("Marker colour"); ch |= ColorU32("##lkcol", L.color);
            Prop("Locked colour"); ch |= ColorU32("##lkcol2", L.lockedColor);
            ImGui::EndDisabled();
        }
        Prop("Cannon in front of the HUD"); ch |= ImGui::Checkbox("##cf", &weapons.cannonInFront);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The cannon has its own layer, so it never cuts into the HUD.\nOff (like a visor): the HUD is drawn over the cannon.\nOn: the cannon covers the HUD.");
        ImGui::EndChild();
        ImGui::SameLine();
        Beam& b = weapons.beams[weapSel];
        float midW = std::max(200.f, ImGui::GetContentRegionAvail().x - propW - sp), midH = ImGui::GetContentRegionAvail().y;
        ImGui::BeginChild("weapmid", ImVec2(midW, midH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        {   // the cannon alone: drag the points
            ImVec2 isz(midW, std::floor(midH * 0.55f)); weapWant = isz;
            ImVec2 o = ImGui::GetCursorScreenPos();
            if (weapView.srv) ImGui::Image((ImTextureID)(intptr_t)weapView.srv.Get(), isz); else ImGui::Dummy(isz);
            ImGui::SetCursorScreenPos(o); ImGui::InvisibleButton("worbit", isz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
            ImGuiIO& io = ImGui::GetIO();
            FrameRef f = ModelNamed(b.model); WorldObject vo; vo.model = b.model;
            V3 centre{ 0, 0.3, 0 }; if (f) { centre = { 0, f->sy * 0.5, 0 }; }
            weapEye = { centre.x + std::sin(weapYaw) * std::cos(weapPitch) * weapDist, centre.y + std::sin(weapPitch) * weapDist, centre.z - std::cos(weapYaw) * std::cos(weapPitch) * weapDist };
            XMVECTOR fwd = XMVector3Normalize(XMVectorSet((float)(centre.x - weapEye.x), (float)(centre.y - weapEye.y), (float)(centre.z - weapEye.z), 0));
            weapVP = XMMatrixLookToLH(XMVectorZero(), fwd, XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovLH(XMConvertToRadians(45), isz.x / isz.y, 0.02f, 200);
            ImDrawList* dl = ImGui::GetWindowDrawList(); dl->PushClipRect(o, ImVec2(o.x + isz.x, o.y + isz.y), true);
            auto P = [&](V3 a, ImVec2& s) { bool k; ViewerProject(weapVP, weapEye, o, isz, a, s, k); return k; };
            auto L = [&](V3 a, V3 c, ImU32 col, float t) { ImVec2 p, q; if (P(a, p) && P(c, q)) dl->AddLine(p, q, col, t); };
            WeaponPoint* pts[3] = { &b.pivot, &b.muzzle, &b.emitter }; const char* names[3] = { "Pivot", "Muzzle", "Emitter" };
            ImU32 cols[3] = { IM_COL32(255, 255, 255, 255), IM_COL32(255, 160, 60, 255), IM_COL32(90, 220, 255, 255) };
            ImVec2 sc[3]; bool vis[3] = {};
            if (f) for (int k = 0; k < 3; k++) {
                V3 wpos = objectPoint(vo, *f, pts[k]->pos); vis[k] = P(wpos, sc[k]);
                float s = weapPoint == k ? 2.5f : 1.5f; double len = std::max(0.25, std::max({ f->sx, f->sy, f->sz }) * 0.45);
                if (k == 0) { L(wpos - V3{ 0.06, 0, 0 }, wpos + V3{ 0.06, 0, 0 }, cols[k], s); L(wpos - V3{ 0, 0.06, 0 }, wpos + V3{ 0, 0.06, 0 }, cols[k], s); L(wpos - V3{ 0, 0, 0.06 }, wpos + V3{ 0, 0, 0.06 }, cols[k], s); }
                else {   // an arrow: where it aims
                    V3 d = pointDir(*pts[k]), tip = wpos + d * len, side = Norm(cross(d, std::fabs(d.y) > 0.9 ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 }));
                    L(wpos, tip, cols[k], s); L(tip, tip - d * (len * 0.25) + side * (len * 0.12), cols[k], s); L(tip, tip - d * (len * 0.25) - side * (len * 0.12), cols[k], s);
                }
                if (vis[k]) { dl->AddCircleFilled(sc[k], weapPoint == k ? 6.f : 4.f, cols[k]); dl->AddText(ImVec2(sc[k].x + 8, sc[k].y - 8), cols[k], names[k]); }
            }
            // drag a point: it moves across the screen; plain drag elsewhere turns the view
            if (ImGui::IsItemActivated()) {
                weapDrag = -1; float best = 14 * 14 * ui * ui;
                for (int k = 0; k < 3; k++) if (vis[k]) { float dx = io.MousePos.x - sc[k].x, dy = io.MousePos.y - sc[k].y; if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; weapDrag = k; } }
                if (weapDrag >= 0) weapPoint = weapDrag;
            }
            if (ImGui::IsItemActive() && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) {
                if (weapDrag >= 0 && f) {
                    V3 fw = Norm(centre - weapEye), right = Norm(cross({ 0, 1, 0 }, fw)), up = cross(fw, right);
                    double px = 2 * weapDist * std::tan(XMConvertToRadians(45) * 0.5) / std::max(1.f, isz.y);
                    V3 mv = right * (io.MouseDelta.x * px) - up * (io.MouseDelta.y * px);
                    pts[weapDrag]->pos = pts[weapDrag]->pos + mv; ch = true;
                } else { weapYaw += io.MouseDelta.x * 0.01f; weapPitch = std::clamp(weapPitch + io.MouseDelta.y * 0.01f, -1.4f, 1.4f); }
            }
            if (ImGui::IsItemDeactivated()) weapDrag = -1;
            if (ImGui::IsItemHovered() && io.MouseWheel != 0) weapDist = std::clamp(weapDist * (io.MouseWheel > 0 ? 0.88f : 1.14f), 0.3f, 30.f);
            if (!f) dl->AddText(ImVec2(o.x + 10, o.y + 30), IM_COL32(255, 160, 120, 255), "Pick a model for this beam (on the right).");
            dl->AddText(ImVec2(o.x + 8, o.y + 6), IM_COL32(230, 230, 240, 210), "Drag a point to move it, drag elsewhere to turn, wheel to zoom");
            dl->PopClipRect();
        }
        if (ImGui::RadioButton("Camera preview", !weapTimelineView)) weapTimelineView = false; ImGui::SameLine();
        if (ImGui::RadioButton("Timeline (animation speed, sounds, when the shot leaves)", weapTimelineView)) weapTimelineView = true;
        if (weapTimelineView) TimelineEditor(b, ImGui::GetContentRegionAvail(), ch);
        else {   // through the camera: the cannon where it sits, with the HUD
            float rowH = ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing();
            float asp = (float)rw / std::max(1, rh); ImVec2 psz(midW, midW / asp); if (psz.y > rowH) psz = ImVec2(rowH * asp, rowH);
            hudPrevWant = ImVec2(std::floor(psz.x), std::floor(psz.y));
            if (hudPrev.srv) ImGui::Image((ImTextureID)(intptr_t)hudPrev.srv.Get(), psz); else ImGui::Dummy(psz);
            if (ImGui::Button("Fire")) StartTimeline(weapSel, Beam::Fire);
            ImGui::SameLine(); if (ImGui::Button("Charged")) StartTimeline(weapSel, Beam::Charged);
            ImGui::SameLine(); if (ImGui::Button("Missile")) StartTimeline(weapSel, Beam::MissileShot);
            ImGui::SameLine(); if (ImGui::Button("Walk")) hudWiggle = 0;
            ImGui::SameLine(); if (ImGui::Button("Land")) { previewPose.update(weapons.motion, 0, 0, true, 24, 0); previewSway.update(hud.sway, 0, 0, 0, 0, true, 24); }
            ImGui::SameLine(); ImGui::TextDisabled("(the preview; shoot for real with F5)");
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("weapprops", ImVec2(0, 0), ImGuiChildFlags_Borders);
        if (weapMis >= 0 && weapMis < (int)weapons.missileTypes.size()) ch |= MissilePanel(weapons.missileTypes[weapMis]);
        else {
        weapMis = -1;
        ImGui::SeparatorText("Beam");
        Prop("Name"); ch |= ImGui::InputText("##bn", &b.name);
        Prop("Arm cannon model");
        if (ImGui::BeginCombo("##bm", b.model.empty() ? "(none)" : b.model.c_str())) {
            for (const std::string& n : PartModels()) if (ImGui::Selectable(n.c_str(), b.model == n)) { b.model = n; cannonClip = -1; ch = true; }
            if (ImGui::Selectable("@arm-cannon (built in)", b.model == "@arm-cannon")) { b.model = "@arm-cannon"; ch = true; }
            ImGui::EndCombo();
        }
        ModelMaterialUI(b.model);
        Prop("Have it from the start"); ch |= ImGui::Checkbox("##bo", &b.startsOwned);
        if (!b.startsOwned) Hint("Found later: a key pickup called \"%s\" gives it.", b.name.c_str());
        ImGui::SeparatorText("Points (drag them in the view)");
        const char* pn[3] = { "Pivot", "Muzzle", "Emitter" };
        for (int k = 0; k < 3; k++) { if (k) ImGui::SameLine(); if (ImGui::RadioButton(pn[k], weapPoint == k)) weapPoint = k; }
        if (weapPoint == 0) { ch |= WeapPointEdit("Pivot", b.pivot, false); Hint("The cannon sits and turns around this point."); }
        if (weapPoint == 1) { ch |= WeapPointEdit("Muzzle", b.muzzle, true); Hint("The flash comes from here, along its arrow."); }
        if (weapPoint == 2) { ch |= WeapPointEdit("Emitter", b.emitter, true); Hint("Shots start here and fly to where the crosshair points."); }
        ImGui::SeparatorText("In front of the camera");
        ch |= DragV3("Position", b.viewPos, 0.005f, "%.3f");
        { float r[3] = { b.viewYaw, b.viewPitch, b.viewRoll }; Prop("Turn"); if (ImGui::DragFloat3("##br", r, 0.5f, -180, 180, "%.0f deg")) { b.viewYaw = r[0]; b.viewPitch = r[1]; b.viewRoll = r[2]; ch = true; } }
        { float s = (float)b.scale; Prop("Size"); if (ImGui::DragFloat("##bs", &s, 0.005f, 0.01f, 20, "x %.3f")) { b.scale = std::max(0.01f, s); ch = true; } }
        Prop("Sway amount"); ch |= ImGui::SliderFloat("##bsw", &b.sway, 0, 2, "%.2f");
        if (ImGui::SmallButton("Same place for every beam")) { for (Beam& o : weapons.beams) { o.viewPos = b.viewPos; o.viewYaw = b.viewYaw; o.viewPitch = b.viewPitch; o.viewRoll = b.viewRoll; o.scale = b.scale; o.sway = b.sway; } ch = true; }
        ImGui::SeparatorText("Shots");
        { float c[3] = { ((b.color >> 16) & 255) / 255.f, ((b.color >> 8) & 255) / 255.f, (b.color & 255) / 255.f }; Prop("Colour"); if (ImGui::ColorEdit3("##bc", c)) { b.color = ((uint32_t)(c[0] * 255 + 0.5f) << 16) | ((uint32_t)(c[1] * 255 + 0.5f) << 8) | (uint32_t)(c[2] * 255 + 0.5f); ch = true; } }
        { const char* st[] = { "Particles only", "Glowing 3D orb" }; Prop("Looks like"); ch |= ImGui::Combo("##bsty", &b.shotStyle, st, 2); }
        Prop("Trail"); ch |= LookCombo("##bt", b.shotLook);
        Prop("Hit"); ch |= LookCombo("##bh", b.hitLook);
        Prop("Muzzle flash"); ch |= LookCombo("##bf", b.flashLook);
        Prop("Speed"); ch |= ImGui::SliderFloat("##bsp", &b.speed, 2, 200, "%.0f blocks/s");
        Prop("Shots per second"); ch |= ImGui::SliderFloat("##bfr", &b.fireRate, 0.2f, 30, "%.1f");
        ImGui::BeginDisabled(b.charge); Prop("Hold to keep firing"); ch |= ImGui::Checkbox("##ba", &b.auto_); ImGui::EndDisabled();
        Prop("Damage"); ch |= ImGui::SliderFloat("##bd", &b.damage, 0, 500, "%.0f");
        Prop("Range"); ch |= ImGui::SliderFloat("##brg", &b.range, 5, 300, "%.0f blocks");
        Prop("Thickness"); ch |= ImGui::SliderFloat("##bz", &b.size, 0.01f, 0.6f, "%.2f blocks");
        Prop("Impact sphere"); ch |= ImGui::SliderFloat("##bsph", &b.hitSphere, 0, 4, "%.2f blocks");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A glowing see-through bubble that grows where the shot hits, then fades. 0: none.");
        Prop("Firing animation"); ch |= ClipCombo("##bfc", b.model, b.fireClip);
        Prop("Wait until it is done"); ch |= ImGui::Checkbox("##bw", &b.waitForAnim);
        ImGui::SeparatorText("The cannon's glow (its emission map)");
        ch |= GlowAnimUI("bga", b.glow.idle);
        Prop("Lights up when shooting"); ch |= ImGui::SliderFloat("##bgf", &b.glow.shotFlash, 0, 6, b.glow.shotFlash <= 0 ? "no" : "+ %.1f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The moment a shot (or a missile) leaves, the glow flashes this much brighter, then fades back.");
        if (b.glow.shotFlash > 0) { Prop("Fades in"); ch |= ImGui::SliderFloat("##bgd", &b.glow.shotFade, 0.05f, 1.5f, "%.2f s"); }
        if (!ModelEmitOf(b.model).on && materials.of(ModelMatKey(b.model)).glow <= 0) Hint("Its model has no emission map (or glow) yet: Models, pick it, its material.");
        ImGui::SeparatorText("Charge shot (hold the button)");
        Prop("Can charge"); ch |= ImGui::Checkbox("##cc", &b.charge);
        if (b.charge) {
            Prop("Time to charge"); ch |= ImGui::SliderFloat("##ct", &b.chargeTime, 0.2f, 5, "%.1f s");
            Prop("Charge look"); ch |= LookCombo("##cl", b.chargeLook);
            Prop("Damage"); ch |= ImGui::SliderFloat("##cd", &b.chargeDamage, 1, 20, "x %.1f");
            Prop("Size"); ch |= ImGui::SliderFloat("##cs", &b.chargeSize, 1, 10, "x %.1f");
            Prop("Speed"); ch |= ImGui::SliderFloat("##csp", &b.chargeSpeed, 0.1f, 3, "x %.2f");
            Prop("Impact sphere"); ch |= ImGui::SliderFloat("##csph", &b.chargeSphere, 0, 8, "%.1f blocks");
            Prop("Charging animation"); ch |= ClipCombo("##cca", b.model, b.chargingClip);
            Prop("Full (loops)"); ch |= ClipCombo("##cfa", b.model, b.chargedClip);
            Prop("Charged shot animation"); ch |= ClipCombo("##csa", b.model, b.chargedShotClip);
            Prop("Glows while charging"); ch |= ImGui::SliderFloat("##cgl", &b.glow.chargeGlow, 0, 5, b.glow.chargeGlow <= 0 ? "no" : "+ %.1f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The cannon's glow (its emission map) gets this much brighter as the charge fills, and throbs when it is full.");
            Hint("A tap fires a normal shot. Hold: it charges at the muzzle; let go when it is full for the charged shot. (Holding to keep firing is off while a beam can charge.) The HUD can show it: Shows > Beam charge.");
        }
        {   // a sound for every moment, in the order they happen
            if (scrollToBeamSounds) { ImGui::SetScrollHereY(0.05f); scrollToBeamSounds = false; }
            ImGui::SeparatorText("Sounds (each moment)");
            auto slot = [&](const char* id, const char* when, SoundSet& set) { ImGui::TextColored(ImVec4(0.55f, 0.85f, 1, 1), "%s", when); ch |= SoundSetEdit(id, set); };
            slot("bfire", "1. A shot leaves the cannon", b.fireSound);
            slot("bhit", "2. It hits something", b.hitSound);
            if (b.charge) {
                slot("cup", "3. Charging: from holding the button until it is full (then cut off)", b.chargeUp);
                slot("cdone", "4. Full: plays once", b.chargeDone);
                slot("cloop", "5. Full: a loop until you let go", b.chargedLoop);
                slot("cshot", "6. The charged shot leaves the cannon", b.chargedShotSound);
                slot("chit", "7. The charged shot hits (none: the normal hit, 2)", b.chargedHitSound);
            }
            Hint("Several sounds in one slot: a random one each time. To time sounds exactly with the cannon's animation, put them on the timelines below instead (they play as well).");
        }
        ImGui::SeparatorText("Missiles from this cannon (F)");
        Prop("Missile animation"); ch |= ClipCombo("##mcl", b.model, b.missileClip);
        Prop("Wait until it is done"); ch |= ImGui::Checkbox("##mwt", &b.missileWait);
        Hint("The missiles themselves are the same for every beam: pick them in the list on the left (MISSILES).");
        Hint("Damage counts once there are enemies (G5). Doors can ask for a beam or missiles (door Inspector: Opened by).");
        }
        ImGui::EndChild();
        if (ch) SaveHud();
    }

bool App::MissilePanel(MissileType& m) {
        bool ch = false; int i = (int)(&m - weapons.missileTypes.data());
        ImGui::SeparatorText(i == 0 ? "Missile (the plain one)" : "Missile kind");
        Prop("Name"); ch |= ImGui::InputText("##mn", &m.name);
        Prop("Model");
        if (ImGui::BeginCombo("##mmod", m.model.empty() ? "(none)" : m.model.c_str())) {
            if (ImGui::Selectable("@missile (built in)", m.model == "@missile")) { m.model = "@missile"; ch = true; }
            for (const std::string& n : PartModels()) if (ImGui::Selectable(n.c_str(), m.model == n)) { m.model = n; ch = true; }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("It flies nose first: the model's front is +Z (its long side).");
        ModelMaterialUI(m.model.empty() ? std::string("@missile") : m.model);
        Prop("Length"); ch |= ImGui::SliderFloat("##mlen", &m.size, 0.1f, 3, "%.2f blocks");
        Prop("You have it"); { int o = m.startsOwned ? 0 : 1; const char* ow[] = { "From the start", "Found later (a key pickup with its name)" }; if (ImGui::Combo("##mown", &o, ow, 2)) { m.startsOwned = o == 0; ch = true; } }
        if (!m.startsOwned) { Prop("Picking it up adds"); ch |= ImGui::SliderInt("##madd", &m.adds, 0, 100, m.adds == 0 ? "nothing (just unlocks it)" : "%d to the most"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Added to the most missiles you can carry, then they are all filled up.\nLike Metroid Prime's Missile Launcher: set \"Most\" below to 0 and this to 5."); }
        { float c[3] = { ((m.color >> 16) & 255) / 255.f, ((m.color >> 8) & 255) / 255.f, (m.color & 255) / 255.f }; Prop("Colour"); if (ImGui::ColorEdit3("##mcc", c)) { m.color = ((uint32_t)(c[0] * 255 + 0.5f) << 16) | ((uint32_t)(c[1] * 255 + 0.5f) << 8) | (uint32_t)(c[2] * 255 + 0.5f); ch = true; } }
        Prop("Uses up"); ch |= ImGui::SliderInt("##mcost", &m.cost, 1, 20, m.cost == 1 ? "1 missile" : "%d missiles");
        Prop("Speed"); ch |= ImGui::SliderFloat("##msp", &m.speed, 2, 200, "%.0f blocks/s");
        Prop("Per second (at most)"); ch |= ImGui::SliderFloat("##mrt", &m.rate, 0.2f, 10, "%.1f");
        Prop("Damage"); ch |= ImGui::SliderFloat("##mdm", &m.damage, 0, 1000, "%.0f");
        Prop("Trail"); ch |= LookCombo("##mtl", m.trailLook);
        Prop("Hit"); ch |= LookCombo("##mhl", m.hitLook);
        Prop("Impact sphere"); ch |= ImGui::SliderFloat("##msph", &m.sphere, 0, 10, "%.1f blocks");
        ImGui::TextDisabled("Launch sound"); ch |= SoundSetEdit("mlaunch", m.launch);
        ImGui::TextDisabled("Hit sound"); ch |= SoundSetEdit("mhit", m.hit);
        ImGui::SeparatorText("The missile supply (all kinds)");
        Prop("Counter"); ch |= ImGui::InputText("##mc", &weapons.missileCounter);
        Prop("At the start"); ch |= ImGui::SliderInt("##ms", &weapons.missileStart, 0, 255);
        Prop("Most"); ch |= ImGui::SliderInt("##mm", &weapons.missileMax, 0, 255);
        Hint("Every kind uses the same missiles. A door or breakable block set to \"Missile\" opens for any kind; one set to a kind's name (like Super Missile) only for that kind. The cannon's missile animation is set on each beam.");
        return ch;
    }

void App::InitAudio() {
        if (FAILED(XAudio2Create(&xa, 0, XAUDIO2_DEFAULT_PROCESSOR))) { Log("sound: XAudio2 could not start"); return; }
        if (FAILED(xa->CreateMasteringVoice(&master))) { Log("sound: no sound device"); xa->Release(); xa = nullptr; return; }
        XAUDIO2_VOICE_DETAILS d; master->GetVoiceDetails(&d); masterChannels = (int)d.InputChannels; audioOk = true;
        if (FAILED(xa->CreateSubmixVoice(&gameMix, d.InputChannels, d.InputSampleRate, XAUDIO2_VOICE_USEFILTER))) gameMix = nullptr;   // the game's sounds go through here (muffled under water)
        mixRate = d.InputSampleRate;
    }

void App::UpdateMuffle(double dt, bool under) {   // under water: a low-pass filter on everything but menus and music
        if (!gameMix) return;
        muffleNow += ((under ? 1.f : 0.f) - muffleNow) * (float)std::min(1.0, dt * 8);
        float hz = std::exp(std::log(20000.f) + (std::log(std::clamp(playerSounds.muffleHz, 100.f, 20000.f)) - std::log(20000.f)) * muffleNow);
        XAUDIO2_FILTER_PARAMETERS fp{ LowPassFilter, std::min(1.f, 2.f * std::sin(3.14159265f * std::min(hz, mixRate / 6.f) / (float)mixRate)), 1.0f };
        gameMix->SetFilterParameters(&fp);
    }

void App::ShutdownAudio() {
        StopSoundBackground();
        for (Voice& v : voices) if (v.v) v.v->DestroyVoice(); voices.clear();
        if (gameMix) gameMix->DestroyVoice(); gameMix = nullptr;
        if (master) master->DestroyVoice(); master = nullptr; if (xa) xa->Release(); xa = nullptr; audioOk = false;
    }

void App::SoundsInBackground(const std::vector<std::string>& files, bool first) {
        std::lock_guard<std::mutex> lk(sndBg.mx);
        for (const std::string& f : files) {
            if (soundCache.count(f) || sndBg.done.count(f) || Lower(fs::u8path(f).extension().u8string()) != ".wav") continue;   // (other kinds go through Windows: read when played)
            if (!sndBg.asked.insert(f).second) { if (!first) continue; for (auto it = sndBg.todo.begin(); it != sndBg.todo.end(); ++it) if (it->first == f) { auto j = *it; sndBg.todo.erase(it); sndBg.todo.push_front(j); break; } continue; }
            std::pair<std::string, std::string> j{ f, SoundsDir() + "/" + f };
            if (first) sndBg.todo.push_front(j); else sndBg.todo.push_back(j);
        }
        if (!sndBg.th.joinable()) sndBg.th = std::thread([this] {
            for (;;) {
                std::pair<std::string, std::string> j;
                { std::unique_lock<std::mutex> lk(sndBg.mx); sndBg.cv.wait(lk, [this] { return sndBg.quit || !sndBg.todo.empty(); }); if (sndBg.quit) return; j = sndBg.todo.front(); sndBg.todo.pop_front(); }
                auto d = std::make_shared<WavData>(); std::string raw, err;
                bool ok = vfsRead(j.second, raw);
                if (ok) { std::vector<uint8_t> bytes(raw.begin(), raw.end()); std::string().swap(raw); ok = readWav(bytes, *d, err); }
                std::lock_guard<std::mutex> lk(sndBg.mx); sndBg.done[j.first] = ok ? d : nullptr;
            }
        });
        sndBg.cv.notify_one();
    }

bool App::SoundReady(const std::string& file) {
        if (soundCache.count(file)) return true;
        { std::lock_guard<std::mutex> lk(sndBg.mx); auto it = sndBg.done.find(file); if (it != sndBg.done.end()) { if (it->second) soundCache[file] = it->second; sndBg.done.erase(it); return true; } }   // (failed: LoadSound says why)
        if (Lower(fs::u8path(file).extension().u8string()) != ".wav") return true;   // (read right away when played)
        SoundsInBackground({ file }, true); return false;
    }

void App::StopSoundBackground() {
        { std::lock_guard<std::mutex> lk(sndBg.mx); sndBg.quit = true; } sndBg.cv.notify_all();
        if (sndBg.th.joinable()) sndBg.th.join();
    }

std::shared_ptr<WavData> App::LoadSound(const std::string& file) {
        if (file.empty()) return nullptr;
        auto it = soundCache.find(file); if (it != soundCache.end()) return it->second;
        { std::lock_guard<std::mutex> lk(sndBg.mx); auto d = sndBg.done.find(file); if (d != sndBg.done.end() && d->second) { soundCache[file] = d->second; auto r = d->second; sndBg.done.erase(d); return r; } }   // (read in the background already)
        SlowTimer st{ this, "a sound read from disk and decoded: " + file };
        std::shared_ptr<WavData>& w = soundCache[file];
        auto d = std::make_shared<WavData>(); std::string err;
        if (Lower(fs::u8path(file).extension().u8string()) != ".wav") {   // MP3, M4A, WMA, FLAC...: through Windows
            if (!media::loadAudio(SoundsDir() + "/" + file, d->channels, d->rate, d->samples, err)) { Toast(file + ": " + err); return nullptr; }
            w = d; return w;
        }
        std::string raw; if (!vfsRead(SoundsDir() + "/" + file, raw)) return nullptr;
        std::vector<uint8_t> bytes(raw.begin(), raw.end());
        if (!readWav(bytes, *d, err)) { Toast(file + ": " + err); return nullptr; }
        w = d; return w;
    }

std::vector<std::string> App::SoundFiles() const {
        std::vector<std::string> v;
        for (const VfsEntry& e : vfsList(SoundsDir())) { if (e.dir) continue; std::string x = Lower(fs::u8path(e.name).extension().u8string());
            if (x == ".wav" || x == ".mp3" || x == ".m4a" || x == ".aac" || x == ".wma" || x == ".flac") v.push_back(e.name); }
        std::sort(v.begin(), v.end()); return v;
    }

IXAudio2SourceVoice* App::PlaySound(const SoundUse& s, float vol, const V3* at, int tag, bool loop) {
        if (!audioOk || s.empty() || vol <= 0.001f) return nullptr;
        std::shared_ptr<WavData> w = LoadSound(s.file); if (!w || w->samples.empty()) return nullptr;
        if (voices.size() >= 48) {   // too many: the oldest one stops (never the roll loop)
            auto old = std::find_if(voices.begin(), voices.end(), [](const Voice& v) { return v.tag != TAG_ROLL && v.tag != TAG_MUSIC; });
            if (old != voices.end()) { old->v->DestroyVoice(); voices.erase(old); }
        }
        WAVEFORMATEX fmt{}; fmt.wFormatTag = WAVE_FORMAT_IEEE_FLOAT; fmt.nChannels = (WORD)w->channels; fmt.nSamplesPerSec = (DWORD)w->rate; fmt.wBitsPerSample = 32;
        fmt.nBlockAlign = (WORD)(4 * w->channels); fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
        bool viaMix = gameMix && soundCat != SND_MENUS && soundCat != SND_MUSIC;
        XAUDIO2_SEND_DESCRIPTOR sd{ 0, viaMix ? (IXAudio2Voice*)gameMix : (IXAudio2Voice*)master }; XAUDIO2_VOICE_SENDS sends{ 1, &sd };
        IXAudio2SourceVoice* v = nullptr; if (FAILED(xa->CreateSourceVoice(&v, &fmt, 0, 4.f, nullptr, &sends))) return nullptr;
        UINT32 frames = (UINT32)(w->samples.size() / w->channels), begin = (UINT32)std::clamp((double)s.trimStart * w->rate, 0.0, (double)frames - 1);
        UINT32 len = s.length > 0 ? (UINT32)std::min<double>(s.length * w->rate, frames - begin) : 0;
        XAUDIO2_BUFFER b{}; b.AudioBytes = (UINT32)(w->samples.size() * 4); b.pAudioData = (const BYTE*)w->samples.data(); b.Flags = XAUDIO2_END_OF_STREAM; b.PlayBegin = begin; b.PlayLength = len;
        if (loop) { b.LoopBegin = begin; b.LoopLength = len; b.LoopCount = XAUDIO2_LOOP_INFINITE; }
        float volume = s.volume * vol * CatVolume(soundCat);
        if (at) {   // in the world: quieter with distance, and from its side
            V3 d = *at - player.eye(); double dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            volume *= (float)std::clamp(1.0 - dist / 40.0, 0.0, 1.0); volume *= volume > 0 ? 1.f : 0.f;
            if (w->channels == 1 && masterChannels >= 2 && dist > 0.01) {
                V3 r = Norm(cross({ 0, 1, 0 }, player.forward())); float pan = (float)std::clamp((d.x * r.x + d.y * r.y + d.z * r.z) / dist, -1.0, 1.0);
                std::vector<float> m(masterChannels, 0.f); m[0] = std::sqrt(0.5f * (1 - pan)); m[1] = std::sqrt(0.5f * (1 + pan));
                v->SetOutputMatrix(viaMix ? (IXAudio2Voice*)gameMix : (IXAudio2Voice*)master, 1, masterChannels, m.data());
            }
        }
        v->SetVolume(volume); v->SetFrequencyRatio(soundCat == SND_MUSIC ? 1.f : randomPitch(s, soundSeed));   // (music: never pitched - not by its pitch, not by a random change)
        std::shared_ptr<WavData> baked;   // music with loop points (the Audio editor): the intro once, then the loop round and round
        if (loop && soundCat == SND_MUSIC) if (const mc::MusicLoop* L = musicLoops.find(s.file); L && L->on) {
            mc::LoopFrames lf; baked = BakedLoop(s.file, w, *L, lf);
            if (baked && lf.ok) { if (!SubmitLoop(v, *w, *baked, lf, musicFrom)) { Log("music: the loop points of " + s.file + " could not be used (it plays whole)"); v->FlushSourceBuffers(); baked = nullptr; } }
            else baked = nullptr;
        }
        if (!baked && FAILED(v->SubmitSourceBuffer(&b))) { v->DestroyVoice(); return nullptr; }
        v->Start(); voices.push_back({ v, w, tag, baked });
        return v;
    }

std::shared_ptr<WavData> App::BakedLoop(const std::string& file, const std::shared_ptr<WavData>& w, const mc::MusicLoop& L, mc::LoopFrames& lf) {
        BakedEntry& e = bakedLoops[file];
        if (!e.out || e.src != w || e.L != L) {
            e.L = L; e.src = w; e.out = std::make_shared<WavData>(); e.out->channels = w->channels; e.out->rate = w->rate;
            mc::bakeLoop(w->samples, w->channels, w->rate, L, e.out->samples, e.lf);
        }
        lf = e.lf; return e.lf.ok ? e.out : nullptr;
    }

bool App::SubmitLoop(IXAudio2SourceVoice* v, const WavData& orig, const WavData& bk, const mc::LoopFrames& lf, UINT32 from) {
        size_t S = (size_t)std::llround((double)lf.seam * bk.rate); bool post = S >= 2 && lf.start < S;   // (the tail blended into the loop's start: the first time through, the start plays as it is)
        UINT32 P = post ? (UINT32)std::min<size_t>(lf.start + S, lf.end - 1) : lf.start;
        if (from >= lf.end) from = lf.start;
        if (from < P) {
            XAUDIO2_BUFFER a{}; a.AudioBytes = (UINT32)(orig.samples.size() * 4); a.pAudioData = (const BYTE*)orig.samples.data(); a.PlayBegin = from; a.PlayLength = P - from;
            if (FAILED(v->SubmitSourceBuffer(&a))) return false;
            from = P;
        }
        XAUDIO2_BUFFER b{}; b.AudioBytes = (UINT32)(bk.samples.size() * 4); b.pAudioData = (const BYTE*)bk.samples.data(); b.Flags = XAUDIO2_END_OF_STREAM;
        b.PlayBegin = from; b.PlayLength = lf.end - from; b.LoopBegin = lf.start; b.LoopLength = lf.end - lf.start; b.LoopCount = XAUDIO2_LOOP_INFINITE;
        return SUCCEEDED(v->SubmitSourceBuffer(&b));
    }

IXAudio2SourceVoice* App::PlaySound(SoundSet& set, float vol, const V3* at, int tag) { const SoundUse* u = set.pick(soundSeed); return u ? PlaySound(*u, vol, at, tag) : nullptr; }

float App::CatVolume(int cat) const {
        float g = cat == SND_WEAPONS ? settings.volWeapons : cat == SND_MOVEMENT ? settings.volMovement : cat == SND_ENEMIES ? settings.volEnemies
                : cat == SND_MENUS ? settings.volMenus : cat == SND_MUSIC ? settings.volMusic : settings.volWorld;
        return std::clamp(settings.soundVolume, 0.f, 2.f) * std::clamp(g, 0.f, 2.f);
    }

bool App::SoundSetEdit(const char* id, SoundSet& set) {
        bool ch = false; ImGui::PushID(id); int drop = -1;
        for (int i = 0; i < (int)set.sounds.size(); i++) {
            ImGui::PushID(i);
            ImGui::BeginGroup();   // left: its number and the remove button
            if (set.sounds.size() > 1) ImGui::TextDisabled("%d", i + 1);
            if (ImGui::SmallButton("x")) drop = i;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Remove this sound");
            ImGui::EndGroup(); ImGui::SameLine();
            ImGui::BeginGroup(); ch |= SoundEdit("s", set.sounds[i], true); ImGui::EndGroup();
            ImGui::PopID();
        }
        if (drop >= 0) { set.sounds.erase(set.sounds.begin() + drop); set.last = -1; ch = true; }
        if (ImGui::SmallButton(set.sounds.empty() ? "+ Sound" : "+ Another sound")) {
            SoundUse u; if (!set.sounds.empty()) { u = set.sounds.back(); u.file.clear(); } set.sounds.push_back(u); ch = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("+ Import several...")) {   // pick many WAVs: each one becomes a variation
            std::error_code ec; fs::create_directories(fs::u8path(SoundsDir()), ec); int n = 0;
            for (const std::string& f : PickFiles("WAV sounds (*.wav)\0*.wav\0", "Import sounds (pick as many as you like)")) {
                fs::path src = fs::u8path(f); std::string name = src.filename().u8string();
                fs::copy_file(src, fs::u8path(SoundsDir() + "/" + name), fs::copy_options::overwrite_existing, ec);
                if (ec) continue; soundCache.erase(name);
                SoundUse u; if (!set.sounds.empty()) u = set.sounds.back(); u.file = name; set.sounds.push_back(u); n++;
            }
            set.sounds.erase(std::remove_if(set.sounds.begin(), set.sounds.end(), [](const SoundUse& u) { return u.empty(); }), set.sounds.end());
            if (n) { Toast(std::to_string(n) + " sound(s) added"); ch = true; }
        }
        if (set.sounds.size() > 1) { ImGui::SameLine(); ImGui::TextDisabled("%d sounds: a random one each time", (int)set.sounds.size()); }
        ImGui::PopID(); return ch;
    }

void App::StopSounds(int tag) { for (Voice& v : voices) if (v.tag == tag && v.v) { v.v->Stop(); v.v->DestroyVoice(); v.v = nullptr; } voices.erase(std::remove_if(voices.begin(), voices.end(), [](const Voice& v) { return !v.v; }), voices.end()); }

void App::UpdateAudio() {   // finished sounds let go
        for (Voice& v : voices) { XAUDIO2_VOICE_STATE st; v.v->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED); if (st.BuffersQueued == 0) { v.v->DestroyVoice(); v.v = nullptr; } }
        voices.erase(std::remove_if(voices.begin(), voices.end(), [](const Voice& v) { return !v.v; }), voices.end());
    }

std::vector<std::string> App::PickFiles(const char* filter, const char* title) {
        std::vector<char> buf(1 << 16, 0);
        OPENFILENAMEA o{}; o.lStructSize = sizeof o; o.hwndOwner = hwnd; o.lpstrFilter = filter; o.lpstrFile = buf.data(); o.nMaxFile = (DWORD)buf.size();
        o.lpstrTitle = title; o.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        std::vector<std::string> out; if (!GetOpenFileNameA(&o)) return out;
        std::string first = buf.data(); const char* p = buf.data() + first.size() + 1;
        if (!*p) { out.push_back(first); return out; }
        for (; *p; p += strlen(p) + 1) out.push_back(first + "\\" + p);
        return out;
    }

void App::ImportSounds() {
        std::error_code ec; fs::create_directories(fs::u8path(SoundsDir()), ec); int n = 0;
        for (const std::string& f : PickFiles("Sounds and music (WAV, MP3, M4A, WMA, FLAC)\0*.wav;*.mp3;*.m4a;*.aac;*.wma;*.flac\0", "Import sounds")) {
            fs::path s = fs::u8path(f); std::string name = s.filename().u8string();
            fs::copy_file(s, fs::u8path(SoundsDir() + "/" + name), fs::copy_options::overwrite_existing, ec);
            if (!ec) { n++; soundCache.erase(name); }
        }
        if (n) Toast(std::to_string(n) + " sound(s) imported");
    }

bool App::SoundEdit(const char* id, SoundUse& s, bool cut) {
        bool ch = false; ImGui::PushID(id); float bw = ImGui::GetFrameHeight();
        ImGui::SetNextItemWidth(std::max(60.f, ImGui::GetContentRegionAvail().x - bw - ImGui::GetStyle().ItemSpacing.x));
        if (ImGui::BeginCombo("##file", s.file.empty() ? "(no sound)" : s.file.c_str())) {
            if (ImGui::Selectable("(no sound)", s.file.empty())) { s.file.clear(); ch = true; }
            for (const std::string& f : SoundFiles()) if (ImGui::Selectable(f.c_str(), s.file == f)) { s.file = f; ch = true; }
            ImGui::Separator(); if (ImGui::Selectable("Import sounds...")) ImportSounds();
            ImGui::EndCombo();
        }
        { std::string f; if (AcceptAsset(AssetType::Sound, f)) { s.file = f; ch = true; } }   // (a sound dragged from the Assets)
        ImGui::SameLine(); ImGui::BeginDisabled(s.empty()); if (ImGui::ArrowButton("##play", ImGuiDir_Right)) PlaySound(s); ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip(audioOk ? "Listen" : "No sound device found");
        if (!s.empty()) {
            float row[3] = { s.volume, s.pitch, s.pitchVar };
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::DragFloat3("##vp", row, 0.01f, 0, 4, "%.2f")) { s.volume = std::clamp(row[0], 0.f, 4.f); s.pitch = std::clamp(row[1], 0.05f, 4.f); s.pitchVar = std::clamp(row[2], 0.f, 1.f); ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Volume, pitch, random pitch (how much it changes each time)");
            if (cut) {
                float c2[2] = { s.trimStart, s.length }; ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::DragFloat2("##cut", c2, 0.005f, 0, 600, "%.3f s")) { s.trimStart = std::max(0.f, c2[0]); s.length = std::max(0.f, c2[1]); ch = true; }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Start into the sound, and how long (0: to the end) - %.2f s in all", SoundSeconds(s.file));
            }
        }
        ImGui::PopID(); return ch;
    }

std::vector<std::string> App::MusicFiles() const {   // "music/<file>", sorted
        std::vector<std::string> v;
        for (const VfsEntry& e : vfsList(SoundsDir() + "/music")) { if (e.dir) continue; std::string x = Lower(fs::u8path(e.name).extension().u8string());
            if (x == ".wav" || x == ".mp3" || x == ".m4a" || x == ".aac" || x == ".wma" || x == ".flac") v.push_back("music/" + e.name); }
        std::sort(v.begin(), v.end()); return v;
    }

std::string App::MusicTitle(const std::string& f) { std::string t = f.rfind("music/", 0) == 0 ? f.substr(6) : f; size_t d = t.rfind('.'); return d == std::string::npos ? t : t.substr(0, d); }

void App::ImportMusic() {
        std::error_code ec; fs::create_directories(fs::u8path(SoundsDir() + "/music"), ec); int n = 0;
        for (const std::string& f : PickFiles("Music (WAV, MP3, M4A, WMA, FLAC)\0*.wav;*.mp3;*.m4a;*.aac;*.wma;*.flac\0", "Import music into the soundtrack")) {
            fs::path src = fs::u8path(f); std::string name = src.filename().u8string();
            fs::copy_file(src, fs::u8path(SoundsDir() + "/music/" + name), fs::copy_options::overwrite_existing, ec);
            if (!ec) { n++; soundCache.erase("music/" + name); }
        }
        if (n) Toast(std::to_string(n) + " piece(s) of music added to the soundtrack");
    }

void App::PreviewMusic(const std::string& file) {   // listen in the editor (one at a time; again: stop)
        StopSounds(TAG_MUSICPREVIEW);
        if (musicPreviewing == file || file.empty()) { musicPreviewing.clear(); return; }
        SoundUse u; u.file = file; u.pitchVar = 0; if (PlaySoundIn(SND_MUSIC, u, 1, nullptr, TAG_MUSICPREVIEW, false)) musicPreviewing = file;
    }

bool App::MusicEdit(const char* id, SoundUse& s) {   // picks a piece of the soundtrack (and its volume)
        bool ch = false; ImGui::PushID(id); float bw = ImGui::GetFrameHeight();
        ImGui::SetNextItemWidth(std::max(60.f, ImGui::GetContentRegionAvail().x - bw - ImGui::GetStyle().ItemSpacing.x));
        std::string shown = s.file.empty() ? "(no music)" : s.file.rfind("music/", 0) == 0 ? MusicTitle(s.file) : s.file + "  (a sound)";
        if (ImGui::BeginCombo("##music", shown.c_str())) {
            if (ImGui::Selectable("(no music)", s.file.empty())) { s.file.clear(); ch = true; }
            ImGui::SeparatorText("Soundtrack");
            std::vector<std::string> ost = MusicFiles();
            for (const std::string& f : ost) if (ImGui::Selectable(MusicTitle(f).c_str(), s.file == f)) { s.file = f; s.pitchVar = 0; ch = true; }
            if (ost.empty()) ImGui::TextDisabled("  (empty: import some music)");
            if (ImGui::Selectable("Import music...")) ImportMusic();
            if (ImGui::BeginMenu("Other sounds (not the soundtrack)")) { for (const std::string& f : SoundFiles()) if (ImGui::MenuItem(f.c_str(), nullptr, s.file == f)) { s.file = f; s.pitchVar = 0; ch = true; } ImGui::EndMenu(); }
            ImGui::EndCombo();
        }
        { std::string f; if (AcceptAsset(AssetType::Sound, f)) { s.file = f; ch = true; } }
        ImGui::SameLine(); ImGui::BeginDisabled(s.empty());
        bool playing = !s.empty() && musicPreviewing == s.file;
        if (ImGui::Button(playing ? "##stop" : "##play", ImVec2(bw, bw))) PreviewMusic(s.file);
        { ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float r = bw * 0.22f; ImDrawList* dl = ImGui::GetWindowDrawList(); ImU32 col = ImGui::GetColorU32(ImGuiCol_Text);
          if (playing) dl->AddRectFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col); else dl->AddTriangleFilled(ImVec2(c.x - r * 0.8f, c.y - r), ImVec2(c.x - r * 0.8f, c.y + r), ImVec2(c.x + r, c.y), col); }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip(playing ? "Stop" : "Listen");
        if (!s.empty()) { float lw = ImGui::CalcTextSize("Loop...").x + ImGui::GetStyle().FramePadding.x * 2;
            ImGui::SetNextItemWidth(std::max(60.f, ImGui::GetContentRegionAvail().x - lw - ImGui::GetStyle().ItemSpacing.x)); if (ImGui::SliderFloat("##mvol", &s.volume, 0, 2, "volume %.2f")) ch = true;
            ImGui::SameLine(); if (ImGui::Button("Loop...")) OpenAudioEditor(s.file);
            if (ImGui::IsItemHovered()) { const mc::MusicLoop* L = musicLoops.find(s.file); ImGui::SetTooltip(L && L->on ? "Loop points set (the Audio editor)" : "Set its loop points in the Audio editor (an intro, then a loop)"); } }
        ImGui::PopID(); return ch;
    }

void App::SoundtrackTab() {
        float ui = settings.uiScale; ImGui::Spacing();
        if (ImGui::Button("Import music...")) ImportMusic();
        ImGui::SameLine(); ImGui::TextDisabled("The game's soundtrack: its own list, apart from the sound effects.");
        Hint("Music for rooms (the Rooms window), screens (main menu, credits ...), bosses and event cards (\"play the music\") is picked from here. It goes into the project's sounds/music folder.");
        ImGui::SeparatorText("Samus appears");
        { bool ch = false;
          Prop("A new game / a loaded file"); ch |= MusicEdit("##spawnmus", playerSounds.spawnMusic);
          Prop("The room's music waits for it"); ch |= ImGui::Checkbox("##spawnwait", &playerSounds.spawnWaits);
          Hint("Plays once when a new game starts or a saved file is loaded (like Samus' appearance fanfare). With \"waits\" on, the music of the room you start in comes after it.");
          if (ch) SavePlayerSounds(); }
        ImGui::SeparatorText("All music");
        std::vector<std::string> ost = MusicFiles();
        if (ImGui::BeginTable("ost", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 28 * ui); ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch, 2);
            ImGui::TableSetupColumn("Length", ImGuiTableColumnFlags_WidthFixed, 70 * ui); ImGui::TableSetupColumn("Plays in", ImGuiTableColumnFlags_WidthStretch, 2);
            ImGui::TableSetupColumn("Loop", ImGuiTableColumnFlags_WidthStretch, 1.4f);
            ImGui::TableHeadersRow();
            for (const std::string& f : ost) {
                ImGui::PushID(f.c_str()); ImGui::TableNextRow(); ImGui::TableNextColumn();
                bool playing = musicPreviewing == f;
                if (ImGui::Button(playing ? "##s" : "##p", ImVec2(22 * ui, 22 * ui))) PreviewMusic(f);
                { ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float r = 5 * ui; ImDrawList* dl = ImGui::GetWindowDrawList(); ImU32 col = ImGui::GetColorU32(ImGuiCol_Text);
                  if (playing) dl->AddRectFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col); else dl->AddTriangleFilled(ImVec2(c.x - r * 0.8f, c.y - r), ImVec2(c.x - r * 0.8f, c.y + r), ImVec2(c.x + r, c.y), col); }
                ImGui::TableNextColumn(); ImGui::TextUnformatted(MusicTitle(f).c_str());
                ImGui::TableNextColumn(); if (soundCache.count(f)) { float sec = SoundSeconds(f); ImGui::TextDisabled("%d:%02d", (int)sec / 60, (int)sec % 60); } else ImGui::TextDisabled("-");   // (known once it has played: reading it takes a moment)
                ImGui::TableNextColumn();
                { std::string used; auto add = [&](const std::string& w) { if (!used.empty()) used += ", "; used += w; };
                  for (const RoomDef& r : rooms.list.rooms) if (r.musicMode == 1 && r.music.file == f) add(r.label());
                  for (const auto& sc : screens.screens) if (sc.musicMode == 1 && sc.music.file == f) add(sc.name);
                  ImGui::TextDisabled("%s", used.empty() ? "-" : used.c_str()); if (!used.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", used.c_str()); }
                ImGui::TableNextColumn();
                { const mc::MusicLoop* L = musicLoops.find(f); if (ImGui::SmallButton("Loop points...")) OpenAudioEditor(f);
                  if (L && L->on) { ImGui::SameLine(); if (L->bpm > 0) ImGui::TextDisabled("%.0f bpm, from %.1f s", L->bpm, L->loopStart); else ImGui::TextDisabled("from %.1f s", L->loopStart); } }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (ost.empty()) ImGui::TextDisabled("No music yet: import some (MP3, WAV, M4A, WMA, FLAC).");
        std::vector<std::string> old; for (const std::string& f : SoundFiles()) if (soundCache.count(f) && SoundSeconds(f) > 45) old.push_back(f);
        if (!old.empty()) {
            ImGui::SeparatorText("Long sounds in the sound effects (music?)");
            for (const std::string& f : old) {
                ImGui::PushID(f.c_str()); ImGui::TextUnformatted(f.c_str()); ImGui::SameLine();
                if (ImGui::SmallButton("Copy into the soundtrack")) { std::error_code ec; fs::create_directories(fs::u8path(SoundsDir() + "/music"), ec); fs::copy_file(fs::u8path(SoundsDir() + "/" + f), fs::u8path(SoundsDir() + "/music/" + f), fs::copy_options::overwrite_existing, ec); if (!ec) Toast(f + " is in the soundtrack now"); }
                ImGui::PopID();
            }
            Hint("Things that already use them keep working; pick the soundtrack copy for new music.");
        }
    }

bool App::AePlaying() {   // (the voice can be gone: finished, or let go)
        if (!aeVoice) return false;
        for (const Voice& v : voices) if (v.v == aeVoice && v.tag == TAG_AUDIOED) return true;
        aeVoice = nullptr; return false;
    }

float App::AePos() {   // seconds: where it is playing now
        if (!AePlaying() || !aeWav) return -1;
        XAUDIO2_VOICE_STATE st; aeVoice->GetState(&st); uint64_t f = aeFrom + st.SamplesPlayed;
        if (aeLoopPlay) { const mc::MusicLoop* L = musicLoops.find(aeFile); if (L) { mc::LoopFrames lf = mc::loopFrames(*L, aeWav->samples.size() / std::max(1, aeWav->channels), aeWav->rate);
            if (lf.ok && f >= lf.end) f = lf.start + (f - lf.end) % std::max<uint32_t>(1, lf.end - lf.start); } }
        return (float)f / aeWav->rate;
    }

void App::AePlay(float from) {   // as in the game (the intro, then the loop round and round) - or, loop points off, straight through
        AeStop(); if (!aeWav) return;
        const mc::MusicLoop* L = musicLoops.find(aeFile); aeLoopPlay = L && L->on;
        SoundUse u; u.file = aeFile; u.pitchVar = 0; aeFrom = (UINT32)std::max(0.f, from * aeWav->rate);
        if (aeLoopPlay) { mc::LoopFrames lf = mc::loopFrames(*L, aeWav->samples.size() / std::max(1, aeWav->channels), aeWav->rate); if (lf.ok && aeFrom >= lf.end) aeFrom = lf.start;
            musicFrom = aeFrom; aeVoice = PlaySoundIn(SND_MUSIC, u, 1, nullptr, TAG_AUDIOED, true); musicFrom = 0; }
        else { u.trimStart = from; aeVoice = PlaySoundIn(SND_MUSIC, u, 1, nullptr, TAG_AUDIOED, false); }
    }

void App::AeLoadTrack() {
        aeWav = LoadSound(aeFile); aePkMin.clear(); aePkMax.clear(); aeJumpKnown = false;
        if (!aeWav || aeWav->samples.empty()) { aeWav = nullptr; return; }
        int ch = std::max(1, aeWav->channels); size_t frames = aeWav->samples.size() / ch, nb = (frames + AE_BLOCK - 1) / AE_BLOCK;
        aePkMin.assign(nb, 0.f); aePkMax.assign(nb, 0.f);
        for (size_t b = 0; b < nb; b++) { float lo = 1e9f, hi = -1e9f;
            for (size_t f = b * AE_BLOCK; f < std::min(frames, (b + 1) * AE_BLOCK); f++) { float v = 0; for (int c = 0; c < ch; c++) v += aeWav->samples[f * ch + c]; v /= ch; lo = std::min(lo, v); hi = std::max(hi, v); }
            aePkMin[b] = lo; aePkMax[b] = hi; }
        aeV0 = 0; aeVLen = aeWav->seconds(); aeCursor = 0;
    }

void App::AudioEditor() {
        if (!audioEdOpen) { if (aeVoice) AeStop(); return; }
        float ui = settings.uiScale; ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowSize(ImVec2(1150 * ui, 560 * ui), ImGuiCond_FirstUseEver);
        if (focusAudioEd) { ImGui::SetNextWindowFocus(); focusAudioEd = false; }
        if (!ImGui::Begin("Audio editor", &audioEdOpen)) { ImGui::End(); return; }
        // the track
        std::vector<std::string> ost = MusicFiles();
        if (aeFile.empty() && !ost.empty()) aeFile = ost[0];
        Prop("Music"); ImGui::SetNextItemWidth(360 * ui);
        if (ImGui::BeginCombo("##aetrack", aeFile.empty() ? "(pick a piece of music)" : MusicTitle(aeFile).c_str())) {
            for (const std::string& f : ost) { const mc::MusicLoop* L = musicLoops.find(f); std::string lab = MusicTitle(f) + (L && L->on ? "   (loop points)" : "");
                if (ImGui::Selectable(lab.c_str(), f == aeFile)) { AeStop(); aeFile = f; aeWav = nullptr; } }
            if (ost.empty()) ImGui::TextDisabled("  (no music yet: import some in Assets > Soundtrack)");
            ImGui::EndCombo();
        }
        if (!aeFile.empty() && (!aeWav || aeWav != LoadSound(aeFile))) AeLoadTrack();
        if (!aeWav) { ImGui::TextDisabled(aeFile.empty() ? "No music in the soundtrack yet." : "This file could not be read."); ImGui::End(); return; }
        const float dur = aeWav->seconds(); const int ch = std::max(1, aeWav->channels);
        mc::MusicLoop L; bool had = false; if (const mc::MusicLoop* f = musicLoops.find(aeFile)) { L = *f; had = true; }
        const mc::MusicLoop L0 = L; bool commit = false;   // commit: a change done (not mid-drag) - play it again from where it is
        // ---- playing
        bool playing = AePlaying(); float pos = AePos();
        ImGui::SameLine(); if (ImGui::Button(playing ? "Stop" : "Play", ImVec2(70 * ui, 0))) { if (playing) AeStop(); else AePlay(aeCursor); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("From the cursor (click the waveform to move it). Space: play / stop.\nWith loop points on, it plays as in the game: on to the loop's end, then back to its start, round and round.");
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive() && ImGui::IsKeyPressed(ImGuiKey_Space, false)) { if (playing) AeStop(); else AePlay(aeCursor); }
        ImGui::SameLine(); ImGui::BeginDisabled(!L.on);
        if (ImGui::Button("Listen to the seam")) { float e = L.loopEnd > 0 ? std::min(L.loopEnd, dur) : dur; AePlay(std::max(L.loopStart, e - 4.f)); }
        ImGui::EndDisabled(); if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("The last 4 seconds of the loop, and the jump back to its start");
        ImGui::SameLine(); ImGui::TextDisabled("%s / %s", AeTime(playing ? pos : aeCursor).c_str(), AeTime(dur).c_str());
        ImGui::SameLine(); if (ImGui::Checkbox("Loop points on", &L.on)) commit = true;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: the whole track plays round and round, as it is");
        // ---- the tempo (the grid)
        ImGui::SeparatorText("Tempo (the grid the loop points snap to)");
        if (aeBpmBusy && aeBpmFut.valid() && aeBpmFut.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            mc::BpmGuess g = aeBpmFut.get(); aeBpmBusy = false;
            if (aeBpmFor == aeFile) {
                if (g.bpm > 0) { L.bpm = std::round(g.bpm * 100) / 100; L.firstBar = g.firstBar; commit = true;
                    Toast("About " + std::to_string((int)std::lround(g.bpm)) + " bpm" + (g.confidence < 0.35f ? " (not sure: check it with the grid, or tap it)" : "")); }
                else Toast("No steady beat found: type the bpm, or tap it");
            }
        }
        Prop("Beats a minute"); ImGui::SetNextItemWidth(110 * ui);
        if (ImGui::DragFloat("##bpm", &L.bpm, 0.05f, 0, 400, L.bpm > 0 ? "%.2f bpm" : "(none)")) { L.bpm = std::clamp(L.bpm, 0.f, 400.f); }
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        ImGui::SameLine(); ImGui::BeginDisabled(aeBpmBusy);
        if (ImGui::Button(aeBpmBusy ? "Listening..." : "Find the bpm")) {
            std::shared_ptr<WavData> w = aeWav; int bpb = L.beatsPerBar; aeBpmFor = aeFile; aeBpmBusy = true;
            aeBpmFut = std::async(std::launch::async, [w, bpb]() { std::vector<float> m = mc::monoOf(w->samples, w->channels); return mc::detectBpm(m.data(), m.size(), w->rate, bpb); });
        }
        ImGui::EndDisabled(); if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Listens for the beats: finds the tempo and where bar 1 starts.\nFast music sometimes comes out at half speed (or the other way): then x2 or /2.");
        ImGui::SameLine(); ImGui::BeginDisabled(L.bpm <= 0);
        if (ImGui::Button("x2")) { L.bpm *= 2; commit = true; } ImGui::SameLine(); if (ImGui::Button("/2")) { L.bpm /= 2; commit = true; }
        ImGui::EndDisabled();
        ImGui::SameLine(); if (ImGui::Button("Tap")) {   // tap along: the bpm from the taps (a pause of 2 s starts over)
            double now = ImGui::GetTime(); if (!aeTaps.empty() && now - aeTaps.back() > 2) aeTaps.clear(); aeTaps.push_back(now); if (aeTaps.size() > 9) aeTaps.erase(aeTaps.begin());
            if (aeTaps.size() >= 3) { L.bpm = (float)std::round(60.0 * (aeTaps.size() - 1) / (aeTaps.back() - aeTaps.front()) * 10) / 10; commit = true; }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Click along with the beat while it plays (3 taps or more)");
        ImGui::SameLine(); ImGui::TextDisabled("  beats a bar"); ImGui::SameLine(); ImGui::SetNextItemWidth(70 * ui);
        if (ImGui::InputInt("##bpb", &L.beatsPerBar)) { L.beatsPerBar = std::clamp(L.beatsPerBar, 1, 16); commit = true; }
        Prop("Bar 1 starts at"); ImGui::SetNextItemWidth(110 * ui);
        if (ImGui::DragFloat("##fb", &L.firstBar, 0.001f, 0, dur, "%.3f s")) L.firstBar = std::clamp(L.firstBar, 0.f, dur);
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        ImGui::SameLine(); ImGui::BeginDisabled(L.bpm <= 0);
        if (ImGui::Button("< a beat")) { L.firstBar -= L.beat(); if (L.firstBar < 0) L.firstBar += L.bar(); commit = true; }
        ImGui::SameLine(); if (ImGui::Button("a beat >")) { L.firstBar += L.beat(); if (L.firstBar >= L.bar() + 1e-3f) L.firstBar -= L.bar(); commit = true; }
        ImGui::EndDisabled(); if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Bar 1 one beat earlier / later (when the grid's strong lines sit on the wrong beat)");
        ImGui::SameLine(); ImGui::TextDisabled("  snap"); ImGui::SameLine();
        ImGui::RadioButton("off", &aeSnap, 0); ImGui::SameLine(); ImGui::RadioButton("beats", &aeSnap, 1); ImGui::SameLine(); ImGui::RadioButton("bars", &aeSnap, 2);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Dragged loop points land on the grid (hold Alt: free)");
        // ---- the loop
        ImGui::SeparatorText("The loop");
        float endEff = L.loopEnd > 0 ? std::min(L.loopEnd, dur) : dur;
        Prop("Loop start"); ImGui::SetNextItemWidth(130 * ui);
        if (ImGui::DragFloat("##ls", &L.loopStart, 0.001f, 0, dur, "%.3f s")) L.loopStart = std::clamp(L.loopStart, 0.f, std::max(0.f, endEff - 0.05f));
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        ImGui::SameLine(); if (ImGui::Button("At the cursor##s")) { L.loopStart = std::min(mc::snapTime(aeCursor, L, aeSnap), std::max(0.f, endEff - 0.05f)); commit = true; }
        ImGui::SameLine(); ImGui::TextDisabled("   end"); ImGui::SameLine(); ImGui::SetNextItemWidth(130 * ui);
        float e = endEff; if (ImGui::DragFloat("##le", &e, 0.001f, 0, dur, "%.3f s")) { e = std::clamp(e, L.loopStart + 0.05f, dur); L.loopEnd = e >= dur - 1e-4f ? 0.f : e; }
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        ImGui::SameLine(); if (ImGui::Button("At the cursor##e")) { float t = std::max(mc::snapTime(aeCursor, L, aeSnap), L.loopStart + 0.05f); L.loopEnd = t >= dur - 1e-4f ? 0.f : t; commit = true; }
        ImGui::SameLine(); if (ImGui::Button("The track's end")) { L.loopEnd = 0; commit = true; }
        Prop("Seam (crossfade)"); ImGui::SetNextItemWidth(200 * ui);
        if (ImGui::SliderFloat("##seam", &L.seam, 0, 0.5f, L.seam <= 0 ? "a hard jump" : "%.3f s")) L.seam = std::clamp(L.seam, 0.f, 0.5f);
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("At the jump back, the end of the loop fades into what plays just before its start:\nthe jump lands where the sound already is (no click, no tail cut off). Shorter: tighter; longer: smoother.");
        ImGui::SameLine(); if (ImGui::Button("Auto")) { L.seam = std::round(mc::autoSeam(aeWav->samples, ch, aeWav->rate, L) * 1000) / 1000; commit = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Listens to both sides of the seam: short where it already flows on, longer where it changes or a tail rings on");
        if (!aeJumpKnown || !(aeJumpFor == L) ) { if (aeDrag == 0) { aeJump = mc::seamJump(aeWav->samples, ch, aeWav->rate, L); aeJumpFor = L; aeJumpKnown = true; } }
        ImGui::SameLine();
        if (L.on && aeJump > 1 && L.seam < 0.004f) ImGui::TextColored(ImVec4(1, 0.55f, 0.3f, 1), "  this jump will probably click: give it a seam (or Auto)");
        else if (L.on && aeJump > 1) ImGui::TextDisabled("  the seam hides a jump there");
        else if (L.on) ImGui::TextDisabled("  the jump is smooth");
        {   // what it comes to
            float loopLen = endEff - L.loopStart; char b[256];
            if (L.bpm > 0) snprintf(b, sizeof b, "Intro: %.2f bars (%.2f s)   Loop: %.2f bars (%.2f s)", L.loopStart / L.bar(), L.loopStart, loopLen / L.bar(), loopLen);
            else snprintf(b, sizeof b, "Intro: %.2f s   Loop: %.2f s", L.loopStart, loopLen);
            ImGui::TextUnformatted(b);
            if (endEff < dur - 0.01f) { ImGui::SameLine(); ImGui::TextDisabled("   after the loop: %.2f s that never plays", dur - endEff); }
            if (L.bpm > 0) { float bars = loopLen / L.bar(); if (std::fabs(bars - std::round(bars)) > 0.02f) { ImGui::SameLine(); ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "   (not whole bars: the beat may stumble at the jump)"); } }
        }
        // ---- the waveform
        ImGui::Spacing();
        ImVec2 p0 = ImGui::GetCursorScreenPos(); ImVec2 sz(std::max(200.f, ImGui::GetContentRegionAvail().x), std::max(140.f * ui, ImGui::GetContentRegionAvail().y - 40 * ui));
        ImGui::InvisibleButton("##wave", sz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
        bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
        if (aeVLen <= 0 || aeVLen > dur) aeVLen = dur;
        auto tx = [&](float t) { return p0.x + (t - aeV0) / aeVLen * sz.x; };
        auto xt = [&](float x) { return aeV0 + (x - p0.x) / sz.x * aeVLen; };
        if (hov && io.MouseWheel != 0) {
            if (io.KeyShift) aeV0 -= io.MouseWheel * aeVLen * 0.1f;
            else { float tm = xt(io.MousePos.x), old = aeVLen; aeVLen = std::clamp(aeVLen * (io.MouseWheel > 0 ? 0.8f : 1.25f), std::min(dur, 0.05f), dur); aeV0 = tm - (tm - aeV0) * (aeVLen / old); }
        }
        if (act && (ImGui::IsMouseDown(1) || ImGui::IsMouseDown(2))) aeV0 -= io.MouseDelta.x / sz.x * aeVLen;
        float grip = 6 * ui; const float rulerH = 16 * ui;
        if (hov && ImGui::IsMouseClicked(0)) {   // grab a marker, else move the cursor (playing: it jumps there)
            float mx = io.MousePos.x; aeDrag = 0;
            if (L.bpm > 0 && io.MousePos.y < p0.y + rulerH && std::fabs(mx - tx(L.firstBar)) < grip) aeDrag = 3;
            else if (L.on && std::fabs(mx - tx(endEff)) < grip) aeDrag = 2;
            else if (L.on && std::fabs(mx - tx(L.loopStart)) < grip) aeDrag = 1;
            if (!aeDrag) { aeCursor = std::clamp(xt(mx), 0.f, dur); aeDrag = 4; if (playing) AePlay(aeCursor); }
        }
        if (aeDrag && ImGui::IsMouseDown(0)) {
            float t = std::clamp(xt(io.MousePos.x), 0.f, dur), ts = io.KeyAlt ? t : mc::snapTime(t, L, aeSnap);
            if (aeDrag == 1) L.loopStart = std::clamp(ts, 0.f, std::max(0.f, endEff - 0.05f));
            if (aeDrag == 2) { float v = std::clamp(ts, L.loopStart + 0.05f, dur); L.loopEnd = v >= dur - 1e-4f ? 0.f : v; }
            if (aeDrag == 3) L.firstBar = t;
            if (aeDrag == 4) aeCursor = t;
        }
        if (aeDrag && !ImGui::IsMouseDown(0)) { if (aeDrag != 4) commit = true; aeDrag = 0; }
        if (playing && pos >= 0 && aeDrag == 0 && !act && (pos < aeV0 || pos > aeV0 + aeVLen)) aeV0 = pos - aeVLen * 0.1f;   // follows what plays
        aeV0 = std::clamp(aeV0, 0.f, std::max(0.f, dur - aeVLen));
        endEff = L.loopEnd > 0 ? std::min(L.loopEnd, dur) : dur;
        ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 p1(p0.x + sz.x, p0.y + sz.y);
        dl->PushClipRect(p0, p1, true);
        dl->AddRectFilled(p0, p1, IM_COL32(14, 16, 20, 255));
        float wy0 = p0.y + rulerH, wy1 = p1.y, mid = (wy0 + wy1) * 0.5f, amp = (wy1 - wy0) * 0.47f;
        if (L.on) {   // the intro, the loop, after it
            dl->AddRectFilled(ImVec2(tx(L.loopStart), wy0), ImVec2(tx(endEff), wy1), IM_COL32(40, 90, 70, 70));
            if (endEff < dur) dl->AddRectFilled(ImVec2(tx(endEff), wy0), p1, IM_COL32(0, 0, 0, 120));
            if (L.seam > 0) { bool pre = L.loopStart >= L.seam; float a = pre ? endEff - L.seam : L.loopStart, b = pre ? endEff : L.loopStart + L.seam;   // (where the crossfade is)
                dl->AddRectFilled(ImVec2(tx(a), wy0), ImVec2(tx(b), wy1), IM_COL32(220, 140, 60, 60)); }
        }
        // the grid: beats, bars (numbered)
        if (L.bpm > 0 && L.beat() > 1e-3f) {
            float pxBeat = sz.x * L.beat() / aeVLen, pxBar = pxBeat * L.beatsPerBar; int step = 1; while (pxBar * step < 30 * ui) step *= 2;
            long b0 = (long)std::floor((aeV0 - L.firstBar) / L.beat()) - 1, b1 = (long)std::ceil((aeV0 + aeVLen - L.firstBar) / L.beat()) + 1;
            for (long k = b0; k <= b1; k++) {
                float t = L.firstBar + k * L.beat(); if (t < 0 || t > dur) continue; float x = tx(t);
                long bar = (long)std::floor((double)k / L.beatsPerBar); bool isBar = k % L.beatsPerBar == 0;
                if (isBar && bar % step == 0) { dl->AddLine(ImVec2(x, wy0), ImVec2(x, wy1), IM_COL32(120, 130, 150, 90)); char nb[16]; snprintf(nb, sizeof nb, "%ld", bar + 1); dl->AddText(ImVec2(x + 2, p0.y + 1), IM_COL32(170, 180, 200, 255), nb); }
                else if (!isBar && pxBeat >= 6) dl->AddLine(ImVec2(x, wy0), ImVec2(x, wy1), IM_COL32(90, 100, 120, 40));
            }
            float fx = tx(L.firstBar); dl->AddTriangleFilled(ImVec2(fx - 5 * ui, p0.y), ImVec2(fx + 5 * ui, p0.y), ImVec2(fx, p0.y + rulerH * 0.8f), IM_COL32(240, 200, 60, 255));
        } else {
            const float steps[] = { 0.1f, 0.25f, 0.5f, 1, 2, 5, 10, 15, 30, 60, 120 }; float st = 120; for (float s : steps) if (sz.x * s / aeVLen >= 70 * ui) { st = s; break; }
            for (float t = std::ceil(aeV0 / st) * st; t <= aeV0 + aeVLen; t += st) { float x = tx(t); dl->AddLine(ImVec2(x, wy0), ImVec2(x, wy1), IM_COL32(120, 130, 150, 60)); dl->AddText(ImVec2(x + 2, p0.y + 1), IM_COL32(170, 180, 200, 255), AeTime(t).c_str()); }
        }
        {   // the waveform: min / max per pixel (from the peaks, or the samples themselves when zoomed far in)
            double fps = (double)aeVLen * aeWav->rate / sz.x; size_t frames = aeWav->samples.size() / ch;
            ImU32 wc = IM_COL32(110, 190, 230, 255);
            for (int px = 0; px < (int)sz.x; px++) {
                double f0 = (aeV0 * aeWav->rate) + px * fps, f1 = f0 + std::max(1.0, fps); if (f0 >= frames) break;
                float lo = 1e9f, hi = -1e9f;
                if (fps < AE_BLOCK) { for (size_t f = (size_t)f0; f < std::min<size_t>(frames, (size_t)f1 + 1); f++) { float v = 0; for (int c = 0; c < ch; c++) v += aeWav->samples[f * ch + c]; v /= ch; lo = std::min(lo, v); hi = std::max(hi, v); } }
                else for (size_t b = (size_t)(f0 / AE_BLOCK); b < std::min(aePkMin.size(), (size_t)(f1 / AE_BLOCK) + 1); b++) { lo = std::min(lo, aePkMin[b]); hi = std::max(hi, aePkMax[b]); }
                if (hi < lo) continue;
                dl->AddLine(ImVec2(p0.x + px + 0.5f, mid - std::clamp(hi, -1.f, 1.f) * amp), ImVec2(p0.x + px + 0.5f, mid - std::clamp(lo, -1.f, 1.f) * amp + 1), wc);
            }
        }
        if (L.on) {   // the loop's markers
            float xs = tx(L.loopStart), xe = tx(endEff);
            dl->AddLine(ImVec2(xs, wy0), ImVec2(xs, wy1), IM_COL32(90, 230, 140, 255), 2 * ui); dl->AddText(ImVec2(xs + 3, wy0 + 2), IM_COL32(90, 230, 140, 255), "loop start");
            dl->AddLine(ImVec2(xe, wy0), ImVec2(xe, wy1), IM_COL32(240, 120, 80, 255), 2 * ui); dl->AddText(ImVec2(xe - ImGui::CalcTextSize("jumps back").x - 3, wy0 + 2), IM_COL32(240, 120, 80, 255), "jumps back");
        }
        { float xc = tx(aeCursor); for (float y = wy0; y < wy1; y += 8 * ui) dl->AddLine(ImVec2(xc, y), ImVec2(xc, std::min(wy1, y + 4 * ui)), IM_COL32(255, 255, 255, 140)); }
        if (playing && pos >= 0) { float xp = tx(pos); dl->AddLine(ImVec2(xp, p0.y), ImVec2(xp, wy1), IM_COL32(255, 255, 255, 255), 1.5f * ui); }
        dl->PopClipRect();
        if (hov && !aeDrag) {
            float mx = io.MousePos.x;
            if ((L.on && (std::fabs(mx - tx(endEff)) < grip || std::fabs(mx - tx(L.loopStart)) < grip)) || (L.bpm > 0 && io.MousePos.y < p0.y + rulerH && std::fabs(mx - tx(L.firstBar)) < grip)) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            float t = xt(mx); if (L.bpm > 0) { double bt = (t - L.firstBar) / L.beat(); long k = (long)std::floor(bt); ImGui::SetTooltip("%s   bar %ld, beat %ld", AeTime(t).c_str(), (long)std::floor((double)k / L.beatsPerBar) + 1, ((k % L.beatsPerBar) + L.beatsPerBar) % L.beatsPerBar + 1); }
            else ImGui::SetTooltip("%s", AeTime(t).c_str());
        }
        ImGui::TextDisabled("Wheel: zoom   Shift + wheel or right-drag: scroll   Click: the cursor   Drag the green / orange lines: the loop   The yellow mark: bar 1");
        // ---- keep it
        if (L != L0) {
            if (!had && L == mc::MusicLoop{}) {} else { musicLoops.byFile[aeFile] = L; aeSave = true; }
        }
        if (commit && AePlaying()) aeRestart = true;   // (what plays keeps up with the change: again from where it is)
        if (aeRestart && !ImGui::IsMouseDown(0)) { aeRestart = false; if (AePlaying()) AePlay(std::max(0.f, AePos())); }
        if (aeSave && !ImGui::IsMouseDown(0) && !ImGui::IsAnyItemActive()) { aeSave = false; if (!projectDir.empty()) mc::saveMusicLoops(projectDir + "/music_loops.txt", musicLoops); }
        ImGui::End();
    }

Surface* App::SurfaceUnder() {   // in water: the water; else the block under her feet (the middle, then the corners: on an edge, the one she stands on)
        if (!world) return nullptr;
        auto tagAt = [&](double x, double y, double z) -> Surface* {
            BlockId b = world->get(ifloor(x), ifloor(y), ifloor(z)); if (b == AIR) return nullptr;
            const BlockDef& d = reg.get(b); return d.surface.empty() ? nullptr : surfaces.find(d.surface);
        };
        V3 f = player.feet;
        { BlockId b = world->get(ifloor(f.x), ifloor(f.y + 0.1), ifloor(f.z)); if (b != AIR && reg.get(b).liquid) if (Surface* s = tagAt(f.x, f.y + 0.1, f.z)) return s; }
        if (Surface* s = tagAt(f.x, f.y - 0.05, f.z)) return s;
        double h = std::max(0.1, (player.ball ? game.player.ballSize : game.player.width) * 0.45);
        for (auto o : { V3{ h, 0, h }, V3{ -h, 0, h }, V3{ h, 0, -h }, V3{ -h, 0, -h } }) if (Surface* s = tagAt(f.x + o.x, f.y - 0.05, f.z + o.z)) return s;
        return nullptr;
    }

void App::SoundsTab() {
        float ui = settings.uiScale; bool ch = false;
        ImGui::Spacing();
        if (ImGui::Button("Import sounds...")) ImportSounds();
        ImGui::SameLine(); ImGui::TextDisabled(audioOk ? "WAV files go into the project's sounds folder." : "WAV files go into the project's sounds folder. (No sound device found: they cannot play here.)");
        ImGui::Separator();
        if (ImGui::BeginTable("ps", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch, 1.2f); ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableNextColumn();
            ImGui::SeparatorText("Steps"); ch |= SoundSetEdit("step", playerSounds.step);
            Prop("A step every"); ch |= ImGui::SliderFloat("##se", &playerSounds.stepEvery, 0.4f, 5, "%.1f blocks walked");
            ImGui::SeparatorText("Jump"); ch |= SoundSetEdit("jump", playerSounds.jump);
            ImGui::SeparatorText("Landing"); ch |= SoundSetEdit("land", playerSounds.land);
            ImGui::SeparatorText("Rolling up into the Morph Ball"); ch |= SoundSetEdit("morph", playerSounds.morph);
            ImGui::SeparatorText("Standing back up"); ch |= SoundSetEdit("unmorph", playerSounds.unmorph);
            if (playerSounds.unmorph.empty()) Hint("None: the rolling-up sound plays, a bit quieter.");
            if (scrollToRoll) { ImGui::SetScrollHereY(0.1f); scrollToRoll = false; }
            ImGui::SeparatorText("Morph ball rolling (a loop)"); ch |= SoundSetEdit("roll", playerSounds.roll);
            Prop("Higher when fast"); ch |= ImGui::SliderFloat("##rp", &playerSounds.rollPitch, 0, 1, playerSounds.rollPitch <= 0 ? "no" : "%.2f");
            ImGui::SeparatorText("Morph ball landing"); ch |= SoundSetEdit("ball_land", playerSounds.ballLand);
            ImGui::SeparatorText("Boost Ball charging"); ch |= SoundSetEdit("boost_charge", playerSounds.boostCharge);
            ImGui::SeparatorText("Boost Ball boost"); ch |= SoundSetEdit("boost", playerSounds.boostGo);
            ImGui::SeparatorText("Bomb laid"); ch |= SoundSetEdit("bomb", playerSounds.bomb);
            ImGui::SeparatorText("Bomb goes off"); ch |= SoundSetEdit("boom", playerSounds.boom);
            ImGui::SeparatorText("A block breaks"); ch |= SoundSetEdit("crumble", playerSounds.crumble);
            {   // the game's own sounds: the helmet, the menus, pickups, alerts
                const char* group = "";
                for (const GameSoundSlot& g : gameSoundSlots()) {
                    if (std::strcmp(group, g.group) != 0) {
                        group = g.group; ImGui::Spacing();
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.85f, 1, 1)); ImGui::SeparatorText(group); ImGui::PopStyleColor();
                    }
                    ImGui::TextDisabled("%s", g.label); ch |= SoundSetEdit(g.key, playerSounds.*g.set);
                    if (g.set == &PlayerSounds::scanLoop) { Prop("Higher as it fills"); ch |= ImGui::SliderFloat("##scp", &playerSounds.scanPitch, 0, 2, playerSounds.scanPitch <= 0 ? "no" : "%.2f"); }
                    if (g.set == &PlayerSounds::lowHealth) {
                        Prop("Below"); ch |= ImGui::DragFloat("##lha", &playerSounds.lowHealthAt, 0.5f, 0, 1000, "%.0f energy");
                        Prop("Gets quieter over"); ch |= ImGui::SliderFloat("##lhf", &playerSounds.lowHealthFade, 0, 30, playerSounds.lowHealthFade <= 0.01f ? "never" : "%.1f s");
                        Prop("... down to"); ch |= ImGui::SliderFloat("##lhq", &playerSounds.lowHealthQuiet, 0, 1, playerSounds.lowHealthQuiet <= 0 ? "silent" : "%.2f");
                        Hint("A loop: full volume when your energy gets low (and again each time you get hurt), then quieter and quieter.");
                    }
                    if (g.set == &PlayerSounds::visor) Hint("A visor's own sound (below) plays instead, if it has one.");
                    if (g.set == &PlayerSounds::shotWater) { Prop("Under water: muffled to"); ch |= ImGui::SliderFloat("##mhz", &playerSounds.muffleHz, 200, 20000, playerSounds.muffleHz >= 19000 ? "not muffled" : "%.0f Hz", ImGuiSliderFlags_Logarithmic); Hint("With your head under water every sound but menus and music is muffled (lower: more)."); }
                    if (g.set == &PlayerSounds::loopXRay) { Prop("Visor loops, volume"); ch |= ImGui::SliderFloat("##vlv", &playerSounds.visorLoopVolume, 0, 2, "%.2f"); Hint("Each plays on and on while you are in that visor (quieter in the pause menu), fading in when you switch."); }
                }
                Hint("Menus: picking and using buttons in the pause menu are the game's interface sounds (Screens > Sound & timing). Each sound here can have several: a random one plays.");
            }
            Prop("Plays from"); ch |= ImGui::DragFloat("##ll", &playerSounds.landQuiet, 0.1f, 0, 40, "falling %.1f blocks/s");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Always the same volume; only drops slower than this are silent (stepping off a small ledge).");
            Hint("Each can have as many sounds as you like: a random one plays each time, never the same twice in a row (great for steps). Rolled up, the steps and jumps go quiet: the rolling loop plays instead, louder (and higher) the faster you roll, and silent in the air. Landing gets louder the faster you fall: silent below the first speed, full volume at the second. The numbers under each sound: volume, pitch, random pitch; then the cut (start into the sound, how long).");
            ImGui::TableNextColumn();
            ImGui::SeparatorText("All sounds in the project");
            for (const std::string& f : SoundFiles()) {
                ImGui::PushID(f.c_str()); SoundUse t; t.file = f; t.pitchVar = 0;
                if (ImGui::ArrowButton("##p", ImGuiDir_Right)) PlaySound(t);
                ImGui::SameLine(); ImGui::Text("%s", f.c_str()); ImGui::SameLine(); ImGui::TextDisabled("%.2f s", SoundSeconds(f));
                ImGui::PopID();
            }
            if (SoundFiles().empty()) ImGui::TextDisabled("None yet.");
            Hint("Weapon sounds go on each beam's timeline (Weapons > Timeline).");
            ImGui::EndTable();
        }
        if (ch) SavePlayerSounds();
    }

void App::UpdateVisorLoop(double dt) {   // the visor you are in: its loop, all the time (quieter while paused); a new visor: a new loop, faded in
        int want = playMode && !play.dead() ? visor : -1;
        SoundSet PlayerSounds::* loops[] = { &PlayerSounds::loopCombat, &PlayerSounds::loopScan, &PlayerSounds::loopThermal, &PlayerSounds::loopXRay };
        if (want < 0 || want > 3 || (playerSounds.*loops[want]).empty()) { StopVisorLoop(); return; }
        if (want != visorLoopOf) {
            StopVisorLoop(); const SoundUse* u = (playerSounds.*loops[want]).pick(soundSeed); if (!u) return;
            visorUse = *u; visorVoice = PlaySoundIn(SND_MENUS, visorUse, 0.02f, nullptr, TAG_VISORLOOP, true); if (!visorVoice) return;
            visorLoopOf = want; visorLoopVol = 0;
        }
        float target = paused ? 0.35f : 1.f;
        visorLoopVol += (target - visorLoopVol) * (float)std::min(1.0, dt * 4);
        if (visorVoice) { visorVoice->SetVolume(visorUse.volume * std::max(0.f, playerSounds.visorLoopVolume) * visorLoopVol * CatVolume(SND_MENUS)); visorVoice->SetFrequencyRatio(std::clamp(visorUse.pitch, 0.1f, 4.f)); }
    }

void App::UpdateGameSounds(double dt) {   // the scanning loop (rising as it fills), the low-energy alarm
        UpdateVisorLoop(dt);
        bool scanning = playMode && !paused && visor == 1 && scanProgress > 0 && scanTargetId;
        if (!scanning) StopScanLoop();
        else {
            if (!scanVoice) { const SoundUse* u = playerSounds.scanLoop.pick(soundSeed); if (u) { scanUse = *u; scanVoice = PlaySoundIn(SND_MENUS, scanUse, 1, nullptr, TAG_SCAN, true); } }
            if (scanVoice) scanVoice->SetFrequencyRatio(std::clamp(scanUse.pitch * (1 + playerSounds.scanPitch * std::clamp(scanProgress, 0.f, 1.f)), 0.1f, 4.f));
        }
        // the low-energy alarm: a loop, loud when it starts (and again each time you get hurt), then quieter and quieter
        bool low = playMode && !play.dead() && play.health > 0 && play.health < playerSounds.lowHealthAt && !playerSounds.lowHealth.empty();
        if (!low) StopLowAlarm();
        else {
            if (!lowVoice) { const SoundUse* u = playerSounds.lowHealth.pick(soundSeed); if (u) { lowUse = *u; lowVoice = PlaySoundIn(SND_MENUS, lowUse, 0.02f, nullptr, TAG_LOWALARM, true); lowHealthT = 0; } }
            if (play.health < lowLastHealth - 0.01f) lowHealthT = 0;   // hurt again: loud again
            if (!paused) lowHealthT += (float)dt;
            if (lowVoice) lowVoice->SetVolume(lowUse.volume * playerSounds.lowHealthVolume(lowHealthT) * (paused ? 0.35f : 1.f) * CatVolume(SND_MENUS));
        }
        lowLastHealth = play.health;
    }

void App::SurfacesTab() {
        float ui = settings.uiScale; bool ch = false;
        ImGui::Spacing();
        ImGui::TextWrapped("Each block can be made of a surface (the block's settings: Surface). Walking, jumping, landing and rolling on it plays its sounds - on top of Samus's own (Sounds tab), or instead of them.");
        ImGui::Separator();
        surfEd = std::clamp(surfEd, 0, std::max(0, (int)surfaces.list.size() - 1));
        ImGui::BeginChild("surflist", ImVec2(220 * ui, 0), ImGuiChildFlags_Borders);
        for (int i = 0; i < (int)surfaces.list.size(); i++) {
            const Surface& x = surfaces.list[i]; int nb = 0; for (int b = 1; b < (int)reg.count(); b++) if (reg.has((BlockId)b) && reg.get((BlockId)b).surface == x.name) nb++;
            bool any = !x.step.empty() || !x.jump.empty() || !x.land.empty() || !x.roll.empty();
            std::string l = x.name + "   (" + std::to_string(nb) + " block" + (nb == 1 ? "" : "s") + ")" + (any ? "" : "  - silent");
            ImGui::PushID(i); if (ImGui::Selectable(l.c_str(), i == surfEd)) surfEd = i; ImGui::PopID();
        }
        ImGui::Separator();
        if (ImGui::Button("+ New")) { Surface x; int n = 1; do x.name = "Surface " + std::to_string(n++); while (surfaces.find(x.name)); surfaces.list.push_back(x); surfEd = (int)surfaces.list.size() - 1; ch = true; }
        if (surfaces.list.empty()) { ImGui::SameLine(); if (ImGui::Button("The starters")) { surfaces = defaultSurfaces(); ch = true; } }
        ImGui::EndChild();
        if (!surfaces.list.empty()) {
            ImGui::SameLine(); ImGui::BeginChild("surfprops", ImVec2(0, 0), ImGuiChildFlags_Borders);
            Surface& x = surfaces.list[surfEd];
            static char nameBuf[64]; static int nameFor = -1; if (nameFor != surfEd) { std::snprintf(nameBuf, sizeof nameBuf, "%s", x.name.c_str()); nameFor = surfEd; }
            Prop("Name"); ImGui::InputText("##sn", nameBuf, sizeof nameBuf);
            if (ImGui::IsItemDeactivatedAfterEdit() && nameBuf[0] && x.name != nameBuf && !surfaces.find(nameBuf)) {   // renamed: its blocks follow
                std::string old = x.name, nn = nameBuf; x.name = nn;
                ChangeBlocks([&] { for (int b = 1; b < (int)reg.count(); b++) if (reg.has((BlockId)b) && reg.get((BlockId)b).surface == old) { BlockDef d = reg.get((BlockId)b); d.surface = nn; reg.put((BlockId)b, d); } });
                library.saveBlocks(reg); ch = true;
            }
            Prop("Volume"); ch |= ImGui::SliderFloat("##sv", &x.volume, 0, 2, "%.2f");
            Prop("Instead of Samus's own"); ch |= ImGui::Checkbox("##sr", &x.replace);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: only this surface's sounds play here (water, snow: the metal boots would sound wrong).\nOff: they play on top of Samus's own steps, jumps, landings and rolling.");
            ImGui::SeparatorText("Steps"); ch |= SoundSetEdit("sf_step", x.step);
            ImGui::SeparatorText("Jumping off it"); ch |= SoundSetEdit("sf_jump", x.jump);
            ImGui::SeparatorText("Landing on it (louder from higher)"); ch |= SoundSetEdit("sf_land", x.land);
            ImGui::SeparatorText("Morph Ball rolling on it (a loop)"); ch |= SoundSetEdit("sf_roll", x.roll);
            ImGui::SeparatorText("Blocks made of it");
            { int shown = 0; for (int b = 1; b < (int)reg.count(); b++) if (reg.has((BlockId)b) && reg.get((BlockId)b).surface == x.name) { ImGui::BulletText("%s", reg.get((BlockId)b).name.c_str()); shown++; }
              if (!shown) Hint("None yet: pick this surface in a block's settings (Blocks: edit a block > Surface)."); }
            ImGui::Spacing();
            if (ImGui::Button("Delete this surface")) {
                std::string old = x.name; surfaces.list.erase(surfaces.list.begin() + surfEd); surfEd = std::max(0, surfEd - 1);
                ChangeBlocks([&] { for (int b = 1; b < (int)reg.count(); b++) if (reg.has((BlockId)b) && reg.get((BlockId)b).surface == old) { BlockDef d = reg.get((BlockId)b); d.surface.clear(); reg.put((BlockId)b, d); } });
                library.saveBlocks(reg); ch = true;
            }
            ImGui::EndChild();
        }
        if (ch) SaveSurfaces();
    }

void App::UpdateRoll(double dt, bool replaced) {   // replaced: the surface's own rolling plays instead
        float speed = (float)std::sqrt(player.vel.x * player.vel.x + player.vel.z * player.vel.z), want = 0, pitch = 1;
        if (playMode && !paused && player.ball && player.onGround && !replaced) playerSounds.rollMix(speed, game.player.ballSpeed, want, pitch);
        if (want > 0) rollTests++;
        rollVol += (want - rollVol) * (float)std::min(1.0, dt * 12);   // fades in and out quickly, no clicks
        if (rollVol < 0.01f && want <= 0) { StopRoll(); return; }
        if (!rollVoice) {
            const SoundUse* u = playerSounds.roll.pick(soundSeed); if (!u) return;
            rollUse = *u; rollVoice = PlaySoundIn(SND_MOVEMENT, rollUse, 1, nullptr, TAG_ROLL, true); if (!rollVoice) return;
        }
        rollVoice->SetVolume(rollUse.volume * rollVol * CatVolume(SND_MOVEMENT));
        rollVoice->SetFrequencyRatio(std::clamp(rollUse.pitch * pitch, 0.1f, 4.f));
    }

void App::UpdatePlayerSounds(double dt, bool landed, float fallSpeed, bool jumped) {
        Surface* sf = playMode ? SurfaceUnder() : nullptr;
        UpdateRoll(dt, sf && sf->replace && !sf->roll.empty());
        {   // rolling on a surface: its own loop too (or instead), like the ball's
            float speed = (float)std::sqrt(player.vel.x * player.vel.x + player.vel.z * player.vel.z), want = 0, pitch = 1;
            if (sf && !sf->roll.empty() && playMode && !paused && player.ball && player.onGround) playerSounds.rollMix(speed, game.player.ballSpeed, want, pitch);
            if (want <= 0 || !sf || sf->name != surfRollOf) StopSurfRoll();
            if (want > 0 && sf && !surfRollVoice) { if (const SoundUse* u = sf->roll.pick(soundSeed)) { surfRollUse = *u; surfRollVoice = PlaySoundIn(SND_MOVEMENT, surfRollUse, 0.02f, nullptr, TAG_SURFROLL, true); surfRollOf = sf->name; } }
            if (surfRollVoice) { surfRollVoice->SetVolume(surfRollUse.volume * want * sf->volume * CatVolume(SND_MOVEMENT)); surfRollVoice->SetFrequencyRatio(std::clamp(surfRollUse.pitch * pitch, 0.1f, 4.f)); }
        }
        UpdateGameSounds(dt);
        if (!playMode || paused) return;   // (paused: no steps - the game stands still behind a pop-up or the menu)
        auto both = [&](SoundSet& own, SoundSet Surface::* layer, float v) {   // the character's own, and the surface's on top (or instead)
            bool has = sf && !(sf->*layer).empty();
            if (!has || !sf->replace) PlaySoundIn(SND_MOVEMENT, own, v);
            if (has) PlaySoundIn(SND_MOVEMENT, sf->*layer, v * std::max(0.f, sf->volume));
        };
        if (player.ball) {   // rolled up: no steps, no jumps; its own landing (bomb jumps land here too)
            stepDist = 0;
            if (landed) { float v = playerSounds.landVolume(fallSpeed); if (v > 0) both(playerSounds.ballLand, &Surface::land, v); }
            return;
        }
        if (player.onGround) {
            stepDist += (float)(std::sqrt(player.vel.x * player.vel.x + player.vel.z * player.vel.z) * dt);
            if (stepDist >= std::max(0.2f, playerSounds.stepEvery)) { stepDist = 0; both(playerSounds.step, &Surface::step, 1); }
        }
        if (jumped) both(playerSounds.jump, &Surface::jump, 1);
        if (landed) { float v = playerSounds.landVolume(fallSpeed); if (v > 0) both(playerSounds.land, &Surface::land, v); stepDist = 0; }
    }

bool App::LockPoint(uint32_t id, V3& c, double* radius) const {   // where to look / shoot at: an enemy's middle (while alive), or a scannable object's
        auto it = enemyRt.find(id);
        if (it != enemyRt.end()) {
            const EnemyType* t = enemies.find(it->second.type); if (!t || !it->second.alive()) return false;
            Box3 b = enemyBox(it->second, *t); c = (b.lo + b.hi) * 0.5; if (radius) { V3 e = (b.hi - b.lo) * 0.5; *radius = std::max(0.3, length(e) * 0.7); } return true;
        }
        for (const ScanSeen& sc : scanCands) if (sc.id == id) { c = sc.c; if (radius) *radius = sc.radius; return true; }
        return false;
    }

uint32_t App::PickLock() {   // the enemy nearest the crosshair that can be locked onto (in range, in the cone, in sight)
        const LockOnSettings& L = weapons.lock; std::vector<LockCand> cs; V3 eye = player.eye();
        for (auto& kv : enemyRt) {
            if (!kv.second.alive()) continue; const EnemyType* t = enemies.find(kv.second.type); if (!t || !t->lockable) continue;
            V3 c; double rad = 0.5; if (!LockPoint(kv.first, c, &rad)) continue;
            double dist = length(c - eye); if (dist > L.range || dist < 0.3) continue;
            double ang = angleTo(eye, player.yaw, player.pitch, c); if (ang > L.cone + 10) continue;
            if (!canSee(*world, eye, c, L.range + 1) && !canSee(*world, eye, c + V3{ 0, rad * 0.6, 0 }, L.range + 1)) continue;
            cs.push_back({ kv.first, c, dist, ang });
        }
        int i = pickLockTarget(cs, L); return i >= 0 ? cs[i].id : 0;
    }

bool App::UpdateLockOn(double dt) {   // returns: locked onto something this frame
        const LockOnSettings& L = weapons.lock;
        bool can = playMode && L.on && !paused && !mapOpen && !scanOpen && !play.dead() && !player.ball;
        bool btn = can && ((Playing() && ActDown(Act::LockOn)) || holdLock), want = btn;
        int mode = settings.lockMode == 0 ? L.mode : settings.lockMode - 1;   // (Options > Controls can say hold / toggle for this player)
        if (mode == 1) { if (btn && !lockBtnPrev) lockToggled = !lockToggled; want = lockToggled; }
        lockBtnPrev = btn;
        if (!can) lockToggled = false, want = false;
        lockHint = can && visor != 1 && !lockId ? PickLock() : 0;
        lockHeld = want;
        if (!want || (visor == 1 && !L.scanLock)) { if (lockId && visor != 1) GameSnd(&PlayerSounds::lockOff, SND_WEAPONS); lockId = 0; lockLost = 0; return false; }
        if (lockId) {   // still there, in range, in sight?
            V3 c; double rad = 0.5;
            if (!LockPoint(lockId, c, &rad) || length(c - player.eye()) > L.range * 1.3) lockId = 0;
            else if (!canSee(*world, player.eye(), c, L.range * 1.3 + 1) && !canSee(*world, player.eye(), c + V3{ 0, rad * 0.6, 0 }, L.range * 1.3 + 1)) { lockLost += (float)dt; if (lockLost > L.keepTime) lockId = 0; }
            else lockLost = 0;
            if (visor == 1 && scanTargetId && lockId != scanTargetId) lockId = 0;   // (the Scan Visor: what is being scanned)
        }
        if (!lockId) {
            uint32_t pick = visor == 1 ? scanTargetId : PickLock();
            if (pick) { lockId = pick; lockLost = 0; lockAge = 0; if (visor != 1) GameSnd(&PlayerSounds::lockOn, SND_WEAPONS); }
            if (!lockId && mode == 1 && visor != 1) lockToggled = false;   // (a press with nothing to lock onto does not stay on)
        }
        lockAge += (float)dt;
        return lockId != 0;
    }

void App::DrawLockMarkers(ImDrawList* dl) {   // what a press would lock onto, and the reticle on the target
        if (!playMode || paused || mapOpen || hideHud || !weapons.lock.on) return;
        const LockOnSettings& L = weapons.lock; float ui = settings.uiScale, t = (float)uiClock;
        auto col = [&](uint32_t c, float a) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); };
        if (lockId && visor != 1) {
            V3 c; double rad = 0.5; ImVec2 p; if (!LockPoint(lockId, c, &rad) || !Project(c, p)) return;
            if (DrawLockReticle(dl, p, (float)rh, false)) return;   // a reticle of your own (Crosshairs)
            float in = std::clamp(lockAge / 0.18f, 0.f, 1.f);                 // it closes in when it locks
            float R = (34.f + (1 - in) * 40.f) * ui; ImU32 k = col(L.lockedColor, 0.95f * in + 0.05f);
            for (int i = 0; i < 3; i++) {   // three arrowheads pointing in, turning slowly
                float a = t * 1.6f + i * 2.0944f; ImVec2 dir(std::cos(a), std::sin(a)), pr(-dir.y, dir.x);
                ImVec2 tip(p.x + dir.x * R * 0.62f, p.y + dir.y * R * 0.62f), b1(p.x + dir.x * R + pr.x * 9 * ui, p.y + dir.y * R + pr.y * 9 * ui), b2(p.x + dir.x * R - pr.x * 9 * ui, p.y + dir.y * R - pr.y * 9 * ui);
                dl->AddTriangleFilled(tip, b1, b2, k);
            }
            dl->AddCircle(p, R * 1.12f, col(L.lockedColor, 0.45f * in), 48, 1.5f * ui);
            dl->AddCircleFilled(p, 3.f * ui, k);
            if (lockLost > 0) dl->AddCircle(p, R * 1.3f, col(L.lockedColor, 0.5f * (1 - lockLost / std::max(0.05f, L.keepTime))), 48, 1.f * ui);   // out of sight: fading
            return;
        }
        if (lockHint && visor != 1) {   // the one a press would pick: four small corners
            V3 c; double rad = 0.5; ImVec2 p; if (!LockPoint(lockHint, c, &rad) || !Project(c, p)) return;
            if (DrawLockReticle(dl, p, (float)rh, true)) return;
            float R = 20.f * ui, s = 7.f * ui; ImU32 k = col(L.color, 0.85f);
            for (int i = 0; i < 4; i++) {
                float sx = (i & 1) ? 1.f : -1.f, sy = (i & 2) ? 1.f : -1.f; ImVec2 q(p.x + sx * R, p.y + sy * R);
                dl->AddLine(q, ImVec2(q.x - sx * s, q.y), k, 2.f * ui); dl->AddLine(q, ImVec2(q.x, q.y - sy * s), k, 2.f * ui);
            }
        }
    }

V3 App::AimDir() {   // where shots go: through the cursor (free aim) or the middle of the screen (locked on: at the target)
        V3 fw = player.forward();
        if (lockId && weapons.lock.beamAim) { V3 c; if (LockPoint(lockId, c)) { V3 d = c - player.eye(); if (length(d) > 0.3) return Norm(d); } }
        if (!FreeAiming()) return fw;
        V3 r = Norm(cross({ 0, 1, 0 }, fw)), u = cross(fw, r), d = freeAim.dir(settings.fov, (float)rw / std::max(1, rh));
        return Norm(r * d.x + u * d.y + fw * d.z);
    }

void App::UpdateAimCannon(double dt) {   // the cannon turns toward the cursor, smoothly
        float ty = 0, tp = 0;
        if (FreeAiming()) {
            V3 d = freeAim.dir(hud.fov, (float)rw / std::max(1, rh)); float k = std::clamp(weapons.cannonFollow, 0.f, 2.f);
            ty = (float)(std::atan2(d.x, d.z) * 180 / 3.14159265358979) * k; tp = (float)(std::atan2(d.y, d.z) * 180 / 3.14159265358979) * k;
        }
        float a = 1 - (float)std::exp(-dt * 14); aimYaw += (ty - aimYaw) * a; aimPitch += (tp - aimPitch) * a;
    }

void App::StopVoice(IXAudio2SourceVoice* v) { for (Voice& x : voices) if (x.v == v) { x.v->Stop(); x.v->DestroyVoice(); x.v = nullptr; } voices.erase(std::remove_if(voices.begin(), voices.end(), [](const Voice& q) { return !q.v; }), voices.end()); }

void App::PlayMusic(const SoundUse& m, float fade) {
        if (m.empty()) return;
        if (musicV && m.file == musicUse.file) { musicUse = m; musicWaiting = false; return; }   // already playing: it goes on
        if (!SoundReady(m.file)) { StopMusic(fade); musicPending = m; musicPendingFade = fade; musicWaiting = true; return; }   // (StopMusic first: it forgets what waits)   // (still being read in the background: it starts once it is in - no hitch)
        musicWaiting = false;
        StopMusic(fade);
        musicUse = m; musicFadeS = std::max(0.f, fade); musicLevel = musicFadeS > 0.01f ? 0.f : 1.f;
        musicV = PlaySoundIn(SND_MUSIC, m, 1, nullptr, TAG_MUSIC, true);
        if (musicV) musicV->SetVolume(musicLevel * m.volume * CatVolume(SND_MUSIC));
    }

void App::StopMusic(float fade) {
        musicWaiting = false;
        if (!musicV) return;
        musicOut.push_back({ musicV, musicLevel, std::max(0.01f, fade), musicUse.volume }); musicV = nullptr; musicUse = SoundUse{};
    }

void App::UpdateMusic(double dt) {
        if (musicWaiting && SoundReady(musicPending.file)) { SoundUse m = musicPending; musicWaiting = false; PlayMusic(m, musicPendingFade); }   // (read now: it starts)
        float base = CatVolume(SND_MUSIC);
        {   // the item pop-up: the music goes quiet while it shows (the fanfare plays)
            float want = CurScreen() && CurScreen()->role == ScreenRole::ItemGet ? std::clamp(items.musicDuck, 0.f, 1.f) : 1.f;
            musicDuckNow += (want - musicDuckNow) * (float)std::min(1.0, dt * (want < musicDuckNow ? 10.0 : 2.5));
        }
        if (musicV) { musicLevel = std::min(1.f, musicLevel + (float)dt / std::max(0.01f, musicFadeS)); musicV->SetVolume(musicLevel * musicUse.volume * base * musicDuckNow); }
        for (MusicOut& o : musicOut) {
            o.level -= (float)dt / o.fade;
            if (o.level <= 0) { StopVoice(o.v); o.v = nullptr; } else o.v->SetVolume(o.level * o.vol * base);
        }
        musicOut.erase(std::remove_if(musicOut.begin(), musicOut.end(), [](const MusicOut& o) { return !o.v; }), musicOut.end());
    }

void App::PlayUi(int k) {
        // k: 0 picking, 1 using, 2 going back, 3 a text appearing, 4 a letter typing in - the screen's own, else the game's
        auto pick = [&](const UiSounds& u) -> const SoundUse& { return k == 0 ? u.hover : k == 1 ? u.click : k == 2 ? u.back : k == 3 ? u.text : u.letter; };
        if (k < 0 || k > 4) return;
        const mc::Screen* sc = CurScreen(); const SoundUse& own = sc ? pick(sc->sounds) : pick(screens.sounds);
        const SoundUse& s = !own.empty() ? own : pick(screens.sounds);
        if (s.empty() || uiClock - uiSoundAt[k] < (k == 4 ? 0.03 : 0.05)) return;
        uiSoundAt[k] = uiClock; PlaySoundIn(SND_MENUS, s);
    }

float App::AnimLen(const Beam& b, int kind) {   // the cannon's animation for this timeline, at its speed (charging never holds up a shot)
        return kind == Beam::Charging ? 0.f : ClipLenOf(b.model, beamClip(b, kind)) / std::max(0.05f, b.timelines[kind].animSpeed);
    }

float App::TimelineLen(const Beam& b, int kind) {
        const Timeline& t = b.timelines[kind]; std::vector<float> lens; for (const SoundClip& c : t.sounds) lens.push_back(SoundSeconds(c.sound.file));
        return t.length(ClipLenOf(b.model, beamClip(b, kind)), lens);
    }

void App::StartTimeline(int beam, int kind) {   // the cannon's animation, then sounds and the shot as they come up
        if (beam < 0 || beam >= (int)weapons.beams.size()) return;
        const Beam& b = weapons.beams[beam];
        PlayCannonClip(beamClip(b, kind)); cannonSpeed = std::max(0.05f, b.timelines[kind].animSpeed);
        if (!playMode) {   // the editor's preview: the sound slots too (in Play mode they play when the shot really leaves)
            Beam& bb = weapons.beams[beam];
            if (kind == Beam::Fire) PlaySoundIn(SND_WEAPONS, bb.fireSound); else if (kind == Beam::Charged) PlaySoundIn(SND_WEAPONS, bb.chargedShotSound);
            else if (kind == Beam::Charging) { if (const SoundUse* u = bb.chargeUp.pick(soundSeed)) PlaySoundIn(SND_WEAPONS, *u, 1, nullptr, TAG_CHARGE); }
        }
        ActiveTl a; a.beam = beam; a.kind = kind; a.until = TimelineLen(b, kind); if (kind == Beam::Charging && playMode) a.until = 600;   // playing: charging runs until it is full or you let go (its sounds are cut then)
        a.play.start(b.timelines[kind]); activeTl.push_back(a);
        if (kind == Beam::Charging) activeTl.back().play.shotDone = true;   // charging shoots nothing
    }

void App::UpdateTimelines(double dt, bool shoot) {
        std::vector<int> now; bool shot;
        for (ActiveTl& a : activeTl) {
            if (a.beam >= (int)weapons.beams.size()) { a.play.t = -1; continue; }
            a.play.step(dt, now, shot, a.until);
            const Beam& b = weapons.beams[a.beam];
            for (int i : now) PlaySoundIn(SND_WEAPONS, b.timelines[a.kind].sounds[i].sound, 1, nullptr, a.kind == Beam::Charging ? TAG_CHARGE : 0);
            if (shot) {
                if (shoot && playMode) LaunchShot(b, a.beam, a.kind == Beam::MissileShot ? CurrentMissile() : nullptr, a.kind == Beam::Charged);
                else if (!playMode) previewFired += a.kind == Beam::MissileShot ? 2.5f : a.kind == Beam::Charged ? 2.2f : 1.f;   // the editor's preview: only the kick
            }
        }
        activeTl.erase(std::remove_if(activeTl.begin(), activeTl.end(), [](const ActiveTl& a) { return !a.play.running(); }), activeTl.end());
    }

void App::StopChargeTimeline() { activeTl.erase(std::remove_if(activeTl.begin(), activeTl.end(), [](const ActiveTl& a) { return a.kind == Beam::Charging; }), activeTl.end()); StopSounds(TAG_CHARGE); StopCharged(); }

void App::StartCharged(const Beam& b) {
        StopSounds(TAG_CHARGE); activeTl.erase(std::remove_if(activeTl.begin(), activeTl.end(), [](const ActiveTl& a) { return a.kind == Beam::Charging; }), activeTl.end());
        PlaySoundIn(SND_WEAPONS, const_cast<Beam&>(b).chargeDone);
        if (const SoundUse* u = const_cast<Beam&>(b).chargedLoop.pick(soundSeed)) PlaySoundIn(SND_WEAPONS, *u, 1, nullptr, TAG_CHARGED, true);
        PlayCannonClip(b.chargedClip, true); chargedOn = true;
    }

void App::TimelineEditor(Beam& b, ImVec2 size, bool& ch) {
        float ui = settings.uiScale;
        ImGui::SetNextItemWidth(150 * ui);
        if (ImGui::BeginCombo("##tlk", timelineName(tlKind))) { for (int k = 0; k < Beam::TIMELINES; k++) if (ImGui::Selectable(timelineName(k), tlKind == k)) { tlKind = k; tlSel = -1; } ImGui::EndCombo(); }
        Timeline& t = b.timelines[tlKind];
        ImGui::SameLine(); if (ImGui::Button("Play")) { StartTimeline(weapSel, tlKind); }
        ImGui::SameLine(); if (ImGui::Button("+ Sound")) ImGui::OpenPopup("addsnd");
        if (ImGui::BeginPopup("addsnd")) {
            for (const std::string& f : SoundFiles()) if (ImGui::MenuItem(f.c_str())) { SoundClip c; c.sound.file = f; c.at = 0; t.sounds.push_back(c); tlSel = (int)t.sounds.size() - 1; ch = true; }
            ImGui::Separator(); if (ImGui::MenuItem("Import sounds...")) ImportSounds();
            ImGui::EndPopup();
        }
        ImGui::SameLine(); ImGui::SetNextItemWidth(120 * ui); ImGui::SliderFloat("##zoom", &tlZoom, 60, 900, "zoom %.0f");
        // the canvas
        const std::string& clip = beamClip(b, tlKind);
        float clipLen = tlKind == Beam::Charging ? 0.f : ClipLenOf(b.model, clip);
        float rowH = ImGui::GetFrameHeight() + 4 * ui, head = 22 * ui, labelW = 120 * ui;
        int rows = 2 + (int)t.sounds.size();
        float h = std::min(size.y - ImGui::GetFrameHeightWithSpacing() * 2.6f, head + rows * rowH + 6);
        ImVec2 o = ImGui::GetCursorScreenPos(), sz(size.x, std::max(head + rowH * 2, h));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(o, ImVec2(o.x + sz.x, o.y + sz.y), IM_COL32(24, 26, 32, 255));
        ImGui::InvisibleButton("tl", sz); bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive(); ImGuiIO& io = ImGui::GetIO();
        if (hov && io.MouseWheel != 0 && io.KeyCtrl) tlZoom = std::clamp(tlZoom * (io.MouseWheel > 0 ? 1.15f : 0.87f), 60.f, 900.f);
        float x0 = o.x + labelW; auto X = [&](float sec) { return x0 + sec * tlZoom; }; auto S = [&](float px) { return (px - x0) / tlZoom; };
        dl->PushClipRect(o, ImVec2(o.x + sz.x, o.y + sz.y), true);
        for (float s = 0; X(s) < o.x + sz.x; s += 0.1f) {   // the ruler
            bool big = std::fabs(s - std::round(s * 2) / 2) < 1e-3; float x = X(s);
            dl->AddLine(ImVec2(x, o.y + head - (big ? 9 : 4)), ImVec2(x, o.y + sz.y), big ? IM_COL32(255, 255, 255, 40) : IM_COL32(255, 255, 255, 16));
            if (big) { char lb[16]; snprintf(lb, sizeof lb, "%.1f s", s); dl->AddText(ImVec2(x + 3, o.y + 2), IM_COL32(200, 200, 210, 200), lb); }
        }
        auto rowY = [&](int r) { return o.y + head + r * rowH; };
        auto label = [&](int r, const char* text) { dl->AddText(ImVec2(o.x + 6, rowY(r) + (rowH - ImGui::GetTextLineHeight()) * 0.5f), IM_COL32(220, 220, 230, 230), text); };
        // row 0: the animation (drag its end: speed)
        label(0, "Animation");
        float animEnd = clipLen / std::max(0.05f, t.animSpeed);
        if (clipLen > 0) {
            ImU32 c = IM_COL32(110, 150, 230, 220); dl->AddRectFilled(ImVec2(X(0), rowY(0) + 3), ImVec2(X(animEnd), rowY(0) + rowH - 3), c, 3);
            char lb[96]; snprintf(lb, sizeof lb, "%s  x%.2f", clip.c_str(), t.animSpeed); dl->AddText(ImVec2(X(0) + 5, rowY(0) + 5), IM_COL32(255, 255, 255, 240), lb);
            dl->AddRectFilled(ImVec2(X(animEnd) - 4, rowY(0) + 3), ImVec2(X(animEnd), rowY(0) + rowH - 3), IM_COL32(255, 255, 255, 200), 2);
        } else dl->AddText(ImVec2(X(0) + 5, rowY(0) + 5), IM_COL32(160, 160, 170, 200), tlKind == Beam::Charging ? "(charging plays no animation)" : "(the model has no such animation)");
        // row 1: the shot leaves
        label(1, tlKind == Beam::Charging ? "" : "Shot leaves");
        if (tlKind != Beam::Charging) { float x = X(t.shotAt), y = rowY(1) + rowH * 0.5f; dl->AddQuadFilled(ImVec2(x, y - 7), ImVec2(x + 7, y), ImVec2(x, y + 7), ImVec2(x - 7, y), IM_COL32(255, 200, 80, 255)); }
        // the sounds
        for (int i = 0; i < (int)t.sounds.size(); i++) {
            const SoundClip& c = t.sounds[i]; float full = SoundSeconds(c.sound.file), len = (c.sound.length > 0 ? c.sound.length : std::max(0.f, full - c.sound.trimStart)) / std::max(0.05f, c.sound.pitch);
            int r = 2 + i; label(r, c.sound.file.c_str());
            bool sel = tlSel == i; ImU32 col = sel ? IM_COL32(120, 220, 140, 240) : IM_COL32(80, 170, 110, 220);
            dl->AddRectFilled(ImVec2(X(c.at), rowY(r) + 3), ImVec2(X(c.at + std::max(0.02f, len)), rowY(r) + rowH - 3), col, 3);
            if (auto w = LoadSound(c.sound.file)) {   // its waveform, roughly
                float a = X(c.at), bb = X(c.at + len); int n = std::max(2, (int)(bb - a) / 2); float mid = rowY(r) + rowH * 0.5f, amp = rowH * 0.38f;
                for (int k = 0; k < n; k++) {
                    double secIn = c.sound.trimStart + (double)k / n * len * c.sound.pitch; size_t idx = (size_t)(secIn * w->rate) * w->channels;
                    float v = 0; for (size_t q = idx; q < std::min(w->samples.size(), idx + 64 * w->channels); q++) v = std::max(v, std::fabs(w->samples[q]));
                    float x = a + (bb - a) * k / n; dl->AddLine(ImVec2(x, mid - v * amp), ImVec2(x, mid + v * amp), IM_COL32(20, 50, 30, 200));
                }
            }
            dl->AddRectFilled(ImVec2(X(c.at), rowY(r) + 3), ImVec2(X(c.at) + 4, rowY(r) + rowH - 3), IM_COL32(255, 255, 255, 170), 2);
            dl->AddRectFilled(ImVec2(X(c.at + len) - 4, rowY(r) + 3), ImVec2(X(c.at + len), rowY(r) + rowH - 3), IM_COL32(255, 255, 255, 170), 2);
        }
        // the playhead
        for (const ActiveTl& a : activeTl) if (a.beam == weapSel && a.kind == tlKind && a.play.running()) { float x = X((float)a.play.t); dl->AddLine(ImVec2(x, o.y), ImVec2(x, o.y + sz.y), IM_COL32(255, 80, 80, 255), 2); }
        // pressing: what is under the mouse
        if (ImGui::IsItemActivated()) {
            tlDrag = 0; tlDragMouse = io.MousePos; float mx = io.MousePos.x, my = io.MousePos.y;
            int r = (int)std::floor((my - o.y - head) / rowH);
            if (r == 0 && clipLen > 0 && std::fabs(mx - X(animEnd)) < 8) { tlDrag = 1; tlDragFrom[0] = animEnd; }
            else if (r == 1 && tlKind != Beam::Charging && std::fabs(mx - X(t.shotAt)) < 9) { tlDrag = 2; tlDragFrom[0] = t.shotAt; }
            else if (r >= 2 && r - 2 < (int)t.sounds.size()) {
                SoundClip& c = t.sounds[r - 2]; float full = SoundSeconds(c.sound.file), len = (c.sound.length > 0 ? c.sound.length : std::max(0.f, full - c.sound.trimStart)) / std::max(0.05f, c.sound.pitch);
                tlSel = r - 2; tlDragFrom[0] = c.at; tlDragFrom[1] = c.sound.trimStart; tlDragFrom[2] = len * c.sound.pitch;
                if (std::fabs(mx - X(c.at)) < 6) tlDrag = 4; else if (std::fabs(mx - X(c.at + len)) < 6) tlDrag = 5; else if (mx > X(c.at) && mx < X(c.at + len)) tlDrag = 3; else tlSel = -1;
            } else tlSel = -1;
        }
        if (act && tlDrag) {
            float d = (io.MousePos.x - tlDragMouse.x) / tlZoom; auto snap = [&](float v) { return io.KeyShift ? std::round(v * 20) / 20 : v; };
            if (tlDrag == 1 && clipLen > 0) { float e = std::max(0.05f, snap(tlDragFrom[0] + d)); t.animSpeed = std::clamp(clipLen / e, 0.05f, 20.f); }
            if (tlDrag == 2) t.shotAt = std::max(0.f, snap(tlDragFrom[0] + d));
            if (tlSel >= 0 && tlSel < (int)t.sounds.size()) {
                SoundClip& c = t.sounds[tlSel]; float full = SoundSeconds(c.sound.file), p = std::max(0.05f, c.sound.pitch);
                if (tlDrag == 3) c.at = std::max(0.f, snap(tlDragFrom[0] + d));
                if (tlDrag == 4) { float dd = std::clamp(d, -tlDragFrom[1] / p, tlDragFrom[2] / p - 0.02f); c.at = std::max(0.f, tlDragFrom[0] + dd); c.sound.trimStart = tlDragFrom[1] + dd * p; c.sound.length = std::max(0.02f, tlDragFrom[2] - dd * p); }
                if (tlDrag == 5) { c.sound.length = std::clamp(snap(tlDragFrom[2] + d * p), 0.02f, std::max(0.02f, full - c.sound.trimStart)); }
            }
        }
        if (ImGui::IsItemDeactivated() && tlDrag) { tlDrag = 0; ch = true; }
        if (hov) {
            float mx = io.MousePos.x; int r = (int)std::floor((io.MousePos.y - o.y - head) / rowH);
            if ((r == 0 && clipLen > 0 && std::fabs(mx - X(animEnd)) < 8)) ImGui::SetTooltip("Drag: the animation's speed (x%.2f)", t.animSpeed);
            else if (r == 1 && tlKind != Beam::Charging && std::fabs(mx - X(t.shotAt)) < 9) ImGui::SetTooltip("Drag: when the shot leaves (%.2f s)", t.shotAt);
        }
        dl->PopClipRect();
        // the picked sound
        if (tlSel >= 0 && tlSel < (int)t.sounds.size()) {
            SoundClip& c = t.sounds[tlSel];
            Prop("Starts at"); ch |= ImGui::DragFloat("##at", &c.at, 0.005f, 0, 60, "%.3f s");
            ch |= SoundEdit("tlsnd", c.sound, true);
            if (ImGui::SmallButton("Remove this sound") || (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Delete))) { t.sounds.erase(t.sounds.begin() + tlSel); tlSel = -1; ch = true; }
        } else Hint("Drag a sound to move it, its edges to cut it. Drag the end of the animation to speed it up or slow it down, and the yellow mark to set when the shot leaves. Shift snaps; Ctrl + wheel zooms.");
    }
