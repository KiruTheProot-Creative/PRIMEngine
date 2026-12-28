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
static const char* compassWord(double dx, double dz) {   // (+x east, +z south on the map)
    static const char* w[8] = { "east", "south-east", "south", "south-west", "west", "north-west", "north", "north-east" };
    double a = std::atan2(dz, dx); int i = (int)std::lround(a / (3.14159265358979 / 4)); return w[(i % 8 + 8) % 8];
}
static void flameIcon(ImDrawList* dl, ImVec2 c, float h, ImU32 col_) {   // Lorey's shrine flame (16 x 16)
    auto P = [&](float x, float y) { return ImVec2(c.x + (x - 8) * h / 16, c.y + (y - 8) * h / 16); };
    dl->PathLineTo(P(8, 1)); dl->PathBezierQuadraticCurveTo(P(12, 6), P(10, 10)); dl->PathBezierQuadraticCurveTo(P(9, 13), P(8, 13)); dl->PathBezierQuadraticCurveTo(P(7, 13), P(6, 10)); dl->PathBezierQuadraticCurveTo(P(4, 6), P(8, 1)); dl->PathFillConcave(col_);
    dl->AddLine(P(8, 13), P(8, 15), col_, 2 * h / 16);
}
static void heroArrow(ImDrawList* dl, ImVec2 c, float size, float yawScreen, ImU32 fill, ImU32 stroke, float th) {   // Lorey's arrow (34 x 34), pointing up when yawScreen is 0
    float cs = std::cos(yawScreen), sn = std::sin(yawScreen);
    auto P = [&](float x, float y) { x = (x - 17) * size / 34; y = (y - 17) * size / 34; return ImVec2(c.x + x * cs - y * sn, c.y + x * sn + y * cs); };
    ImVec2 a[3] = { P(17, 3), P(28, 30), P(17, 23) }, b[3] = { P(17, 3), P(17, 23), P(6, 30) };
    dl->AddConvexPolyFilled(a, 3, fill); dl->AddConvexPolyFilled(b, 3, fill);
    if (stroke >> 24) { ImVec2 o[4] = { P(17, 3), P(28, 30), P(17, 23), P(6, 30) }; dl->AddPolyline(o, 4, stroke, ImDrawFlags_Closed, th); }
}

void App::MenuMap(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click, bool& rclick) {
        const float s = m.s; ImGuiIO& io = ImGui::GetIO();
        const float px0 = 72, py0 = 148, pw = 1360, ph = 850;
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
        UiPanel(dl, m.P(px0, py0), m.P(px0 + pw, py0 + ph), s);
        dl->PushClipRect(m.P(px0, py0), m.P(px0 + pw, py0 + ph), true);
        dl->AddRectFilled(m.P(px0, py0), m.P(px0 + pw, py0 + ph), col(0x080808, 0.9f));   // (not explored yet: dark)
        if (mapTex.srv) {
            ImVec2 a = toScreen(mapPic.x0, mapPic.z0), b = toScreen(mapPic.x0 + (double)mapPic.w / mapPic.ppb, mapPic.z0 + (double)mapPic.h / mapPic.ppb);
            dl->AddCallback([](const ImDrawList*, const ImDrawCmd*) { g_app->ctx->PSSetSamplers(0, 1, g_app->sampClamp.GetAddressOf()); }, nullptr);
            dl->AddImage((ImTextureID)(intptr_t)mapTex.srv.Get(), a, b, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(218, 214, 208, 255));   // (a little darker, as drawn: brightness 0.82)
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
            if (o.kind == ObjKind::Checkpoint) { const bool found = ShrineFound(o.id); flameIcon(dl, ImVec2(p.x, p.y), 16 * s, found ? col(0xE3A65A) : col(0x5A4026, 0.8f)); if (found) label(ImVec2(p.x + 12 * s, p.y), o.name.empty() || o.name[0] == '_' ? "Shrine" : o.name, 0x22160C, 17); }
            else if (o.kind == ObjKind::Trigger && !o.name.empty() && o.name[0] != '_' && placesFound.count(CurrentWorld() + "|" + o.name)) label(ImVec2(p.x - SpacedWidth(18 * s, o.name.c_str(), 0.02f) * 0.5f, p.y), o.name, kInk);
        }
        V3 qp; if (quest.on && QuestMarkerPos(qp)) {   // the quest marker, named after its object
            ImVec2 p = toScreen(qp.x, qp.z); UiDiamond(dl, p, 13 * s, col(0xE3E3E3), col(0x0B0B0D), 2 * s);
            if (!quest.marker.empty()) label(ImVec2(p.x - SpacedWidth(18 * s, quest.marker.c_str(), 0.02f) * 0.5f, p.y + 26 * s), quest.marker, kInk);
        }
        if (ownMarkerOn && ownMarkerWorld == CurrentWorld()) { ImVec2 p = toScreen(ownMarker.x, ownMarker.y); UiDiamond(dl, p, 11 * s, col(0x7A1F12, 0.85f), col(0xE6E6E6), 1.6f * s); dl->AddCircleFilled(p, 2.5f * s, col(0xE6E6E6)); }
        {   // him: Lorey's red ink arrow, pointing where he faces
            double yaw = heroAnimOn ? heroYaw : player.yaw; ImVec2 p = toScreen(player.feet.x, player.feet.z);
            heroArrow(dl, p, 34 * s, (float)(3.14159265358979 - yaw), col(0x7A1F12), col(0xE6E6E6), 2 * s);
        }
        // the cartouche (TENERAM, the region), north, the scale
        {
            std::string reg2 = RegionName(); float tw = std::max(SpacedWidth(34 * s, reg2.c_str(), 0.02f), SpacedWidth(14 * s, "TENERAM", 0.28f)) / s, bw = tw + 52, bh = 78;
            float bx = px0 + 70, by = py0 + 52;
            dl->AddRectFilled(m.P(bx - 5, by - 5), m.P(bx + bw + 5, by + bh + 5), col(0x5A4026)); dl->AddRectFilled(m.P(bx - 4, by - 4), m.P(bx + bw + 4, by + bh + 4), col(0xD8C08C, 0.6f));
            dl->AddRectFilledMultiColor(m.P(bx, by), m.P(bx + bw, by + bh), col(0xD8C08C), col(0xD8C08C), col(0xC4A870), col(0xC4A870)); dl->AddRect(m.P(bx, by), m.P(bx + bw, by + bh), col(0x5A4026), 0.f, 0, 1.f);
            SpacedText(dl, 14 * s, m.P(bx + bw * 0.5f, by + 22), col(kInk2), "TENERAM", 0.28f); SpacedText(dl, 34 * s, m.P(bx + bw * 0.5f, by + 52), col(kInk), reg2.c_str(), 0.02f);
            auto plaque = [&](float x0, float y0, float x1, float y1) {   // (a small parchment plaque: north and the scale read over unexplored dark too)
                dl->AddRectFilled(m.P(x0 - 3, y0 - 3), m.P(x1 + 3, y1 + 3), col(0x5A4026)); dl->AddRectFilled(m.P(x0 - 2, y0 - 2), m.P(x1 + 2, y1 + 2), col(0xD8C08C, 0.6f));
                dl->AddRectFilledMultiColor(m.P(x0, y0), m.P(x1, y1), col(0xD8C08C), col(0xD8C08C), col(0xC4A870), col(0xC4A870)); dl->AddRect(m.P(x0, y0), m.P(x1, y1), col(0x5A4026), 0.f, 0, 1.f);
            };
            plaque(px0 + pw - 90, py0 + 40, px0 + pw - 46, py0 + 94);
            UiDiamond(dl, m.P(px0 + pw - 68, py0 + 58), 8 * s, col(kInk)); SpacedText(dl, 16 * s, m.P(px0 + pw - 68, py0 + 80), col(kInk), "N", 0);
            static const int nice[] = { 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000 }; int len = nice[0]; for (int n : nice) if (n * mapZoom <= 160) len = n;
            float lw = (float)(len * mapZoom), sy = py0 + ph - 48 - 10; std::string t = std::to_string(len) + " m";
            float tx = px0 + pw - 60 - SpacedWidth(17 * s, t.c_str(), 0.02f) / s;
            plaque(tx - 10 - lw - 16, sy - 18, px0 + pw - 44, sy + 18);
            dl->AddRectFilled(m.P(tx - 10 - lw, sy - 1), m.P(tx - 10, sy + 1), col(kInk)); SpacedText(dl, 17 * s, m.P(tx, sy), col(kInk), t.c_str(), 0.02f, 0);
        }
        dl->PopClipRect();
        // ---- beside it: the tracked quest, the key
        const float kx = 1472, kw = 376; UiPanel(dl, m.P(kx, py0), m.P(kx + kw, py0 + ph), s);
        float y = py0 + 26 + 20; const float x = kx + 28, w = kw - 56;
        UiPlate(dl, m.P(x, y), "TRACKED QUEST", s); y += 20 + 14;
        if (quest.on) {
            SpacedText(dl, 22 * s, m.P(x, y + 13), col(pal::textBright), quest.name.c_str(), 0.02f, 0); y += 26 + 14;
            std::istringstream ws(quest.objective); std::string word, line;
            auto flush = [&]() { SpacedText(dl, 19 * s, m.P(x, y + 12), col(pal::metalHi), line.c_str(), 0.01f, 0); y += 26; line.clear(); };
            while (ws >> word) { std::string t = line.empty() ? word : line + " " + word; if (SpacedWidth(19 * s, t.c_str(), 0.01f) / s > w && !line.empty()) { flush(); line = word; } else line = t; }
            if (!line.empty()) flush(); y += 14;
            V3 q2; if (QuestMarkerPos(q2)) { double dx = q2.x - player.feet.x, dz = q2.z - player.feet.z; char t[64]; std::snprintf(t, sizeof t, "%.0f m %s", std::sqrt(dx * dx + dz * dz), compassWord(dx, dz)); SpacedText(dl, 18 * s, m.P(x, y + 11), col(pal::textMuted), t, 0.02f, 0); y += 22 + 14; }
        } else { SpacedText(dl, 19 * s, m.P(x, y + 12), col(pal::textMuted), "None", 0.02f, 0); y += 26 + 14; }
        y += 8; dl->AddLine(m.P(x, y), m.P(x + w, y), col(0xA9A9A9, 0.2f), 1); y += 8 + 14 + 20;
        UiPlate(dl, m.P(x, y), "KEY", s); y += 20 + 14 + 14;
        auto keyRow = [&](int what, const char* t) {
            ImVec2 c = m.P(x + 11, y);
            if (what == 0) heroArrow(dl, c, 22 * s, 0, col(pal::textBright), 0, 0);
            else if (what == 1) UiDiamond(dl, c, 9 * s, col(pal::textBright));
            else if (what == 2) flameIcon(dl, c, 20 * s, col(0xE3A65A));
            else if (what == 3) dl->AddCircleFilled(c, 10 * s, IM_COL32(150, 90, 170, 178));
            else { dl->AddRectFilled(m.P(x + 1, y - 10), m.P(x + 21, y + 10), col(0x080808, 0.9f)); dl->AddRect(m.P(x + 1, y - 10), m.P(x + 21, y + 10), col(0xA9A9A9, 0.3f), 0.f, 0, 1.f); }
            SpacedText(dl, 19 * s, m.P(x + 36, y), col(pal::text), t, 0.01f, 0); y += 24 + 14;
        };
        keyRow(0, "You"); keyRow(1, "Quest marker"); keyRow(2, "Shrine (rest and save)"); keyRow(3, "Dark zone"); keyRow(4, "Not explored yet");
        if (ownMarkerOn) { ImVec2 c = m.P(x + 11, y); UiDiamond(dl, c, 9 * s, col(0x7A1F12), col(0xE6E6E6), 1.4f * s); SpacedText(dl, 19 * s, m.P(x + 36, y), col(pal::text), "Your own marker", 0.01f, 0); y += 24 + 14; }
        y += 8 - 14; dl->AddLine(m.P(x, y), m.P(x + w, y), col(0xA9A9A9, 0.2f), 1); y += 8 + 14;
        {   std::istringstream ws("The map draws itself as you walk, top-down from the real world. Places get their name once you have found them."); std::string word, line;
            auto flush = [&]() { SpacedText(dl, 18 * s, m.P(x, y + 12), col(pal::textMuted), line.c_str(), 0.01f, 0); y += 25; line.clear(); };
            while (ws >> word) { std::string t = line.empty() ? word : line + " " + word; if (SpacedWidth(18 * s, t.c_str(), 0.01f) / s > w && !line.empty()) { flush(); line = word; } else line = t; }
            if (!line.empty()) flush();
        }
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
