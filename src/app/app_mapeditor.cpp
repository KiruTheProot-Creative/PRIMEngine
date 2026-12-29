// app_mapeditor.cpp : part of App (app.h) - the map editor: the whole world from above (what is saved, and the ground around it), drawn
// as the parchment; on it the developer marks areas (a house, a shop, a field ...), paths (also the NPCs' roads) and text labels
// (mapnotes.h). The notes are saved with the world (mapnotes.txt) and shown on the in-game map where he has explored.
#include "app.h"
#include "uikit.h"
#include <chrono>
using namespace uik;

static uint32_t swapRB(uint32_t bgr) { return ((bgr & 255) << 16) | (bgr & 0xFF00) | ((bgr >> 16) & 255); }   // (0xBBGGRR -> 0xRRGGBB)

// ---------------------------------------------------------------- the notes, drawn (the editor and the in-game map share this)
void App::DrawMapNotes(ImDrawList* dl, const std::function<ImVec2(double, double)>& toScreen, float pxPerBlock, float uiScale, const WorldMapData* explored, int selKind, int selId) {
        auto seen = [&](double x, double z) { return !explored || explored->explored(ifloor(x) >> 4, ifloor(z) >> 4); };
        const ImU32 ink = col(0x34241A, 0.9f), inkSoft = col(0x34241A, 0.55f), paper = col(0xE2CFA4, 0.85f), hi = col(0xF4E6C0, 1);
        for (const MapArea& a : mapNotes.areas) {
            if (a.pts.size() < 3 || (explored && !a.onMap)) continue;
            double cx = 0, cz = 0; for (const MapPt& p : a.pts) { cx += p.x; cz += p.z; } cx /= a.pts.size(); cz /= a.pts.size();
            if (!seen(cx, cz)) continue;
            std::vector<ImVec2> v; for (const MapPt& p : a.pts) v.push_back(toScreen(p.x, p.z));
            uik::fillOutline(dl, v, col(swapRB(areaKindColor(a.kind)), 0.33f));
            bool sel = selKind == 1 && selId == a.id;
            dl->AddPolyline(v.data(), (int)v.size(), sel ? hi : ink, ImDrawFlags_Closed, (sel ? 2.5f : 1.6f) * uiScale);
            if (sel) for (const ImVec2& q : v) dl->AddRectFilled(ImVec2(q.x - 3 * uiScale, q.y - 3 * uiScale), ImVec2(q.x + 3 * uiScale, q.y + 3 * uiScale), hi);
        }
        for (int i = 0; i < (int)info.zones.size(); i++) {   // the dark zones (a lit beacon's: fading away, then gone)
            const EnvZone& z = info.zones[i]; if (!z.dark || z.gone()) continue; const std::vector<MapPt> o = z.outline(); double cx = 0, cz = 0; for (const MapPt& p : o) { cx += p.x; cz += p.z; } cx /= o.size(); cz /= o.size();
            bool any = seen(cx, cz); for (const MapPt& p : o) any = any || seen(p.x, p.z); if (!any) continue;
            const float A = z.front >= 0 ? 1 - z.front / std::max(1.f, z.reach) : 1; const bool sel = selKind == 4 && selId == i; std::vector<ImVec2> v; for (const MapPt& p : o) v.push_back(toScreen(p.x, p.z));
            uik::fillOutline(dl, v, col(0x2A1238, 0.55f * A)); dl->AddPolyline(v.data(), (int)v.size(), sel ? hi : col(0x5B2A86, 0.95f * A), ImDrawFlags_Closed, (sel ? 2.5f : 2.f) * uiScale);
            if (sel) for (const ImVec2& q : v) dl->AddRectFilled(ImVec2(q.x - 3 * uiScale, q.y - 3 * uiScale), ImVec2(q.x + 3 * uiScale, q.y + 3 * uiScale), hi);
            if (!explored) {
                const ImVec2 c = toScreen(cx, cz); SpacedText(dl, 15 * uiScale, c, col(0xD9C2F0), z.name.c_str(), 0.06f, 0.5f);
                for (const WorldObject& b : objects) if (z.beacon && b.id == z.beacon) { ImVec2 q = toScreen(b.pos.x, b.pos.z), d(q.x - c.x, q.y - c.y); const int n = std::max(1, (int)(std::hypot(d.x, d.y) / (8 * uiScale))); for (int k = 0; k < n; k += 2) dl->AddLine(ImVec2(c.x + d.x * k / n, c.y + d.y * k / n), ImVec2(c.x + d.x * (k + 1) / n, c.y + d.y * (k + 1) / n), col(0xE3A65A), 1.8f * uiScale); }
            }
        }
        for (const WorldObject& b : objects) if (b.kind == ObjKind::Beacon && seen(b.pos.x, b.pos.z)) {   // the beacons: a ring, burning once lit
            const ImVec2 q = toScreen(b.pos.x, b.pos.z); const bool on = !playMode || inv.has(b.id); dl->AddCircleFilled(q, 7 * uiScale, col(0x1A120C)); dl->AddCircleFilled(q, 4.6f * uiScale, on ? col(0xF0B552) : col(0x5A544C)); dl->AddCircle(q, 7 * uiScale, col(0xE2CFA4), 20, 1.4f * uiScale);
        }
        for (const MapPath& p : mapNotes.paths) {
            if (p.pts.size() < 2) continue;
            bool sel = selKind == 2 && selId == p.id; float w = std::max(2.f * uiScale, p.width * pxPerBlock);
            for (size_t i = 0; i + 1 < p.pts.size(); i++) {
                if (!seen((p.pts[i].x + p.pts[i + 1].x) * 0.5, (p.pts[i].z + p.pts[i + 1].z) * 0.5)) continue;
                ImVec2 a = toScreen(p.pts[i].x, p.pts[i].z), b = toScreen(p.pts[i + 1].x, p.pts[i + 1].z);
                dl->AddLine(a, b, sel ? hi : ink, w + 2.4f * uiScale);       // (an inked road: two edges, paper between, a dotted middle)
                dl->AddLine(a, b, paper, std::max(1.f, w - 0.6f * uiScale));
                float L = std::hypot(b.x - a.x, b.y - a.y); int n = (int)(L / (6 * uiScale));
                for (int k = 0; k < n; k += 2) { float t0 = (float)k / std::max(1, n), t1 = (float)(k + 1) / std::max(1, n); dl->AddLine(ImVec2(a.x + (b.x - a.x) * t0, a.y + (b.y - a.y) * t0), ImVec2(a.x + (b.x - a.x) * t1, a.y + (b.y - a.y) * t1), inkSoft, 1.2f * uiScale); }
            }
            if (sel) for (const MapPt& q : p.pts) { ImVec2 s2 = toScreen(q.x, q.z); dl->AddRectFilled(ImVec2(s2.x - 3 * uiScale, s2.y - 3 * uiScale), ImVec2(s2.x + 3 * uiScale, s2.y + 3 * uiScale), hi); }
        }
        for (const MapLabel& l : mapNotes.labels) {
            if (l.text.empty() || !seen(l.at.x, l.at.z)) continue;
            float size = (l.size == LabelSize::Region ? 34.f : l.size == LabelSize::Place ? 21.f : 14.f) * uiScale * std::clamp(pxPerBlock / (4.f * std::max(0.1f, uiScale)), 0.85f, 1.5f);
            float track = l.size == LabelSize::Region ? 0.22f : 0.1f;
            ImVec2 at = toScreen(l.at.x, l.at.z); at.y -= size * 0.5f;
            SpacedText(dl, size, ImVec2(at.x + 1, at.y + 1), col(0xE8D6AE, 0.5f), l.text.c_str(), track, 0.5f);
            SpacedText(dl, size, at, selKind == 3 && selId == l.id ? hi : ink, l.text.c_str(), track, 0.5f);
        }
    }

// ---------------------------------------------------------------- reading the world from above
bool App::MapColumnOfBlock(BlockId v, int y, MapColumn& c) {   // (the top of a column: a solid or liquid block)
        if (typeOf(v) == AIR || !reg.has(v)) return false;
        const BlockDef& d = reg.get(v); if (!d.solid && !d.liquid) return false;
        c.kind = mapKindOfBlock(d.name, d.liquid); c.h = (int16_t)y; c.rgb = d.liquid ? 0 : TexAverage(d.tex[F_PY]) & 0xFFFFFF;
        return true;
    }
void App::MapEditorStart() {   // the chunk columns to read: the saved world, 4 chunks around it (the ground it stands on), centred on you, at most 96 x 96
        if (!world) return;
        world->saveAll();
        std::vector<I3> saved = world->savedChunks();
        int cxC = ifloor(camPos.x) >> 4, czC = ifloor(camPos.z) >> 4, cyC = ifloor(camPos.y) >> 4;
        int x0 = cxC - 16, x1 = cxC + 16, z0 = czC - 16, z1 = czC + 16; mapEdCyTop = cyC + 6; mapEdCyBottom = cyC - 8;
        if (!saved.empty()) {
            x0 = z0 = INT32_MAX; x1 = z1 = INT32_MIN;
            for (I3 p : saved) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); mapEdCyTop = std::max(mapEdCyTop, p.y + 1); mapEdCyBottom = std::min(mapEdCyBottom, p.y); }
            x0 -= 4; x1 += 4; z0 -= 4; z1 += 4;
        }
        x0 = std::max(x0, cxC - 48); x1 = std::min(x1, cxC + 47); z0 = std::max(z0, czC - 48); z1 = std::min(z1, czC + 47);
        mapEdQueue.clear(); mapEdTerrain = WorldMapData{};
        for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) mapEdQueue.push_back({ x, z });
        std::sort(mapEdQueue.begin(), mapEdQueue.end(), [&](auto& a, auto& b) { return std::hypot(a.first - cxC, a.second - czC) > std::hypot(b.first - cxC, b.second - czC); });   // (nearest last: taken first)
        mapEdQueued = mapEdQueue.size(); mapEdPicDirty = true; mapEdCX = camPos.x; mapEdCZ = camPos.z;
        if (playMode) { mapEdCX = player.feet.x; mapEdCZ = player.feet.z; }
    }
void App::MapEditorScanStep() {   // a few chunk columns a frame (6 ms at most): each column's top block, from the highest chunk down
        if (mapEdQueue.empty() || !world) return;
        auto t0 = std::chrono::steady_clock::now(); Chunk ch;
        while (!mapEdQueue.empty() && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 0.006) {
            auto [cx, cz] = mapEdQueue.back(); mapEdQueue.pop_back();
            std::array<MapColumn, 256> cols{}; int found = 0;
            for (int cy = mapEdCyTop; cy >= mapEdCyBottom && found < 256; cy--) {
                world->peekChunk({ cx, cy, cz }, ch);
                for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
                    MapColumn& c = cols[z * 16 + x]; if (c.kind != MapKind::Unknown) continue;
                    for (int y = 15; y >= 0; y--) if (MapColumnOfBlock(ch.b[x + z * 16 + y * 256], cy * 16 + y, c)) { found++; break; }
                }
            }
            for (MapColumn& c : cols) if (c.kind == MapKind::Unknown) { c.kind = MapKind::Land; c.h = (int16_t)(mapEdCyBottom * 16); }   // (nothing in reach: a deep pit)
            mapEdTerrain.put(cx, cz, cols);
        }
        mapEdPicDirty = true;
    }
void App::MapEditorPicture() {   // the parchment of what is read so far (at most 2048 pixels across): started on a worker thread; shown when it is done
        if (!mapEdJob.busy() && mapEdPicDirty) {
            int x0, z0, x1, z1; if (!mapEdTerrain.bounds(x0, z0, x1, z1)) return;
            int big = std::max(x1 - x0, z1 - z0), ppb = std::clamp(2048 / std::max(1, big), 1, 4);
            if (mapEdJob.start(mapEdTerrain, x0, z0, x1, z1, ppb, 7)) { mapEdPicDirty = false; mapEdPicDone = mapEdQueued - mapEdQueue.size(); }
            return;
        }
        if (!mapEdJob.ready() || !mapEdJob.take(mapEdPic)) return;
        if (mapEdTex.srv) { titleOld.push_back(mapEdTex.srv); mapEdTex = UiTex{}; }
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)mapEdPic.w; d.Height = (UINT)mapEdPic.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.Usage = D3D11_USAGE_DEFAULT;
        D3D11_SUBRESOURCE_DATA sd{}; sd.pSysMem = mapEdPic.rgba.data(); sd.SysMemPitch = (UINT)mapEdPic.w * 4;
        ComPtr<ID3D11Texture2D> tx;
        if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &tx)) && SUCCEEDED(dev->CreateShaderResourceView(tx.Get(), nullptr, &mapEdTex.srv))) { mapEdTex.w = mapEdPic.w; mapEdTex.h = mapEdPic.h; }
    }
std::string App::BeaconName(uint32_t id) const { for (const WorldObject& o : objects) if (o.id == id && o.kind == ObjKind::Beacon) return o.name.empty() ? "Beacon" : o.name; return id ? "(its beacon is gone)" : "none: it stays"; }
bool App::BeaconField(EnvZone& z) {
        bool ch = false; ImGui::PushID("zbeacon");
        if (ImGui::BeginCombo("##b", BeaconName(z.beacon).c_str())) {
            if (ImGui::Selectable("none: it stays", !z.beacon)) { z.beacon = 0; ch = true; }
            for (const WorldObject& o : objects) if (o.kind == ObjKind::Beacon) { ImGui::PushID((int)o.id); if (ImGui::Selectable(BeaconName(o.id).c_str(), z.beacon == o.id)) { z.beacon = o.id; ch = true; } ImGui::PopID(); }
            ImGui::EndCombo();
        }
        ImGui::PopID(); if (ch) ZonesSave(); return ch;
    }
void App::ZoneFromMap(const std::vector<MapPt>& pts) {   // a new dark zone: from well below the lowest ground in it to above the highest; a free beacon inside it: tied to it
        EnvZone z; z.pts = pts; z.dark = true; z.env = "dark"; z.look = "Dark zone"; z.fit(); int n = 1; for (const EnvZone& q : info.zones) n += q.dark; z.name = "Dark zone " + std::to_string(n);
        int lo = INT32_MAX, hi = INT32_MIN; const int st = std::max(1, std::max(z.hi.x - z.lo.x, z.hi.z - z.lo.z) / 64);
        for (int x = z.lo.x; x <= z.hi.x; x += st) for (int q = z.lo.z; q <= z.hi.z; q += st) { const MapColumn c = mapEdTerrain.at(x, q); if (c.kind == MapKind::Unknown || !outlineContains(z.pts, x + 0.5, q + 0.5)) continue; lo = std::min(lo, (int)c.h); hi = std::max(hi, (int)c.h); }
        if (lo > hi) lo = hi = ifloor(camPos.y); z.lo.y = lo - 24; z.hi.y = hi + 40;
        double wide = 0; for (int x = z.lo.x; x <= z.hi.x; x += st) for (int q = z.lo.z; q <= z.hi.z; q += st) wide = std::max(wide, (double)std::max(0.f, z.depthAt({ x + 0.5, lo + 1.0, q + 0.5 })) * z.deep); z.deep = (float)std::clamp(std::round(wide * 0.8), 6.0, 40.0);
        for (const WorldObject& o : objects) if (o.kind == ObjKind::Beacon && !z.beacon && outlineContains(z.pts, o.pos.x, o.pos.z) && std::none_of(info.zones.begin(), info.zones.end(), [&](const EnvZone& q) { return q.beacon == o.id; })) z.beacon = o.id;
        info.zones.push_back(z); mapEdSelKind = 4; mapEdSel = (int)info.zones.size() - 1; ZonesSave();
        if (z.beacon) Toast("Tied to " + BeaconName(z.beacon)); 
    }
void App::MapNotesSave() { if (!worldDir.empty()) mapNotes.save(worldDir + "/mapnotes.txt"); }

// ---------------------------------------------------------------- the window
void App::MapEditorWindow() {
        if (!mapEdWin) { if (world && world->trackColumns) { world->trackColumns = false; world->columnsChanged.clear(); } return; }
        if (world && !world->trackColumns) { world->trackColumns = true; world->columnsChanged.clear(); }
        if (world && !world->columnsChanged.empty() && mapEdQueued > 0) {   // (built on while it is open: those chunk columns are read again first)
            for (auto& c : world->columnsChanged) { mapEdQueue.push_back(c); mapEdQueued++; }
            world->columnsChanged.clear();
        }
        ImGui::SetNextWindowSize(ImVec2(1100 * settings.uiScale, 760 * settings.uiScale), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Map editor", &mapEdWin)) { ImGui::End(); return; }
        if (mapEdQueued == 0 && mapEdQueue.empty()) MapEditorStart();
        MapEditorScanStep();
        size_t done = mapEdQueued - mapEdQueue.size();
        if (mapEdJob.ready() || (mapEdPicDirty && !mapEdJob.busy() && (mapEdQueue.empty() || mapEdTex.w == 0 || done - mapEdPicDone >= std::max<size_t>(1, mapEdQueued / 8)))) MapEditorPicture();
        const float ui = settings.uiScale; ImGuiIO& io = ImGui::GetIO();
        // ---- the tools
        const char* tools[5] = { "Select", "Area", "Path", "Text", "Dark zone" };
        for (int i = 0; i < 5; i++) { if (i) ImGui::SameLine(); if (ImGui::RadioButton(tools[i], &mapEdTool, i)) { mapEdDraft.clear(); mapEdLink = false; } }
        if (mapEdTool == 2) { ImGui::SameLine(); ImGui::SetNextItemWidth(120 * ui); ImGui::SliderFloat("##pw", &mapEdPathWidth, 1, 8, "%.0f blocks wide"); }
        ImGui::SameLine(); if (ImGui::Button("Read the world again")) { mapEdQueued = 0; mapEdQueue.clear(); }
        if (!mapEdQueue.empty()) { ImGui::SameLine(); ImGui::TextDisabled("Reading the world... %d %%", (int)(100 * done / std::max<size_t>(1, mapEdQueued))); }
        ImGui::TextDisabled(mapEdLink ? "Click the beacon that ends this dark zone. Esc: none picked."
                          : mapEdTool == 4 ? "Click around the place the dark swallows; Enter or double-click closes it, Esc cancels. Shift-drag: a rectangle."
                          : mapEdTool == 1 ? "Click the corners; Enter or double-click closes it, Esc cancels. Shift-drag: a rectangle."
                          : mapEdTool == 2 ? "Click along the way; Enter or double-click ends it, Esc cancels. Paths are also the NPCs' roads."
                          : mapEdTool == 3 ? "Click where the text goes, then type it on the right."
                          : "Click to pick; drag to move it (a corner: just the corner); Delete removes it. Drag empty map to look around, the wheel zooms.");
        // ---- the map, and the panel beside it
        float side = 260 * ui; ImVec2 p0 = ImGui::GetCursorScreenPos(), avail = ImGui::GetContentRegionAvail();
        ImVec2 sz(std::max(100.f, avail.x - side - 8 * ui), std::max(100.f, avail.y));
        ImGui::InvisibleButton("##mapcanvas", sz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        bool hover = ImGui::IsItemHovered(); ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 mid(p0.x + sz.x * 0.5f, p0.y + sz.y * 0.5f);
        auto toScreen = [&](double x, double z) { return ImVec2((float)(mid.x + (x - mapEdCX) * mapEdZoom), (float)(mid.y + (z - mapEdCZ) * mapEdZoom)); };
        auto toWorld = [&](ImVec2 s) { return MapPt{ mapEdCX + (s.x - mid.x) / mapEdZoom, mapEdCZ + (s.y - mid.y) / mapEdZoom }; };
        if (hover && io.MouseWheel != 0) {   // (the point under the pointer stays put)
            MapPt before = toWorld(io.MousePos); mapEdZoom = std::clamp(mapEdZoom * (float)std::pow(1.25, io.MouseWheel), 1.f, 16.f);
            MapPt after = toWorld(io.MousePos); mapEdCX += before.x - after.x; mapEdCZ += before.z - after.z;
        }
        dl->PushClipRect(p0, ImVec2(p0.x + sz.x, p0.y + sz.y), true);
        dl->AddRectFilled(p0, ImVec2(p0.x + sz.x, p0.y + sz.y), IM_COL32(24, 18, 12, 255));
        if (mapEdTex.srv) {
            ImVec2 a = toScreen(mapEdPic.x0, mapEdPic.z0), b = toScreen(mapEdPic.x0 + (double)mapEdPic.w / mapEdPic.ppb, mapEdPic.z0 + (double)mapEdPic.h / mapEdPic.ppb);
            dl->AddCallback([](const ImDrawList*, const ImDrawCmd*) { g_app->ctx->PSSetSamplers(0, 1, g_app->sampClamp.GetAddressOf()); }, nullptr);
            dl->AddImage((ImTextureID)(intptr_t)mapEdTex.srv.Get(), a, b);
            dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        }
        DrawMapNotes(dl, toScreen, mapEdZoom, ui, nullptr, mapEdSelKind, mapEdSel);
        {   // you: an arrow where you face
            V3 at = playMode ? player.feet : camPos; double yaw = playMode ? heroYaw : player.yaw; ImVec2 c = toScreen(at.x, at.z);
            float fx = (float)std::sin(yaw), fz = (float)std::cos(yaw), r = 9 * ui;
            dl->AddTriangleFilled(ImVec2(c.x + fx * r, c.y + fz * r), ImVec2(c.x - fz * r * 0.55f - fx * r * 0.6f, c.y + fx * r * 0.55f - fz * r * 0.6f), ImVec2(c.x + fz * r * 0.55f - fx * r * 0.6f, c.y - fx * r * 0.55f - fz * r * 0.6f), IM_COL32(192, 64, 46, 255));
        }
        if (!mapEdDraft.empty()) {   // the outline or path being drawn
            std::vector<ImVec2> v; for (const MapPt& q : mapEdDraft) v.push_back(toScreen(q.x, q.z));
            if (hover) v.push_back(io.MousePos);
            dl->AddPolyline(v.data(), (int)v.size(), IM_COL32(244, 230, 192, 255), 0, 2 * ui);
        }
        dl->PopClipRect();
        // ---- the mouse
        const bool shift = io.KeyShift; MapPt mw = toWorld(io.MousePos);
        auto finish = [&]() {
            if (mapEdTool == 1 && mapEdDraft.size() >= 3) { MapArea a; a.name = "New area"; a.pts = mapEdDraft; a.id = mapNotes.nextId++; mapNotes.areas.push_back(a); mapEdSelKind = 1; mapEdSel = a.id; MapNotesSave(); }
            if (mapEdTool == 2 && mapEdDraft.size() >= 2) { MapPath p; p.name = "New path"; p.pts = mapEdDraft; p.width = mapEdPathWidth; p.id = mapNotes.nextId++; mapNotes.paths.push_back(p); mapEdSelKind = 2; mapEdSel = p.id; MapNotesSave(); }
            if (mapEdTool == 4 && mapEdDraft.size() >= 3) { std::vector<MapPt> v = mapEdDraft; outlineTidy(v); if (outlineCrosses(v)) { Toast("The outline crosses itself: draw it once around"); return; } if (v.size() >= 3) ZoneFromMap(v); }
            mapEdDraft.clear();
        };
        if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Escape)) { mapEdDraft.clear(); mapEdLink = false; }
        if (ImGui::IsWindowFocused() && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) && !ImGui::GetIO().WantTextInput) finish();
        if (hover && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) mapEdDraft.clear();
        auto hitPick = [&](int& kind, int& id) {   // the top item under the pointer: a label, then a path, then an area
            for (auto it = mapNotes.labels.rbegin(); it != mapNotes.labels.rend(); ++it) { ImVec2 s2 = toScreen(it->at.x, it->at.z); float w = SpacedWidth(19 * ui, it->text.c_str(), 0.1f) * 0.5f + 6 * ui; if (std::fabs(io.MousePos.x - s2.x) < w && std::fabs(io.MousePos.y - s2.y) < 14 * ui) { kind = 3; id = it->id; return; } }
            for (auto it = mapNotes.paths.rbegin(); it != mapNotes.paths.rend(); ++it) for (size_t i = 0; i + 1 < it->pts.size(); i++) {
                ImVec2 a = toScreen(it->pts[i].x, it->pts[i].z), b = toScreen(it->pts[i + 1].x, it->pts[i + 1].z); float dx = b.x - a.x, dy = b.y - a.y, L2 = dx * dx + dy * dy;
                float t = L2 > 0 ? std::clamp(((io.MousePos.x - a.x) * dx + (io.MousePos.y - a.y) * dy) / L2, 0.f, 1.f) : 0;
                if (std::hypot(io.MousePos.x - (a.x + dx * t), io.MousePos.y - (a.y + dy * t)) < it->width * mapEdZoom * 0.5f + 4 * ui) { kind = 2; id = it->id; return; }
            }
            for (auto it = mapNotes.areas.rbegin(); it != mapNotes.areas.rend(); ++it) if (areaContains(*it, mw.x, mw.z)) { kind = 1; id = it->id; return; }
            for (int i = (int)info.zones.size() - 1; i >= 0; i--) if (info.zones[i].dark && !info.zones[i].gone() && outlineContains(info.zones[i].outline(), mw.x, mw.z)) { kind = 4; id = i; return; }
            kind = 0; id = -1;
        };
        if (mapEdSelKind == 4 && (mapEdSel < 0 || mapEdSel >= (int)info.zones.size() || !info.zones[mapEdSel].dark)) { mapEdSelKind = 0; mapEdSel = -1; mapEdLink = false; }   // (deleted elsewhere)
        std::vector<MapPt> boxPts; auto selPts = [&]() -> std::vector<MapPt>* {
            if (mapEdSelKind == 1) for (MapArea& a : mapNotes.areas) if (a.id == mapEdSel) return &a.pts;
            if (mapEdSelKind == 2) for (MapPath& p : mapNotes.paths) if (p.id == mapEdSel) return &p.pts;
            if (mapEdSelKind == 4 && mapEdSel >= 0 && mapEdSel < (int)info.zones.size()) { EnvZone& z = info.zones[mapEdSel]; if (!z.drawn()) boxPts = z.outline(); return z.drawn() ? &z.pts : &boxPts; }   // (a box: its corners; dragged, it becomes an outline)
            return nullptr;
        };
        if (hover && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            mapEdPress = io.MousePos; mapEdDragFrom = mw; mapEdDragCorner = -1; mapEdDragWhat = 0;
            const WorldObject* onB = nullptr; if (mapEdLink) for (const WorldObject& o : objects) if (o.kind == ObjKind::Beacon) { ImVec2 q = toScreen(o.pos.x, o.pos.z); if (std::hypot(q.x - io.MousePos.x, q.y - io.MousePos.y) < 12 * ui) onB = &o; }
            if (mapEdLink) { if (onB && mapEdSelKind == 4) { info.zones[mapEdSel].beacon = onB->id; ZonesSave(); mapEdLink = false; } }
            else if ((mapEdTool == 1 || mapEdTool == 4) && shift) { mapEdRectFrom = mw; mapEdRectOn = true; }
            else if (mapEdTool == 1 || mapEdTool == 2 || mapEdTool == 4) {
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) finish(); else mapEdDraft.push_back(mw);
            } else if (mapEdTool == 3) {
                MapLabel l; l.text = "New place"; l.at = mw; l.id = mapNotes.nextId++; mapNotes.labels.push_back(l); mapEdSelKind = 3; mapEdSel = l.id; mapEdFocusText = true; MapNotesSave();
            } else {
                if (std::vector<MapPt>* pts = selPts()) for (size_t i = 0; i < pts->size(); i++) { ImVec2 s2 = toScreen((*pts)[i].x, (*pts)[i].z); if (std::hypot(s2.x - io.MousePos.x, s2.y - io.MousePos.y) < 7 * ui) { mapEdDragCorner = (int)i; mapEdDragWhat = 1; } }
                if (mapEdDragWhat == 0) { int k, id; hitPick(k, id); mapEdSelKind = k; mapEdSel = id; mapEdDragWhat = k ? 2 : 3; }
            }
        }
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && mapEdDragWhat && ImGui::IsItemActive()) {
            MapPt d{ mw.x - mapEdDragFrom.x, mw.z - mapEdDragFrom.z };
            if (mapEdDragWhat == 3) { mapEdCX -= io.MouseDelta.x / mapEdZoom; mapEdCZ -= io.MouseDelta.y / mapEdZoom; }   // (empty map: look around)
            else if (std::hypot(io.MousePos.x - mapEdPress.x, io.MousePos.y - mapEdPress.y) > 3 * ui) {
                if (mapEdSelKind == 4 && !info.zones[mapEdSel].drawn()) info.zones[mapEdSel].pts = info.zones[mapEdSel].outline();
                if (mapEdDragWhat == 1) { if (std::vector<MapPt>* pts = selPts()) if (mapEdDragCorner < (int)pts->size()) (*pts)[mapEdDragCorner] = mw; }
                else if (mapEdSelKind == 3) { for (MapLabel& l : mapNotes.labels) if (l.id == mapEdSel) { l.at.x += d.x; l.at.z += d.z; } }
                else if (std::vector<MapPt>* pts = selPts()) for (MapPt& q : *pts) { q.x += d.x; q.z += d.z; }
                if (mapEdSelKind == 4) info.zones[mapEdSel].fit();
                mapEdMoved = true;
            }
            mapEdDragFrom = mw;
        }
        if (mapEdTool != 1 && mapEdTool != 2 && mapEdTool != 4 && hover && ImGui::IsMouseDown(ImGuiMouseButton_Right) && ImGui::IsItemActive()) { mapEdCX -= io.MouseDelta.x / mapEdZoom; mapEdCZ -= io.MouseDelta.y / mapEdZoom; }
        if (mapEdRectOn) {
            ImVec2 a = toScreen(mapEdRectFrom.x, mapEdRectFrom.z); dl->AddRect(a, io.MousePos, IM_COL32(244, 230, 192, 255), 0, 0, 2 * ui);
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                mapEdRectOn = false;
                if (std::fabs(mw.x - mapEdRectFrom.x) >= 1 && std::fabs(mw.z - mapEdRectFrom.z) >= 1) { mapEdDraft = { mapEdRectFrom, { mw.x, mapEdRectFrom.z }, mw, { mapEdRectFrom.x, mw.z } }; finish(); }
            }
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) { if (mapEdMoved) { if (mapEdSelKind == 4) ZonesSave(); else MapNotesSave(); } mapEdMoved = false; mapEdDragWhat = 0; }
        if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Delete) && !io.WantTextInput && mapEdSel >= 0) {
            auto gone = [&](auto& v) { v.erase(std::remove_if(v.begin(), v.end(), [&](auto& e) { return e.id == mapEdSel; }), v.end()); };
            if (mapEdSelKind == 1) gone(mapNotes.areas); else if (mapEdSelKind == 2) gone(mapNotes.paths); else if (mapEdSelKind == 3) gone(mapNotes.labels); else if (mapEdSelKind == 4) { info.zones.erase(info.zones.begin() + mapEdSel); if (sel == Sel::Zone) { sel = Sel::World; selIndex = -1; } ZonesSave(); }
            mapEdSel = -1; mapEdSelKind = 0; MapNotesSave();
        }
        // ---- the panel: what is picked
        ImGui::SetCursorScreenPos(ImVec2(p0.x + sz.x + 8 * ui, p0.y));
        ImGui::BeginChild("##mapside", ImVec2(side, sz.y), ImGuiChildFlags_None);
        bool ch = false;
        if (mapEdSelKind == 1) for (MapArea& a : mapNotes.areas) if (a.id == mapEdSel) {
            ImGui::SeparatorText("Area");
            ImGui::SetNextItemWidth(-1); ch |= ImGui::InputText("##an", &a.name);
            int k = (int)a.kind; const char* names[(int)AreaKind::COUNT]; for (int i = 0; i < (int)AreaKind::COUNT; i++) names[i] = areaKindName((AreaKind)i);
            ImGui::SetNextItemWidth(-1); if (ImGui::Combo("##ak", &k, names, (int)AreaKind::COUNT)) { a.kind = (AreaKind)k; ch = true; }
            ch |= ImGui::Checkbox("Shown on the in-game map", &a.onMap);
            ImGui::TextDisabled("%zu corners", a.pts.size()); PackLink("a:" + std::to_string(a.id));
        }
        if (mapEdSelKind == 2) for (MapPath& p : mapNotes.paths) if (p.id == mapEdSel) {
            ImGui::SeparatorText("Path");
            ImGui::SetNextItemWidth(-1); ch |= ImGui::InputText("##pn", &p.name);
            ImGui::SetNextItemWidth(-1); ch |= ImGui::SliderFloat("##pw2", &p.width, 1, 8, "%.0f blocks wide");
            ImGui::TextDisabled("%zu points. NPCs walk along paths.", p.pts.size());
        }
        if (mapEdSelKind == 3) for (MapLabel& l : mapNotes.labels) if (l.id == mapEdSel) {
            ImGui::SeparatorText("Text");
            if (mapEdFocusText) { ImGui::SetKeyboardFocusHere(); mapEdFocusText = false; }
            ImGui::SetNextItemWidth(-1); ch |= ImGui::InputText("##lt", &l.text);
            int s = (int)l.size; const char* sizes[3] = { "Region", "Place", "Small" };
            ImGui::SetNextItemWidth(-1); if (ImGui::Combo("##ls", &s, sizes, 3)) { l.size = (LabelSize)s; ch = true; }
        }
        if (mapEdSelKind == 4) {
            EnvZone& z = info.zones[mapEdSel]; bool zc = false, away = false; ImGui::PushID("dz");
            ImGui::SeparatorText("Dark zone"); ImGui::SetNextItemWidth(-1); zc |= ImGui::InputText("##zn", &z.name);
            ImGui::TextUnformatted("Its beacon"); ImGui::SetNextItemWidth(-1); BeaconField(z);
            if (ImGui::Button(mapEdLink ? "Click a beacon on the map..." : "Pick it on the map")) mapEdLink = !mapEdLink;
            if (ImGui::Button("Put a new beacon in it")) {   // in its middle (an odd shape: at its deepest place)
                V3 at{ 0, 0, 0 }; float best = -1; const int st = std::max(1, std::max(z.hi.x - z.lo.x, z.hi.z - z.lo.z) / 48); for (int x = z.lo.x; x <= z.hi.x; x += st) for (int q = z.lo.z; q <= z.hi.z; q += st) { EnvZone w = z; w.deep = 1e4f; w.front = -1; const float d = w.depthAt({ x + 0.5, w.lo.y + 0.5, q + 0.5 }); if (d > best) { best = d; at = { x + 0.5, 0, q + 0.5 }; } }
                const MapColumn c = mapEdTerrain.at(ifloor(at.x), ifloor(at.z)); at.y = c.kind == MapKind::Unknown ? camPos.y : c.h + 1.0;
                WorldObject o; o.id = nextObjId++; o.model = "@beacon"; ApplyPreset(o); int n = 1; for (const WorldObject& q : objects) n += q.kind == ObjKind::Beacon; o.name = "Beacon " + std::to_string(n); o.pos = at; objects.push_back(o); z.beacon = o.id; RebuildSolids(); if (!playMode && !worldDir.empty()) saveObjects(worldDir + "/objects.txt", SavedObjects()); ZonesSave(); Toast(o.name + " stands in the zone, on the ground: move it where you like");
            }
            ImGui::TextDisabled("Lit (E), the dark lifts from\nthe beacon outward.");
            zc |= ImGui::Checkbox("The Shifter hunts here", &z.shifter); if (!z.name.empty()) PackLink("z:" + z.name);
            ImGui::TextUnformatted("Deepest after"); ImGui::SetNextItemWidth(-1); zc |= ImGui::SliderFloat("##zd", &z.deep, 4, 200, "%.0f blocks from its side");
            ImGui::TextUnformatted("From height, up to height"); int hh[2] = { z.lo.y, z.hi.y }; ImGui::SetNextItemWidth(-1); if (ImGui::InputInt2("##zh", hh)) { z.lo.y = std::min(hh[0], hh[1]); z.hi.y = std::max(hh[0], hh[1]); zc = true; }
            ImGui::TextDisabled("%d corners", (int)z.outline().size()); if (outlineCrosses(z.pts)) ImGui::TextColored(ImVec4(1, 0.6f, 0.4f, 1), "Its outline crosses itself:\nmove a corner back.");
            if (ImGui::Button("Go there")) { player.feet = { (z.lo.x + z.hi.x) * 0.5 + 0.5, (double)z.hi.y - 30, (z.lo.z + z.hi.z) * 0.5 + 0.5 }; player.flying = true; } ImGui::SameLine(); away = ImGui::Button("Delete");
            ImGui::PopID(); if (away) { info.zones.erase(info.zones.begin() + mapEdSel); mapEdSel = -1; mapEdSelKind = 0; mapEdLink = false; if (sel == Sel::Zone) { sel = Sel::World; selIndex = -1; } zc = true; } if (zc) ZonesSave();
        }
        if (mapEdSelKind == 0) ImGui::TextDisabled("Nothing picked.\n\n%zu areas, %zu paths, %zu texts.", mapNotes.areas.size(), mapNotes.paths.size(), mapNotes.labels.size());
        if (ch) MapNotesSave();
        ImGui::EndChild();
        ImGui::End();
    }
