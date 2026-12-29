// app_map.cpp : part of App (app.h) - the world map (Lorey's Map.dc.html): what he has seen is recorded as he walks (worldmap.h), drawn
// as a parchment; the menu's Map tab shows it with the region's cartouche, north, a scale, him, the quest marker, shrines, the places he
// has found and his own marker; the tracked quest and a key beside it. Drag moves it, the wheel zooms, right click sets his marker.
#include "app.h"
#include "uikit.h"
#include <sstream>
using namespace uik;

static const uint32_t kInk = 0x2B1C10, kInk2 = 0x3A2817;

// ---------------------------------------------------------------- recording what he sees
bool App::MapColumnAt(int x, int z, MapColumn& c) {
        int y0 = (int)std::floor(player.feet.y) + 48, y1 = (int)std::floor(player.feet.y) - 64;
        if (!world->loaded(x, (int)std::floor(player.feet.y), z)) return false;
        for (int y = y0; y > y1; y--) {
            BlockId v = world->get(x, y, z); if (typeOf(v) == AIR || !reg.has(v)) continue;
            const BlockDef& d = reg.get(v); if (!d.solid && !d.liquid) continue;
            c.kind = mapKindOfBlock(d.name, d.liquid); c.h = (int16_t)y; c.rgb = d.liquid ? 0 : TexAverage(d.tex[F_PY]) & 0xFFFFFF; return true;   // (the ground's own colour, for the parchment)
        }
        c.kind = MapKind::Land; c.h = (int16_t)y1; return true;   // (loaded, nothing there in reach: a deep pit, a cliff far below)
    }
void App::MapExploreStep() {   // each frame in play: one unrecorded chunk near him (7 x 7 chunks around)
        if (!playMode || !world || play.dead()) return;
        WorldMapData& M = worldMaps[CurrentWorld()];
        int pcx = (int)std::floor(player.feet.x) >> 4, pcz = (int)std::floor(player.feet.z) >> 4;
        for (int r = 0; r <= 3; r++) for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) {
            if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
            int cx = pcx + dx, cz = pcz + dz; if (M.explored(cx, cz) && !M.needsColour(cx, cz)) continue;   // (explored before the ground's colour: read again)
            std::array<MapColumn, 256> cols; int got = 0;
            for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) got += MapColumnAt(cx * 16 + x, cz * 16 + z, cols[z * 16 + x]);
            if (got < 200) continue;   // (not loaded yet: later)
            M.put(cx, cz, cols); mapDirty = true; return;
        }
    }

// ---------------------------------------------------------------- the parchment's picture
void App::MapPictureStep() {   // (the map open) drawn on a worker thread - a big map takes a second; the picture before stays until the new one is there
        const std::string w = CurrentWorld();
        if (mapPicWorld != w) { if (mapTex.srv) titleOld.push_back(mapTex.srv); mapTex = UiTex{}; mapPic = Parchment{}; mapPicWorld = w; mapDirty = true; }   // (another world's, or another journey's)
        if (mapJob.ready()) { Parchment p; if (mapJob.take(p) && mapJobWorld == w) { mapPic = std::move(p); MapUploadPicture(); mapBuiltAt = uiClock; } }
        if (!mapDirty || mapJob.busy() || (mapPic.w > 0 && uiClock - mapBuiltAt <= 1.5)) return;
        WorldMapData& M = worldMaps[w]; mapDirty = false;
        int x0, z0, x1, z1; if (!M.bounds(x0, z0, x1, z1)) return;
        x0 -= 12; z0 -= 12; x1 += 12; z1 += 12; int big = std::max(x1 - x0, z1 - z0), ppb = std::clamp(4096 / std::max(1, big), 1, 4);
        if (mapJob.start(M, x0, z0, x1, z1, ppb, 7)) mapJobWorld = w; else mapDirty = true;
    }
void App::MapBuildPicture() {   // at once (test pictures)
        WorldMapData& M = worldMaps[CurrentWorld()]; mapPicWorld = CurrentWorld();
        int x0, z0, x1, z1; if (!M.bounds(x0, z0, x1, z1)) { mapPic = Parchment{}; mapDirty = false; return; }
        x0 -= 12; z0 -= 12; x1 += 12; z1 += 12;
        int big = std::max(x1 - x0, z1 - z0), ppb = std::clamp(4096 / std::max(1, big), 1, 4);
        drawParchment(M, x0, z0, x1, z1, ppb, mapPic, 7); MapUploadPicture(); mapDirty = false; mapBuiltAt = uiClock;
    }
void App::MapUploadPicture() {
        if (mapTex.srv) { titleOld.push_back(mapTex.srv); mapTex = UiTex{}; }
        if (mapPic.w <= 0 || mapPic.h <= 0) return;
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)mapPic.w; d.Height = (UINT)mapPic.h; d.MipLevels = 0; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.Usage = D3D11_USAGE_DEFAULT; d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ComPtr<ID3D11Texture2D> tx;
        if (SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &tx)) && SUCCEEDED(dev->CreateShaderResourceView(tx.Get(), nullptr, &mapTex.srv))) { ctx->UpdateSubresource(tx.Get(), 0, nullptr, mapPic.rgba.data(), (UINT)mapPic.w * 4, 0); ctx->GenerateMips(mapTex.srv.Get()); mapTex.w = mapPic.w; mapTex.h = mapPic.h; }
    }

// ---------------------------------------------------------------- the Map tab

void App::MenuMap(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click, bool& rclick) {
        const float s = m.s; ImGuiIO& io = ImGui::GetIO();
        const float px0 = 90, py0 = 180, pw = 1323, ph = 810;   // (inside the frame)
        if (shotDir.empty()) MapPictureStep(); else if (mapDirty) MapBuildPicture();
        if (mapOpenedFresh) {   // (opening the tab: on him, or on the tracked quest's marker)
            mapCenter = { player.feet.x, player.feet.z }; V3 qp;
            if (mapFocusQuest && QuestMarkerPos(qp)) mapCenter = { qp.x, qp.z };
            mapFocusQuest = false; mapOpenedFresh = false;
        }
        // ---- moving and zooming (zoom: layout pixels a block)
        bool over = inRectM(mouse, px0, py0, pw, ph) && menuMouse;
        if (over && io.MouseWheel != 0) {
            double before = mapZoom; mapZoom = std::clamp(mapZoom * std::pow(1.25, io.MouseWheel), 0.6, 16.0);
            double mx = mapCenter.x + (mouse.x - (px0 + pw * 0.5)) / before, mz = mapCenter.y + (mouse.y - (py0 + ph * 0.5)) / before;   // (the point under the pointer stays put)
            mapCenter.x = mx - (mouse.x - (px0 + pw * 0.5)) / mapZoom; mapCenter.y = mz - (mouse.y - (py0 + ph * 0.5)) / mapZoom;
        }
        if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) mapDragging = true;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) mapDragging = false;
        if (mapDragging) { mapCenter.x -= io.MouseDelta.x / s / mapZoom; mapCenter.y -= io.MouseDelta.y / s / mapZoom; click = false; }
        auto toScreen = [&](double bx, double bz) { return m.P((float)(px0 + pw * 0.5 + (bx - mapCenter.x) * mapZoom), (float)(py0 + ph * 0.5 + (bz - mapCenter.y) * mapZoom)); };
        if (over && rclick) {   // his own marker: set where clicked; on it again: taken away
            double bx = mapCenter.x + (mouse.x - (px0 + pw * 0.5)) / mapZoom, bz = mapCenter.y + (mouse.y - (py0 + ph * 0.5)) / mapZoom;
            ImVec2 at = toScreen(ownMarker.x, ownMarker.y), mp = m.P(mouse.x, mouse.y);
            if (ownMarkerOn && std::hypot(at.x - mp.x, at.y - mp.y) < 16 * s) ownMarkerOn = false; else { ownMarkerOn = true; ownMarker = { bx, bz }; ownMarkerWorld = CurrentWorld(); }
            UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); rclick = false;
        }
        // ---- the map
        UiShadow(dl, m.P(72, 162), m.P(1431, 1008), s); dl->PushClipRect(m.P(px0, py0), m.P(px0 + pw, py0 + ph), true);
        dl->AddRectFilled(m.P(px0, py0), m.P(px0 + pw, py0 + ph), col(0x080808, 0.9f));   // (not explored yet: dark)
        if (mapTex.srv) {
            ImVec2 a = toScreen(mapPic.x0, mapPic.z0), b = toScreen(mapPic.x0 + (double)mapPic.w / mapPic.ppb, mapPic.z0 + (double)mapPic.h / mapPic.ppb);
            dl->AddCallback([](const ImDrawList*, const ImDrawCmd*) { g_app->ctx->PSSetSamplers(0, 1, g_app->sampClamp.GetAddressOf()); }, nullptr);
            dl->AddImage((ImTextureID)(intptr_t)mapTex.srv.Get(), a, b, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(218, 210, 196, 255));   // (a little darker)
            dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        }
        {   // the darkened rim (Lorey's radial vignette)
            float e = 150; ImU32 z = IM_COL32(20, 12, 6, 0), d = IM_COL32(20, 12, 6, 130);
            dl->AddRectFilledMultiColor(m.P(px0, py0), m.P(px0 + pw, py0 + e), d, d, z, z); dl->AddRectFilledMultiColor(m.P(px0, py0 + ph - e), m.P(px0 + pw, py0 + ph), z, z, d, d);
            dl->AddRectFilledMultiColor(m.P(px0, py0), m.P(px0 + e * 1.4f, py0 + ph), d, z, z, d); dl->AddRectFilledMultiColor(m.P(px0 + pw - e * 1.4f, py0), m.P(px0 + pw, py0 + ph), z, d, d, z);
        }
        const WorldMapData& M = worldMaps[CurrentWorld()];
        auto seen = [&](double x, double z) { return M.explored((int)std::floor(x) >> 4, (int)std::floor(z) >> 4); };
        DrawMapNotes(dl, [&](double x, double z) { return toScreen(x, z); }, (float)(mapZoom * s), s, &M);   // (the map editor's areas, paths and names: where he has been)
        auto label = [&](ImVec2 at, const std::string& t, uint32_t c, float size = 18) { SpacedText(dl, size * s, ImVec2(at.x + 1, at.y + 1), col(0xE8D6AE, 0.45f), t.c_str(), 0.02f, 0); SpacedText(dl, size * s, at, col(c), t.c_str(), 0.02f, 0); };
        // the places he has found (zones he walked into), the shrines (checkpoints) where explored
        for (const WorldObject& o : objects) {
            if (!seen(o.pos.x, o.pos.z)) continue;
            ImVec2 p = toScreen(o.pos.x, o.pos.z);
            if (o.kind == ObjKind::Checkpoint) { const bool found = ShrineFound(o.id); IronMark(dl, "mark_light", p, s, found ? IM_COL32_WHITE : IM_COL32(70, 60, 50, 200)); if (found) label(ImVec2(p.x + 24 * s, p.y), o.name.empty() || o.name[0] == '_' ? "Shrine" : o.name, 0x22160C, 17); }
            else if (o.kind == ObjKind::Trigger && !o.name.empty() && o.name[0] != '_' && placesFound.count(CurrentWorld() + "|" + o.name)) label(ImVec2(p.x - SpacedWidth(18 * s, o.name.c_str(), 0.02f) * 0.5f, p.y), o.name, kInk);
        }
        V3 qp; if (quest.on && QuestMarkerPos(qp)) {   // the quest marker, named after its object
            ImVec2 p = toScreen(qp.x, qp.z); IronMark(dl, "mark_quest", p, s);
            if (!quest.marker.empty()) label(ImVec2(p.x - SpacedWidth(18 * s, quest.marker.c_str(), 0.02f) * 0.5f, p.y + 26 * s), quest.marker, kInk);
        }
        if (ownMarkerOn && ownMarkerWorld == CurrentWorld()) { ImVec2 p = toScreen(ownMarker.x, ownMarker.y); UiDiamond(dl, p, 11 * s, col(0x7A1F12, 0.85f), col(0xE6E6E6), 1.6f * s); dl->AddCircleFilled(p, 2.5f * s, col(0xE6E6E6)); }
        {   // him: the red arrow, pointing where he faces
            double yaw = heroAnimOn ? heroYaw : player.yaw; ImVec2 p = toScreen(player.feet.x, player.feet.z);
            IronTurned(dl, "mark_you", p, s, (float)(3.14159265358979 - yaw));
        }
        {   // north, the scale
            auto plaque = [&](float x0, float y0, float x1, float y1) { dl->AddRectFilled(m.P(x0 - 3, y0 - 3), m.P(x1 + 3, y1 + 3), col(0x5A4026)); dl->AddRectFilled(m.P(x0, y0), m.P(x1, y1), col(0xC9AF7C)); };   // (a small parchment plaque: they read over unexplored dark too)
            plaque(px0 + pw - 72, py0 + 24, px0 + pw - 27, py0 + 69); UiCaps(dl, 30 * s, m.P(px0 + pw - 49.5f, py0 + 45), col(kInk), "N");
            static const int nice[] = { 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000 }; int len = nice[0]; for (int n : nice) if (n * mapZoom <= 160) len = n;
            const std::string t = std::to_string(len) + " m"; const float lw = (float)(len * mapZoom), tx = px0 + pw - 45 - SpacedWidth(21 * s, t.c_str(), 0) / s, sy = py0 + ph - 48;
            plaque(tx - 12 - lw - 15, sy - 21, px0 + pw - 27, sy + 21); dl->AddRectFilled(m.P(tx - 12 - lw, sy - 3), m.P(tx - 12, sy + 3), col(kInk)); SpacedText(dl, 21 * s, m.P(tx, sy), col(kInk), t.c_str(), 0, 0);
        }
        dl->PopClipRect();
        IronBox(dl, "frame", m.P(66, 156), m.P(1437, 1014), s);   // (the frame over the map's edges)
        { const std::string reg = RegionName(); const float w = std::max(366.f, UiCapsWidth(34 * s, reg.c_str()) / s + 90); UiPlateBig(dl, m.P(150, 150), m.P(150 + w, 216), reg.c_str(), 34 * s, s); }
        // ---- beside it: the key, the tracked quest
        UiPanel(dl, m.P(1467, 162), m.P(1848, 1008), s); UiTitle(dl, m.P(1503, 147), "Key", s); const float x = 1511, w = 297; float y = 250;
        auto keyRow = [&](int what, const char* t) {
            const ImVec2 c = m.P(x + 18, y);
            if (what < 3) IronMark(dl, what == 0 ? "mark_you" : what == 1 ? "mark_quest" : "mark_light", c, s);
            else if (what == 3) { dl->AddRectFilled(m.P(x + 3, y - 15), m.P(x + 33, y + 15), col(0x0B0B0C)); dl->AddRectFilled(m.P(x + 6, y - 12), m.P(x + 30, y + 12), col(0x6B4A78)); }
            else if (what == 4) IronBox(dl, "slot", m.P(x + 1.5f, y - 16.5f), m.P(x + 34.5f, y + 16.5f), s);
            else { UiDiamond(dl, c, 15 * s, col(0x0B0B0C)); UiDiamond(dl, c, 12 * s, col(0xE6E6E6)); UiDiamond(dl, c, 8 * s, col(0x7A1F12)); }
            const float tw = SpacedWidth(22 * s, t, 0) / s; SpacedText(dl, 22 * s * std::min(1.f, 246 / std::max(1.f, tw)), m.P(x + 55, y), col(pal::text), t, 0, 0); y += 54;
        };
        keyRow(0, "You"); keyRow(1, "Where you want to go"); keyRow(2, "Shrine (rest and save)"); keyRow(3, "Dark zone"); keyRow(4, "Not explored yet"); if (ownMarkerOn) keyRow(5, "Your own marker");
        y = std::max(y, 540.f); UiRule(dl, m.P(x, y), w * s, s); y += 45;
        if (quest.on) {
            for (const std::string& l : UiWrap(quest.name, 29 * s, w * s)) { UiCaps(dl, 29 * s, m.P(x, y), col(pal::textBright), l.c_str(), 0); y += 34; } y += 8;
            for (const std::string& l : UiWrap(quest.objective, 23 * s, w * s)) { SpacedText(dl, 23 * s, m.P(x, y), col(pal::text), l.c_str(), 0, 0); y += 30; }
        } else { SpacedText(dl, 23 * s, m.P(x, y), col(pal::textMuted), "You follow no quest.", 0, 0); y += 30; }
        y = std::max(y + 6, 750.f); UiRule(dl, m.P(x, y), w * s, s); y += 42;
        for (const std::string& l : UiWrap("The map draws itself as you walk. Places get their name once you have found them.", 21 * s, w * s)) { SpacedText(dl, 21 * s, m.P(x, y), col(pal::textMuted), l.c_str(), 0, 0); y += 28; }
    }

// ---------------------------------------------------------------- saved beside the journey (slot_N.map): each world's map, the places found, his marker
std::vector<uint8_t> App::MapSaveBytes() const {
        std::ostringstream h; h << "maps " << worldMaps.size() << "\n";
        std::vector<uint8_t> body;
        for (auto& w : worldMaps) { std::vector<uint8_t> b = w.second.bytes(); h << "world " << b.size() << " " << w.first << "\n"; body.insert(body.end(), b.begin(), b.end()); }
        for (const std::string& p : placesFound) h << "place " << p << "\n";
        if (ownMarkerOn) h << "marker " << ownMarker.x << " " << ownMarker.y << " " << ownMarkerWorld << "\n";
        h << "end\n"; std::string t = h.str(); std::vector<uint8_t> out(t.begin(), t.end()); out.insert(out.end(), body.begin(), body.end()); return out;
    }
void App::MapLoadBytes(const std::vector<uint8_t>& b) {
        worldMaps.clear(); mapPicWorld.clear(); mapJobWorld.clear(); placesFound.clear(); ownMarkerOn = false; mapDirty = true;
        size_t end = 0; { std::string s(b.begin(), b.end()); size_t e = s.find("\nend\n"); if (e == std::string::npos) return; end = e + 5; }
        std::istringstream h(std::string(b.begin(), b.begin() + end)); std::string k; size_t at = end;
        std::vector<std::pair<std::string, size_t>> worlds;
        while (h >> k) {
            if (k == "world") { size_t n; std::string nm; h >> n; h >> std::ws; std::getline(h, nm); worlds.push_back({ nm, n }); }
            else if (k == "place") { std::string p; h >> std::ws; std::getline(h, p); placesFound.insert(p); }
            else if (k == "marker") { h >> ownMarker.x >> ownMarker.y; h >> std::ws; std::getline(h, ownMarkerWorld); ownMarkerOn = true; }
            else if (k == "end") break;
            else { std::string skip; std::getline(h, skip); }
        }
        for (auto& w : worlds) { if (at + w.second > b.size()) break; std::vector<uint8_t> part(b.begin() + at, b.begin() + at + w.second); worldMaps[w.first].fromBytes(part); at += w.second; }
    }
