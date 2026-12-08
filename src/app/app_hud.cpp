// app_hud.cpp : part of App (app.h)
#include "app.h"

void App::LoadHud() { items = defaultItems(); loadItems(projectDir + "/items.txt", items); looks = LookSet{}; loadLooks(projectDir + "/looks.txt", looks); looksDirty = false; ambPresets.clear(); loadAmbientPresets(projectDir + "/ambient_presets.txt", ambPresets); ambPresetsDirty = false;
        planets = PlanetSet{}; loadPlanets(projectDir + "/planets.txt", planets); planetsDirty = false; assetFolders = AssetFolders{}; loadAssetFolders(projectDir + "/asset_folders.txt", assetFolders);
        animBlends = AnimBlends{}; loadAnimBlends(projectDir + "/anim_blend.txt", animBlends); cannonBlend.reset(); doorBlend.clear(); viewerBlend.reset();
        materials = Materials{}; loadMaterials(projectDir + "/materials.txt", materials); matsDirty = true; soundCache.clear(); bakedLoops.clear(); musicLoops = mc::MusicLoops{}; mc::loadMusicLoops(projectDir + "/music_loops.txt", musicLoops); playerSounds = PlayerSounds{}; loadPlayerSounds(projectDir + "/player_sounds.txt", playerSounds);
        if (!loadSurfaces(projectDir + "/surfaces.txt", surfaces)) surfaces = defaultSurfaces(); activeTl.clear();
        hud = HudLayout{}; loadHud(HudPath(), hud); visors = defaultVisors(); loadVisors(projectDir + "/visors.txt", visors); LoadCrosshairs(); scanLib = ScanLibrary{}; loadScanLibrary(projectDir + "/scans.txt", scanLib); MigrateLegacyScans(); menu = defaultMenu(); loadMenu(projectDir + "/menu.txt", menu); LoadPresets(); enemies = defaultEnemies(); loadEnemies(projectDir + "/enemies.txt", enemies); bosses = BossSet{}; loadBosses(projectDir + "/bosses.txt", bosses); weapons = WeaponSet{}; loadWeapons(projectDir + "/weapons.txt", weapons); weapSel = 0; weapState = WeaponState{}; hudImages.clear(); hudSel = 0; hudPlane = 0; hudEl = -1; hudPart = 0; }

void App::SaveHud() {
        if (gameOnly) return;
        if (projectDir.empty()) return; std::error_code ec;
        if (hud.empty()) fs::remove(fs::u8path(HudPath()), ec); else saveHud(HudPath(), hud);
        if (weapons.empty()) fs::remove(fs::u8path(projectDir + "/weapons.txt"), ec); else saveWeapons(projectDir + "/weapons.txt", weapons);
    }

void App::InitHud(const std::string& src) {
        auto b = Compile(src, "VS_Hud", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsHud));
        D3D11_INPUT_ELEMENT_DESC he[] = { { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
        HR(dev->CreateInputLayout(he, 2, b->GetBufferPointer(), b->GetBufferSize(), &layoutHud));
        b = Compile(src, "PS_Hud", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psHud));
        b = Compile(src, "VS_Blit", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsBlit));
        b = Compile(src, "PS_Blit", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psBlit));
        b = Compile(src, "PS_FlatPrev", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psFlatPrev));
        b = Compile(src, "PS_GlowBlur", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psGlowBlur));
        b = Compile(src, "PS_GlowComp", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psGlowComp));
        { D3D11_BUFFER_DESC cd{}; cd.ByteWidth = 16; cd.Usage = D3D11_USAGE_DEFAULT; cd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; HR(dev->CreateBuffer(&cd, nullptr, &cbGlow)); }
        D3D11_BUFFER_DESC d{}; d.ByteWidth = sizeof(HVtx) * HUD_VERTS; d.Usage = D3D11_USAGE_DYNAMIC; d.BindFlags = D3D11_BIND_VERTEX_BUFFER; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; HR(dev->CreateBuffer(&d, nullptr, &vbHud));
        D3D11_BLEND_DESC bd{}; auto& rt = bd.RenderTarget[0]; rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL; rt.BlendEnable = TRUE;
        rt.SrcBlend = D3D11_BLEND_ONE; rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOp = D3D11_BLEND_OP_ADD;
        rt.SrcBlendAlpha = D3D11_BLEND_ONE; rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOpAlpha = D3D11_BLEND_OP_ADD; HR(dev->CreateBlendState(&bd, &bsPremul));
    }

void App::PlaneRes(const HudPlane& p, int& w, int& h) const {   // a HUD plane's picture: as sharp as the window (1440 wide at 1080p, 2880 at 4K)
        w = std::clamp((int)std::lround(std::max(cw, 1) * 0.75), 1024, 3072);
        h = std::clamp((int)std::lround(w * (double)p.height / std::max(0.01f, p.width)), 32, w);
    }

ID3D11ShaderResourceView* App::HudImage(const std::string& name) {
        if (name.empty()) return nullptr;
        auto it = hudImages.find(name); if (it != hudImages.end()) return it->second.Get();
        ComPtr<ID3D11ShaderResourceView>& s = hudImages[name]; int w, h; std::vector<uint8_t> px;
        if (!readImage(projectDir + "/hud/" + name, w, h, px)) return nullptr;
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{ px.data(), (UINT)w * 4, 0 }; ComPtr<ID3D11Texture2D> t; HR(dev->CreateTexture2D(&d, &sd, &t)); HR(dev->CreateShaderResourceView(t.Get(), nullptr, &s));
        return s.Get();
    }

std::vector<std::string> App::HudImageFiles() const {
        std::vector<std::string> v; std::error_code ec;
        for (auto& e : fs::directory_iterator(fs::u8path(projectDir + "/hud"), ec)) { std::string ext = Lower(e.path().extension().string()); if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") v.push_back(e.path().filename().u8string()); }
        std::sort(v.begin(), v.end()); return v;
    }

std::string App::NeedOf(const HudElement& e) const {
        if (e.needs == "*") return "";
        if (!e.needs.empty()) return e.needs;
        std::string n = Lower(e.name);
        if (!weapons.missileTypes.empty() && ((e.value == HudValue::Counter && !weapons.missileCounter.empty() && e.valueName == weapons.missileCounter) || n.find("missile") != std::string::npos)) return "Missiles";
        if ((e.value == HudValue::Counter && !items.powerBombCounter.empty() && e.valueName == items.powerBombCounter) || n.find("power bomb") != std::string::npos || n.find("powerbomb") != std::string::npos) return "Power Bombs";
        return "";
    }

bool App::NeedMet(const std::string& n) const {
        if (n == "Missiles") return weapons.missileTypes.empty() || MissilesUnlocked();
        if (n == "Power Bombs") { bool any = false; for (const ItemDef& d : items.items) if (d.used && d.type == ItemType::PowerBomb) { any = true; if (d.startsOwned || ItemHave(d.name) > 0) return true; } return !any; }
        for (const Beam& b : weapons.beams) if (b.name == n) return OwnsBeam(b);
        for (const MissileType& t : weapons.missileTypes) if (t.name == n) return OwnsMissile(t);
        for (const ItemDef& d : items.items) if (d.name == n && d.startsOwned) return true;
        return ItemHave(n) > 0;
    }

float App::NeedReveal(const std::string& n) {   // -1: not yet (hidden); 0..1: glitching in; 1: shown
        bool have = NeedMet(n);
        auto it = needSt.find(n);
        if (it == needSt.end()) { needSt[n] = { have, 1.f }; return have ? 1.f : -1.f; }   // the first look this play: as it is, no show
        NeedSt& s = it->second;
        if (have && !s.have) s.prog = 0;   // just got it: the entrance starts
        s.have = have; return have ? s.prog : -1.f;
    }

void App::TickNeeds() {   // the entrances move on only while the game is showing (not under the pop-up, the pause menu or the map)
        double dt = std::clamp(animTime - needClock, 0.0, 0.1); needClock = animTime;
        bool showing = !paused && !mapOpen && !(CurScreen() && CurScreen()->role == ScreenRole::ItemGet);
        if (showing) for (auto& [n, s] : needSt) if (s.have && s.prog < 1) s.prog = std::min(1.f, s.prog + (float)dt / 1.4f);
    }

float App::GlitchHash(uint32_t a, uint32_t b) { uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; return (h & 0xFFFFFF) / 16777216.f; }

bool App::ElementShown(const HudElement& e) const {
        if (!playMode) return e.visible && ShownInVisor(e.visors);
        if (mapOpen ? !e.onMap : paused && !e.onPause) return false;   // the map screen / the pause menu: only what is set to stay
        if (!ShownInVisor(e.visors)) return false;
        auto it = hudShown.find(e.name); return it == hudShown.end() ? e.visible : it->second;
    }

void App::DrawHudElement(ImDrawList* dl, const HudElement& e, float W, float H, const HudValues& v) {
        if (!ElementShown(e)) return;
        float a = e.alpha * (playMode ? DeathHudAlpha(e) : 1.f); if (a <= 0.001f) return;
        if (playMode) { auto f = hudFlashAt.find(e.name); if (f != hudFlashAt.end() && animTime - f->second < 1.5) a *= 0.25f + 0.75f * (0.5f + 0.5f * (float)std::cos((animTime - f->second) * 18)); }
        float k = 1;   // the "you've got it now" entrance (0..1)
        if (playMode) { std::string n = NeedOf(e); if (!n.empty()) { k = NeedReveal(n); if (k < 0) return; } }
        if (playMode && bootOn) {   // the boot-up: each element glitches in, a moment apart
            float u = BootPhase(3); if (u <= 0) return;
            float kb = std::clamp(u * 1.5f - (float)(std::hash<std::string>{}(e.name) % 7) * 0.07f, 0.f, 1.f); if (kb <= 0) return;
            k = std::min(k, kb);
        }
        if (k >= 1) { DrawHudBody(dl, e, W, H, v, a); return; }
        // glitching in: it flickers (on more and more), the colours split apart and slices of it jump sideways, all settling down
        uint32_t step = (uint32_t)(animTime / 0.045), id = (uint32_t)std::hash<std::string>{}(e.name);
        float r = GlitchHash(step, id), calm = 1 - k, calm2 = calm * calm;
        if (r > 0.2f + 0.9f * k) return;   // a dark frame
        float fade = std::min(1.f, 0.25f + k * 1.1f) * (0.75f + 0.25f * GlitchHash(step * 7 + 3, id));
        float split = (3 + 14 * calm2) * hudPx * (GlitchHash(step, id + 11) < 0.5f ? -1.f : 1.f);
        int v0 = dl->VtxBuffer.Size;
        HudElement g = e; g.x += split / W; g.color = 0xFF30D0; DrawHudBody(dl, g, W, H, v, a * fade * 0.55f * calm);   // magenta ghost
        g = e; g.x -= split / W; g.y += split * 0.3f / H; g.color = 0x30F0FF; DrawHudBody(dl, g, W, H, v, a * fade * 0.55f * calm);   // cyan ghost
        DrawHudBody(dl, e, W, H, v, a * fade);
        float band = std::max(2.f, H * 0.014f);
        for (int i = v0; i < dl->VtxBuffer.Size; i++) {   // the slices: each thin band across the plane gets its own kick
            ImDrawVert& q = dl->VtxBuffer[i]; uint32_t b = (uint32_t)std::max(0.f, q.pos.y / band);
            if (GlitchHash(b * 13 + step, id) < 0.35f) q.pos.x += (GlitchHash(b, step * 31 + id) - 0.5f) * W * 0.06f * calm2;
        }
    }

void App::DrawHudBody(ImDrawList* dl, const HudElement& e, float W, float H, const HudValues& v, float a) {
        auto col = [&](float k) { return IM_COL32((e.color >> 16) & 255, (e.color >> 8) & 255, e.color & 255, (int)std::clamp(a * k * 255, 0.f, 255.f)); };
        ImVec2 p0(e.x * W, e.y * H), p1((e.x + e.w) * W, (e.y + e.h) * H);
        switch (e.kind) {
        case HudKind::Panel: if (e.filled) dl->AddRectFilled(p0, p1, col(1)); else dl->AddRect(p0, p1, col(1), 0.0f, e.thickness * hudPx, 0); break;
        case HudKind::Bar: {
            float f = std::clamp(hudValue(e, v) / std::max(1e-3f, hudMax(e, v)), 0.f, 1.f); int n = std::max(1, e.segments); float gap = n > 1 ? 3.f * hudPx : 0.f;
            float sw = ((p1.x - p0.x) - gap * (n - 1)) / n;
            for (int k = 0; k < n; k++) {
                float x0 = p0.x + k * (sw + gap), x1 = x0 + sw, fill = std::clamp(f * n - k, 0.f, 1.f);
                dl->AddRectFilled(ImVec2(x0, p0.y), ImVec2(x1, p1.y), col(0.22f));
                if (fill > 0) dl->AddRectFilled(ImVec2(x0, p0.y), ImVec2(x0 + (x1 - x0) * fill, p1.y), col(1));
            }
            break;
        }
        case HudKind::Text: {
            std::string t = hudText(e, v);
            if (playMode && DeathNow().hudGlitch > 0) for (char& ch : t) if (ch >= '0' && ch <= '9' && std::fmod(animTime * 31 + (&ch - t.data()) * 0.37, 1.0) < 0.6) ch = (char)('0' + (int)(std::fmod(animTime * 97 + (&ch - t.data()) * 7.1, 10.0)));   // dying: the numbers scramble
            ImFont* font = ImGui::GetFont(); float size = std::max(4.f, (p1.y - p0.y) * e.textSize);
            ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, t.c_str());
            float x = e.align == 0 ? p0.x : e.align == 1 ? (p0.x + p1.x - ts.x) * 0.5f : p1.x - ts.x;
            dl->AddText(font, size, ImVec2(x, (p0.y + p1.y - ts.y) * 0.5f), col(1), t.c_str());
            break;
        }
        case HudKind::Image: if (ID3D11ShaderResourceView* s = HudImage(e.image)) dl->AddImage((ImTextureID)(intptr_t)s, p0, p1, ImVec2(0, 0), ImVec2(1, 1), col(1)); else dl->AddRect(p0, p1, col(0.5f)); break;
        case HudKind::Minimap: DrawMinimapElement(dl, e, p0, p1, a); break;
        case HudKind::Radar: DrawRadarElement(dl, e, p0, p1, a); break;
        case HudKind::Tanks: {   // a box per energy tank you have, the full ones lit; the bottom row fills first (like Metroid Prime)
            int n = v.tanks, full = fullTanks(v); if (n <= 0) break;
            int per = std::max(1, e.segments), rows = std::max(1, e.tankRows);
            float cw = (p1.x - p0.x) / per, chh = (p1.y - p0.y) / rows, gap = std::min(cw, chh) * 0.2f, rr = e.tankShape == 1 ? std::min(cw, chh) * 0.25f : 0.f;
            for (int k = 0; k < n; k++) {
                int row = k / per, colI = k % per; if (row >= rows) break;
                float x0 = e.align == 2 ? p1.x - (colI + 1) * cw : p0.x + colI * cw, y1 = p1.y - row * chh;
                ImVec2 a0(x0 + gap * 0.5f, y1 - chh + gap * 0.5f), a1(x0 + cw - gap * 0.5f, y1 - gap * 0.5f);
                bool lit = k < full;
                if (e.tankShape == 2) {
                    ImVec2 c((a0.x + a1.x) * 0.5f, (a0.y + a1.y) * 0.5f); float r = std::min(a1.x - a0.x, a1.y - a0.y) * 0.5f;
                    dl->AddCircleFilled(c, r, col(lit ? 1.f : 0.18f), 24); dl->AddCircle(c, r, col(0.7f), 24, 1.5f * hudPx);
                } else { dl->AddRectFilled(a0, a1, col(lit ? 1.f : 0.18f), rr); dl->AddRect(a0, a1, col(0.7f), rr, 1.5f * hudPx, 0); }
            }
            break;
        }
        case HudKind::Circle: {
            ImVec2 c((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f); float r = std::min(p1.x - p0.x, p1.y - p0.y) * 0.5f;
            if (e.filled) dl->AddCircleFilled(c, r, col(1), 48); else dl->AddCircle(c, r - e.thickness * hudPx * 0.5f, col(1), 48, e.thickness * hudPx);
            break;
        }
        default: break;
        }
    }

void App::BuildHudLists() {
        hudListsReady = false;
        bool need = (playMode && (!hud.empty() || !weapons.empty())) || (playerEdOpen && screen == Screen::Game && EditorView());
        if (!need) return;
        if (playMode) {
            TickNeeds();
            hudVals.health = play.health; hudVals.maxHealth = playRules.maxHealth; hudVals.counts = inv.counts; hudVals.keys = inv.keys; hudVals.charge = weapState.charge;
            hudVals.tanks = 0; hudVals.tankSize = 100; bool sized = false;
            for (const ItemDef& d : items.items) if (d.used && d.type == ItemType::EnergyTank) { hudVals.tanks += ItemHave(d.name); if (!sized) { hudVals.tankSize = std::max(1.f, (float)d.v[0]); sized = true; } }
            hudVals.most.clear();
            if (!weapons.missileCounter.empty()) hudVals.most[weapons.missileCounter] = MissileMax();
            if (!items.powerBombCounter.empty()) hudVals.most[items.powerBombCounter] = PowerBombMax();
        }
        else {   // the editor's preview: made-up values
            hudVals = HudValues{}; hudVals.charge = 0.6f; hudVals.tanks = 5; hudVals.tankSize = 100; hudVals.maxHealth = game.player.maxHealth + 500; hudVals.health = 376;
            hudVals.counts["Missile"] = 25; hudVals.most["Missile"] = 50; hudVals.keys.insert("Red key");
        }
        hudLists.resize(hud.planes.size());
        for (size_t i = 0; i < hud.planes.size(); i++) {
            const HudPlane& p = hud.planes[i]; int W, H; PlaneRes(p, W, H);
            if (!hudLists[i]) hudLists[i] = std::make_unique<ImDrawList>(ImGui::GetDrawListSharedData());
            ImDrawList* dl = hudLists[i].get(); dl->_ResetForNewFrame(); dl->_SetPixelDensity(1.0f);   // (its line width scale: else every line is 0 wide and dropped)
            hudPx = W / 1024.f;
            dl->PushClipRect(ImVec2(0, 0), ImVec2((float)W, (float)H)); dl->PushTexture(ImGui::GetIO().Fonts->TexRef);
            for (const HudElement& e : p.elements) {
                if (DsTakesHud(e)) continue;   // (the DS: the parts the bottom screen took are not on the visor)
                if (dsFrame && playMode) {   // the DS: the top screen is 4:3 - each element moved in so it sits in what that shows as it sat in what the window shows
                    HudElement g = e; float v = std::clamp(e.y + e.h * 0.5f, 0.f, 1.f), a0, a1, b0, b1;
                    planeVisibleU(p, v, hud.fov, (float)std::max(1, cw) / std::max(1, ch), a0, a1);
                    planeVisibleU(p, v, hud.fov, dsTop[2] / std::max(1.f, dsTop[3]), b0, b1);
                    const float m = 0.025f; b0 = std::min(b0 + m, 0.5f); b1 = std::max(b1 - m, 0.5f);   // (a little room: the visor sways)
                    g.x = refitX(e.x, e.w, a0, a1, b0, b1);
                    DrawHudElement(dl, g, (float)W, (float)H, hudVals);
                }
                else DrawHudElement(dl, e, (float)W, (float)H, hudVals);
            }
            dl->PopTexture(); dl->PopClipRect();
        }
        hudListsReady = true;
    }

void App::MakeTarget(HudTarget& t, int w, int h, ComPtr<ID3D11DepthStencilView>* dsvOut, bool mips) {
        if (t.w == w && t.h == h && t.rtv) return;
        if (t.srv) retired.push_back(t.srv);
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = mips ? 0 : 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (mips) d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;   // smaller and smaller copies: the plane's glow is made from them
        t.tex.Reset(); t.rtv.Reset(); t.srv.Reset(); HR(dev->CreateTexture2D(&d, nullptr, &t.tex));
        D3D11_RENDER_TARGET_VIEW_DESC rd{}; rd.Format = d.Format; rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D; rd.Texture2D.MipSlice = 0;
        HR(dev->CreateRenderTargetView(t.tex.Get(), &rd, &t.rtv)); HR(dev->CreateShaderResourceView(t.tex.Get(), nullptr, &t.srv));
        d.MipLevels = 1; d.MiscFlags = 0;
        t.w = w; t.h = h;
        if (dsvOut) { d.Format = DXGI_FORMAT_D32_FLOAT; d.BindFlags = D3D11_BIND_DEPTH_STENCIL; ComPtr<ID3D11Texture2D> dt; HR(dev->CreateTexture2D(&d, nullptr, &dt)); dsvOut->Reset(); HR(dev->CreateDepthStencilView(dt.Get(), nullptr, dsvOut->GetAddressOf())); }
    }

void App::RenderHudPlanes() {
        if (!hudListsReady) return;
        for (ImTextureData* t : ImGui::GetPlatformIO().Textures) if (t->Status == ImTextureStatus_WantCreate || t->Status == ImTextureStatus_WantUpdates) ImGui_ImplDX11_UpdateTexture(t);   // new letter sizes, before they are used
        hudTargets.resize(hud.planes.size());
        for (size_t i = 0; i < hud.planes.size() && i < hudLists.size(); i++) {
            int W, H; PlaneRes(hud.planes[i], W, H); MakeTarget(hudTargets[i], W, H, nullptr, true);
            const float clear[4] = { 0, 0, 0, 0 };
            ctx->OMSetRenderTargets(1, hudTargets[i].rtv.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(hudTargets[i].rtv.Get(), clear);
            ImDrawList* dl = hudLists[i].get();
            if (dl->CmdBuffer.Size == 0 || dl->VtxBuffer.Size == 0) continue;
            ImDrawData dd; dd.Valid = true; dd.CmdLists.push_back(dl); dd.TotalVtxCount = dl->VtxBuffer.Size; dd.TotalIdxCount = dl->IdxBuffer.Size;
            dd.DisplayPos = ImVec2(0, 0); dd.DisplaySize = ImVec2((float)W, (float)H); dd.FramebufferScale = ImVec2(1, 1); dd.Textures = nullptr;
            ImGui_ImplDX11_RenderDrawData(&dd);
        }
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        for (size_t i = 0; i < hud.planes.size() && i < hudTargets.size(); i++) if (hudTargets[i].srv) ctx->GenerateMips(hudTargets[i].srv.Get());   // for the glow
    }

void App::DrawHudScene(const XMMATRIX& vp, const HudSway& sw, bool editor, ID3D11DepthStencilView* ds, bool litParts) {   // litParts: draw the parts in colour here (the map screen: there is no world picture with them in it)
        ID3D11Buffer* cbs[3] = { cbFrame.Get(), cbChunk.Get(), cbPreview.Get() }; ctx->VSSetConstantBuffers(0, 3, cbs); ctx->PSSetConstantBuffers(0, 3, cbs);
        PreviewCB pc{}; XMStoreFloat4x4((XMFLOAT4X4*)pc.vp, vp); pc.light[0] = -0.35f; pc.light[1] = 0.75f; pc.light[2] = -0.55f; pc.light[3] = 1;   // (w: emission maps glow)
        D3D11_VIEWPORT vpFull; UINT nvp = 1; ctx->RSGetViewports(&nvp, &vpFull);
        std::vector<CamPart> parts = CameraParts(sw, editor ? previewPose : weapPose);
        auto partState = [&] {
            ctx->UpdateSubresource(cbPreview.Get(), 0, nullptr, &pc, 0, 0);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->IASetInputLayout(layout.Get());
            ctx->VSSetShader(vsPreview.Get(), nullptr, 0); ctx->PSSetShader(editor || litParts ? psPreview.Get() : nullptr, nullptr, 0);   // Play mode: already drawn lit, here only their depth
            ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
            ctx->RSSetState(rsNoCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        };
        auto drawParts = [&](bool cannon, const CamPart* only = nullptr) {
            for (const CamPart& c : parts) {
                if (only ? &c != only : c.cannon != cannon) continue;
                FrameRef f = ModelNamed(c.model); if (!f) continue;
                const ModelGpu& g = c.gpu ? *c.gpu : GpuModel(c.model);
                BindModelTex(g, c.model, c.cannon ? CannonGlow() : 1.f);
                for (int pass = 0; pass < 2; pass++) for (auto& part : g.parts) {
                    const GpuChunk& gc = part.second; UINT n = pass == 0 ? gc.nO : gc.nC; if (!n) continue;
                    V3 l{ part.first.x * (double)CS - f->pivot.x, part.first.y * (double)CS - f->pivot.y, part.first.z * (double)CS - f->pivot.z };
                    V3 org = c.base + c.ax * l.x + c.ay * l.y + c.az * l.z;
                    ChunkCB cc{ { (float)org.x, (float)org.y, (float)org.z, 0 }, { (float)c.ax.x, (float)c.ax.y, (float)c.ax.z, 0 }, { (float)c.ay.x, (float)c.ay.y, (float)c.ay.z, 0 }, { (float)c.az.x, (float)c.az.y, (float)c.az.z, 0 } };
                    ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                    UINT stride = sizeof(Vtx), off = 0;
                    ctx->IASetVertexBuffers(0, 1, pass == 0 ? gc.vbO.GetAddressOf() : gc.vbC.GetAddressOf(), &stride, &off);
                    ctx->IASetIndexBuffer(pass == 0 ? gc.ibO.Get() : gc.ibC.Get(), DXGI_FORMAT_R32_UINT, 0);
                    ctx->DrawIndexed(n, 0, 0);
                }
            }
        };
        auto drawPlane = [&](const HudPlane& p, ID3D11ShaderResourceView* srv) {
            // the plane's grid (swayed) and which way is "behind" it at each point - once; then the extrusion's slices (the farthest first) and the front
            const int GW = HUD_GX + 1, GH = HUD_GY + 1; std::vector<V3> G((size_t)GW * GH), Nb;
            for (int gy = 0; gy < GH; gy++) for (int gx = 0; gx < GW; gx++) G[(size_t)gy * GW + gx] = sw.apply(planePoint(p, (float)gx / HUD_GX, (float)gy / HUD_GY), p.sway);
            std::vector<ExtrudeSlice> slices = extrudeSlices(p); float frontOff = extrudeFront(p);
            if (!slices.empty() || frontOff != 0) {
                Nb.resize(G.size());
                for (int gy = 0; gy < GH; gy++) for (int gx = 0; gx < GW; gx++) {
                    const V3& a = G[(size_t)gy * GW + std::max(0, gx - 1)], &b = G[(size_t)gy * GW + std::min(GW - 1, gx + 1)], &c = G[(size_t)std::max(0, gy - 1) * GW + gx], &d = G[(size_t)std::min(GH - 1, gy + 1) * GW + gx];
                    V3 nn = normalize(cross(b - a, d - c)); const V3& q = G[(size_t)gy * GW + gx]; if (dot(nn, q) < 0) nn = nn * -1.0;   // (away from the eye)
                    Nb[(size_t)gy * GW + gx] = nn;
                }
            }
            // only the cells something is drawn in (its elements' boxes and a little round them for their glow): an empty part of the plane costs nothing -
            // the extrusion's slices above all, each one the whole plane again
            std::vector<char> used((size_t)HUD_GX * HUD_GY, p.elements.empty() ? 1 : 0);
            for (const HudElement& e : p.elements) {
                const float mu = 2.5f / HUD_GX, mv = 2.5f / HUD_GY;
                int x0 = std::max(0, (int)std::floor((e.x - mu) * HUD_GX)), x1 = std::min(HUD_GX - 1, (int)std::floor((e.x + e.w + mu) * HUD_GX));
                int y0 = std::max(0, (int)std::floor((e.y - mv) * HUD_GY)), y1 = std::min(HUD_GY - 1, (int)std::floor((e.y + e.h + mv) * HUD_GY));
                for (int gy = y0; gy <= y1; gy++) for (int gx = x0; gx <= x1; gx++) used[(size_t)gy * HUD_GX + gx] = 1;
            }
            if (dsFrame && playMode) std::fill(used.begin(), used.end(), (char)1);   // (the DS moves elements in: all of it)
            auto fill = [&](float off) -> int {
                D3D11_MAPPED_SUBRESOURCE m; if (FAILED(ctx->Map(vbHud.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return 0;
                HVtx* v = (HVtx*)m.pData; int n = 0;
                auto put = [&](int gx, int gy) { size_t i = (size_t)gy * GW + gx; V3 q = G[i]; if (off != 0) q = q + Nb[i] * (double)off; v[n++] = { { (float)q.x, (float)q.y, (float)q.z }, { (float)gx / HUD_GX, (float)gy / HUD_GY } }; };
                for (int gy = 0; gy < HUD_GY; gy++) for (int gx = 0; gx < HUD_GX; gx++) { if (!used[(size_t)gy * HUD_GX + gx]) continue; put(gx, gy); put(gx + 1, gy); put(gx + 1, gy + 1); put(gx, gy); put(gx + 1, gy + 1); put(gx, gy + 1); }
                ctx->Unmap(vbHud.Get(), 0); return n;
            };
            float mg = playMode ? MorphHudGlow() : 0.f;
            UINT stride = sizeof(HVtx), off = 0; ctx->IASetVertexBuffers(0, 1, vbHud.GetAddressOf(), &stride, &off);
            ctx->PSSetShaderResources(0, 1, &srv);
            for (const ExtrudeSlice& s : slices) {   // the sides: the picture again a little further back each time, solid where it is solid, darker toward the back
                int n = fill(s.offset); if (!n) continue;
                PreviewCB pp = pc; pp.light[0] = std::clamp(p.opacity, 0.f, 1.f); pp.light[1] = 0; pp.light[2] = mg * 1.5f;
                pp.x[0] = s.alphaMin; pp.x[1] = s.shade; pp.x[2] = p.glow ? 1.f : 0.f; pp.x[3] = 1;
                if (p.glow) pp.x[1] = s.shade * std::min(2.f, 16.f / (float)slices.size());   // (glowing: about as much light whatever the number of slices)
                ctx->UpdateSubresource(cbPreview.Get(), 0, nullptr, &pp, 0, 0);
                ctx->OMSetBlendState(p.glow ? bsAdd.Get() : bsPremul.Get(), nullptr, 0xFFFFFFFF);
                ctx->Draw(n, 0);
            }
            int n = fill(frontOff); if (!n) return;
            PreviewCB pp = pc; pp.light[0] = std::clamp(p.opacity, 0.f, 1.f); pp.light[1] = std::clamp(p.bloom, 0.f, 3.f) * (settings.hudGlow ? 1.f : 0.f) + mg * 2.5f; pp.light[2] = mg * 1.5f; ctx->UpdateSubresource(cbPreview.Get(), 0, nullptr, &pp, 0, 0);
            ctx->OMSetBlendState(p.glow ? bsAdd.Get() : bsPremul.Get(), nullptr, 0xFFFFFFFF);
            ctx->Draw(n, 0);
        };
        auto drawGlow = [&] {   // parts that glow behind them: their outlines in one colour (a quarter as big), blurred, laid around them (not over them)
            bool any = false; float spread = 1; for (const CamPart& c : parts) if (c.glow > 0) { any = true; spread = std::max(spread, c.glowSize); }
            if (!any || !psGlowBlur) return;
            ID3D11RenderTargetView* keepR = nullptr; ID3D11DepthStencilView* keepD = nullptr; ctx->OMGetRenderTargets(1, &keepR, &keepD);
            int gw = std::max(16, (int)vpFull.Width / 4), gh = std::max(16, (int)vpFull.Height / 4);
            MakeTarget(glowMask, gw, gh); MakeTarget(glowA, gw, gh); MakeTarget(glowB, gw, gh);
            D3D11_VIEWPORT gv{ 0, 0, (float)gw, (float)gh, 0, 1 }; ctx->RSSetViewports(1, &gv);
            const float clear[4] = { 0, 0, 0, 0 };
            ctx->OMSetRenderTargets(1, glowMask.rtv.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(glowMask.rtv.Get(), clear);
            partState(); ctx->PSSetShader(psFlatPrev.Get(), nullptr, 0); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->PSSetConstantBuffers(7, 1, cbFlat.GetAddressOf());
            for (const CamPart& c : parts) {
                if (c.glow <= 0) continue;
                float col[4] = { ((c.glowColor >> 16) & 255) / 255.f * c.glow, ((c.glowColor >> 8) & 255) / 255.f * c.glow, (c.glowColor & 255) / 255.f * c.glow, 1 };
                ctx->UpdateSubresource(cbFlat.Get(), 0, nullptr, col, 0, 0); drawParts(false, &c);
            }
            // blurred: across, down, and again (wider for a bigger glow)
            ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->VSSetShader(vsBlit.Get(), nullptr, 0); ctx->PSSetShader(psGlowBlur.Get(), nullptr, 0);
            ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf()); ctx->PSSetConstantBuffers(9, 1, cbGlow.GetAddressOf()); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
            ID3D11ShaderResourceView* none = nullptr;
            auto pass = [&](HudTarget& from, HudTarget& to, float dx, float dy) {
                float d[4] = { dx * spread / gw, dy * spread / gh, 0, 0 }; ctx->UpdateSubresource(cbGlow.Get(), 0, nullptr, d, 0, 0);
                ctx->PSSetShaderResources(12, 1, &none); ctx->OMSetRenderTargets(1, to.rtv.GetAddressOf(), nullptr);
                ctx->PSSetShaderResources(12, 1, from.srv.GetAddressOf()); ctx->Draw(3, 0);
            };
            pass(glowMask, glowA, 1.5f, 0); pass(glowA, glowB, 0, 1.5f); pass(glowB, glowA, 3, 0); pass(glowA, glowB, 0, 3);
            // laid onto the picture, around the parts
            ctx->PSSetShaderResources(12, 1, &none); ctx->OMSetRenderTargets(1, &keepR, keepD); ctx->RSSetViewports(1, &vpFull);
            float d[4] = { 0, 0, 2.2f, 0 }; ctx->UpdateSubresource(cbGlow.Get(), 0, nullptr, d, 0, 0);
            ctx->PSSetShader(psGlowComp.Get(), nullptr, 0); ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOff.Get(), 0);
            ID3D11ShaderResourceView* two[2] = { glowB.srv.Get(), glowMask.srv.Get() }; ctx->PSSetShaderResources(12, 2, two); ctx->Draw(3, 0);
            ID3D11ShaderResourceView* none2[2] = {}; ctx->PSSetShaderResources(12, 2, none2);
            if (keepR) keepR->Release(); if (keepD) keepD->Release();
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0);
            ID3D11Buffer* cbs2[3] = { cbFrame.Get(), cbChunk.Get(), cbPreview.Get() }; ctx->VSSetConstantBuffers(0, 3, cbs2); ctx->PSSetConstantBuffers(0, 3, cbs2);
        };
        auto drawPlanes = [&] {   // the farthest first; they do not hide each other, but parts in front of them do
            std::vector<int> order; for (int i = 0; i < (int)hud.planes.size() && i < (int)hudTargets.size(); i++) if (hud.planes[i].visible && hudTargets[i].srv) order.push_back(i);
            std::sort(order.begin(), order.end(), [&](int a, int b) { return hud.planes[a].pos.z > hud.planes[b].pos.z; });
            ctx->IASetInputLayout(layoutHud.Get()); ctx->VSSetShader(vsHud.Get(), nullptr, 0); ctx->PSSetShader(psHud.Get(), nullptr, 0);
            ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf()); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->RSSetState(rsNoCull.Get());
            for (int i : order) drawPlane(hud.planes[i], hudTargets[i].srv.Get());
            if (menuShown && (!editor || menuPreview)) {   // the menu's panes: on top of everything in the helmet, the farthest first
                std::vector<size_t> order; for (size_t i = 0; i < menuPanes.size() && i < menuTargets.size(); i++) if (menuTargets[i].srv) order.push_back(i);
                std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return menuPanes[a].pos.z > menuPanes[b].pos.z; });
                ctx->OMSetDepthStencilState(dsOff.Get(), 0);
                for (size_t i : order) drawPlane(MenuPlaneNow(i), menuTargets[i].srv.Get());
            }
            ID3D11ShaderResourceView* none = nullptr; ctx->PSSetShaderResources(0, 1, &none);
        };
        bool front = weapons.cannonInFront;
        if (editor || litParts) {   // colour: the lower layer first, then a fresh depth for the upper one
            partState();
            if (!front) { drawParts(true); if (ds) ctx->ClearDepthStencilView(ds, D3D11_CLEAR_DEPTH, 1, 0); partState(); drawParts(false); drawGlow(); drawPlanes(); }
            else { drawParts(false); drawGlow(); drawPlanes(); if (ds) ctx->ClearDepthStencilView(ds, D3D11_CLEAR_DEPTH, 1, 0); partState(); drawParts(true); }
        } else {        // Play mode (the parts are already lit in the picture): only depth, so the planes know what is in front of them
            partState(); drawParts(false);
            if (front) { D3D11_VIEWPORT z = vpFull; z.MinDepth = z.MaxDepth = 0; ctx->RSSetViewports(1, &z); drawParts(true); ctx->RSSetViewports(1, &vpFull); }   // the cannon hides the planes
            drawGlow(); drawPlanes();
        }
        ID3D11ShaderResourceView* none[10] = {}; ctx->PSSetShaderResources(0, 10, none);
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
    }

void App::DrawHudPartsLit(const FrameCB& fc, V3 f, V3 r, V3 u, ID3D11ShaderResourceView* const* srvs, ID3D11SamplerState* const* samps) {
        FrameCB hc = fc; XMStoreFloat4x4(&hc.viewProj, view * HudProj((float)rw / std::max(1, rh)) * jitM);   // (PrimeScaler's shift too)
        hc.clipPlane[0] = hc.clipPlane[1] = hc.clipPlane[2] = 0; hc.clipPlane[3] = 1;
        hc.wet2[0] = 0; hc.weather[0] = 0;   // (wet in the rain, yes - but no puddles and drop rings on the arm cannon: costly on every pixel of it, and wrong)
        ctx->UpdateSubresource(cbFrame.Get(), 0, nullptr, &hc, 0, 0);
        ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), dsv.Get());
        D3D11_VIEWPORT v{ 0, 0, (float)rw, (float)rh, 0, 0.002f }; ctx->RSSetViewports(1, &v);
        ctx->RSSetState(rsNoCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 5, srvs); ctx->PSSetSamplers(0, 3, samps);
        ID3D11Buffer* cbs[2] = { cbFrame.Get(), cbChunk.Get() }; ctx->VSSetConstantBuffers(0, 2, cbs); ctx->PSSetConstantBuffers(0, 2, cbs);
        auto W = [&](V3 c) { return r * c.x + u * c.y + f * c.z; };   // camera space -> the world's directions
        {   // the world's lights always fall on the helmet's parts (the nearest ones, glowing blocks around you too), and each HUD plane's own light
            std::vector<LightGpu> hl; for (int k = 0; k < frameLightCount; k++) hl.push_back(frameLights[k]);
            std::sort(hl.begin(), hl.end(), [](const LightGpu& a, const LightGpu& b) { return a.pos[0] * a.pos[0] + a.pos[1] * a.pos[1] + a.pos[2] * a.pos[2] - a.pos[3] * a.pos[3] < b.pos[0] * b.pos[0] + b.pos[1] * b.pos[1] + b.pos[2] * b.pos[2] - b.pos[3] * b.pos[3]; });
            hl.erase(std::remove_if(hl.begin(), hl.end(), [](const LightGpu& a) { double d2 = a.pos[0] * a.pos[0] + a.pos[1] * a.pos[1] + a.pos[2] * a.pos[2], r = a.pos[3] + 4 + std::sqrt(a.ext[0] * a.ext[0] + a.ext[1] * a.ext[1] + a.ext[2] * a.ext[2]); return d2 > r * r; }), hl.end());   // (they sit at your eyes: a light that doesn't reach you adds nothing - every pixel of them went through it anyway)
            if (hl.size() > 12) hl.resize(12);   // the helmet and arm cannon: the 12 lights nearest you are plenty (every one of its pixels goes through all of them)
            if (settings.hudGlow) for (const HudPlane& p : hud.planes) {
                if ((int)hl.size() >= HUDLIGHTS || !p.visible || p.lightUp <= 0) continue;
                V3 col = planeLight(p) * (double)(p.lightUp * 6.f); if (col.x + col.y + col.z < 1e-4) continue;
                V3 at = W(hudSway.apply(planePoint(p, 0.5f, 0.5f), p.sway)); LightGpu g{};
                g.pos[0] = (float)at.x; g.pos[1] = (float)at.y; g.pos[2] = (float)at.z; g.pos[3] = std::max(p.width, p.height) * 1.6f;
                g.col[0] = (float)col.x; g.col[1] = (float)col.y; g.col[2] = (float)col.z; g.col[3] = 0; g.dir[1] = -1; g.dir[3] = -1; g.ext[3] = -1;
                hl.push_back(g);
            }
            Upload(hudLightBuf.Get(), hl.data(), hl.size() * sizeof(LightGpu));
            BindLightBuffers(true); SetClusterMode(false, 0, (int)hl.size());
        }
        std::vector<CamPart> camParts = CameraParts(hudSway, weapPose);
        auto drawParts = [&](int mode) {   // 0: the solid parts' depth only, 1: their colour (only the front-most pixel), 2: the cut-out parts
        for (const CamPart& c : camParts) {
            FrameRef fr = ModelNamed(c.model); if (!fr) continue;
            {   // two slices of depth: the cannon and the helmet never cut into each other
                bool upper = c.cannon == weapons.cannonInFront; D3D11_VIEWPORT sv{ 0, 0, (float)rw, (float)rh, upper ? 0.f : 0.001f, upper ? 0.001f : 0.002f }; ctx->RSSetViewports(1, &sv);
            }
            const ModelGpu& g = c.gpu ? *c.gpu : GpuModel(c.model);
            BindModelTex(g, c.model, c.cannon ? CannonGlow() : 1.f);   // (the arm cannon: its glow animation, the flash of a shot, the charge)
            V3 ax = W(c.ax), ay = W(c.ay), az = W(c.az), base = W(c.base);
            {
                int pass = mode == 2 ? 1 : 0;
                for (auto& part : g.parts) {
                    const GpuChunk& gc = part.second; UINT n = pass == 0 ? gc.nO : gc.nC; if (!n) continue;
                    V3 l{ part.first.x * (double)CS - fr->pivot.x, part.first.y * (double)CS - fr->pivot.y, part.first.z * (double)CS - fr->pivot.z };
                    V3 org = base + ax * l.x + ay * l.y + az * l.z;
                    ChunkCB cc{ { (float)org.x, (float)org.y, (float)org.z, 0 }, { (float)ax.x, (float)ax.y, (float)ax.z, 0 }, { (float)ay.x, (float)ay.y, (float)ay.z, 0 }, { (float)az.x, (float)az.y, (float)az.z, 0 } };
                    ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                    UINT stride = sizeof(Vtx), off = 0;
                    ctx->IASetVertexBuffers(0, 1, pass == 0 ? gc.vbO.GetAddressOf() : gc.vbC.GetAddressOf(), &stride, &off);
                    ctx->IASetIndexBuffer(pass == 0 ? gc.ibO.Get() : gc.ibC.Get(), DXGI_FORMAT_R32_UINT, 0);
                    ctx->DrawIndexed(n, 0, 0);
                }
            }
        }
        };
        // depth first, the cut-out parts too (only their holes): then every pixel of them is lit once, the front-most - the helmet sits at your
        // eyes and its cut-out parts cover much of the screen, layer over layer (each layer was lit in full: over a millisecond)
        ctx->OMSetRenderTargets(0, nullptr, dsv.Get()); ctx->PSSetShader(nullptr, nullptr, 0); drawParts(0);
        ctx->PSSetShader(psCutoutDepth.Get(), nullptr, 0); drawParts(2);
        ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), dsv.Get()); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->PSSetShader(psOpaque.Get(), nullptr, 0); drawParts(1);
        ctx->PSSetShader(psCutout.Get(), nullptr, 0); drawParts(2);
        ctx->OMSetDepthStencilState(dsOn.Get(), 0);
        ID3D11ShaderResourceView* none = nullptr; ctx->PSSetShaderResources(9, 1, &none);
        BindLightBuffers(false); SetClusterMode(true, 0, std::min(frameLightCount, 32));   // the world's own lights again
        D3D11_VIEWPORT full{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &full);
        ctx->UpdateSubresource(cbFrame.Get(), 0, nullptr, &fc, 0, 0); ctx->RSSetState(rsCull.Get());
    }

XMMATRIX App::HudProj(float aspect) const { return XMMatrixPerspectiveFovLH(XMConvertToRadians(hud.fov), aspect, 0.01f, 60.f); }   // its own view angle: the HUD keeps its place whatever the player's field of view

void App::DrawHudInGame(ID3D11RenderTargetView* out) {
        if (!menuShown && ((hud.empty() && weapons.empty()) || !hudListsReady)) return;   // (the pause menu is drawn here too)
        ID3D11DepthStencilView* hd = DisplayDSV();
        ctx->OMSetRenderTargets(1, &out, hd); ctx->ClearDepthStencilView(hd, D3D11_CLEAR_DEPTH, 1.f, 0);
        D3D11_VIEWPORT v{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &v);
        DrawHudScene(HudProj((float)rw / rh), hudSway, false, hd);
    }

void App::RenderHudViews() {
        if (!playerEdOpen || !hudListsReady) return;
        const float bg[4] = { 0.16f, 0.17f, 0.20f, 1 };
        if (hudViewWant.x >= 16 && hudViewWant.y >= 16) {
            int w = (int)hudViewWant.x, h = (int)hudViewWant.y; if (w != hudViewDW || h != hudViewDH) { MakeTarget(hudView, w, h, &hudViewDSV); hudViewDW = w; hudViewDH = h; }
            ctx->OMSetRenderTargets(1, hudView.rtv.GetAddressOf(), hudViewDSV.Get()); ctx->ClearRenderTargetView(hudView.rtv.Get(), bg); ctx->ClearDepthStencilView(hudViewDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
            D3D11_VIEWPORT v{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &v);
            DrawHudScene(hudOrbVP, HudSway{}, true, hudViewDSV.Get());
        }
        if (hudPrevWant.x >= 16 && hudPrevWant.y >= 16) {
            int w = (int)hudPrevWant.x, h = (int)hudPrevWant.y; if (w != hudPrevDW || h != hudPrevDH) { MakeTarget(hudPrev, w, h, &hudPrevDSV); hudPrevDW = w; hudPrevDH = h; }
            ctx->OMSetRenderTargets(1, hudPrev.rtv.GetAddressOf(), hudPrevDSV.Get()); ctx->ClearRenderTargetView(hudPrev.rtv.Get(), bg); ctx->ClearDepthStencilView(hudPrevDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
            D3D11_VIEWPORT v{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &v);
            if (sceneSRV) {   // the world behind it
                ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->RSSetState(rsNoCull.Get()); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
                ctx->VSSetShader(vsBlit.Get(), nullptr, 0); ctx->PSSetShader(psBlit.Get(), nullptr, 0); ctx->PSSetShaderResources(0, 1, sceneSRV.GetAddressOf()); ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf());
                ctx->Draw(3, 0); ID3D11ShaderResourceView* none = nullptr; ctx->PSSetShaderResources(0, 1, &none);
            }
            DrawHudScene(HudProj((float)w / h), previewSway, true, hudPrevDSV.Get());
        }
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

void App::UpdateHudSway(double dt) {
        auto wrapDeg = [](double r) { double d = r * 180 / 3.14159265358979; while (d > 180) d -= 360; while (d < -180) d += 360; return (float)d; };
        if (playMode) {
            float ty = wrapDeg(player.yaw - prevPlayYaw), tp = wrapDeg(player.pitch - prevPlayPitch);
            bool landed = player.onGround && !prevOnGround; float fall = (float)std::max(0.0, -prevVelY);
            float speed = (float)std::sqrt(player.vel.x * player.vel.x + player.vel.z * player.vel.z) * (player.onGround && !paused ? 1.f : 0.f);   // (paused - a pop-up, the menu: standing still)
            hudSway.update(hud.sway, dt, ty, tp, speed, landed, fall);
            weapPose.update(weapons.motion, dt, speed, landed, fall, firedPending); firedPending = 0;
            UpdatePlayerSounds(dt, landed, fall, (prevOnGround && !player.onGround && player.vel.y > 0.5) || player.jumpedOut);; player.jumpedOut = false;   // (jumpedOut: up out of the water; heard once)
        }
        prevPlayYaw = player.yaw; prevPlayPitch = player.pitch; prevVelY = player.vel.y; prevOnGround = player.onGround;
        if (playerEdOpen && !playMode) {
            float ty = wrapDeg(player.yaw - prevEdYaw), tp = wrapDeg(player.pitch - prevEdPitch), speed = 0;
            if (hudWiggle >= 0) {   // a quick look left and right, then still
                double t0 = hudWiggle; hudWiggle += dt;
                auto look = [](double t) { return t < 1.2 ? 35.0 * std::sin(t * 3.14159265358979 / 0.6) * (t < 0.6 ? 1 : 0.6) : 0.0; };
                ty += (float)(look(hudWiggle) - look(t0)); speed = hudWiggle < 1.6 ? 4.3f : 0.f;
                if (hudWiggle > 3) hudWiggle = -1;
            }
            previewSway.update(hud.sway, dt, ty, tp, speed, false, 0);
            previewPose.update(weapons.motion, dt, speed, false, 0, previewFired); previewFired = 0;
        }
        UpdateCannon(dt); UpdateAimCannon(dt);
        if (!playMode) UpdateTimelines(dt, false);   // the editor's preview plays timelines too (sounds, the kick)
        prevEdYaw = player.yaw; prevEdPitch = player.pitch;
    }

V3 App::HudOrbProject(V3 p, ImVec2 o, ImVec2 sz, bool& ok) const {
        XMVECTOR c = XMVector4Transform(XMVectorSet((float)p.x, (float)p.y, (float)p.z, 1), hudOrbVP); float w = XMVectorGetW(c); ok = w > 0.02f;
        return { o.x + (XMVectorGetX(c) / w * 0.5f + 0.5f) * sz.x, o.y + (0.5f - XMVectorGetY(c) / w * 0.5f) * sz.y, w };
    }

std::vector<std::string> App::PartModels() {
        std::vector<std::string> v; for (auto& kv : meshModels) if (!IsBuiltin(kv.first) || kv.first == "@visor-strut" || kv.first == "@arm-cannon") v.push_back(kv.first);
        for (auto& kv : models.models) v.push_back(kv.first);
        std::sort(v.begin(), v.end()); return v;
    }

bool App::HudSelValid() {
        hudPlane = std::clamp(hudPlane, 0, std::max(0, (int)hud.planes.size() - 1)); hudPart = std::clamp(hudPart, 0, std::max(0, (int)hud.parts.size() - 1));
        if (hudSel == 1 && hud.planes.empty()) hudSel = 0;
        if (hudSel == 2 && (hud.planes.empty() || hudEl < 0 || hudEl >= (int)hud.planes[hudPlane].elements.size())) hudSel = hud.planes.empty() ? 0 : 1;
        if (hudSel == 3 && hud.parts.empty()) hudSel = 0;
        return true;
    }

void App::HudDuplicate(bool mirror) {
        if (hudSel == 1) { HudPlane p = hud.planes[hudPlane]; p.name += mirror ? " (mirrored)" : " copy"; if (mirror) mirrorPlane(p); else p.pos.y -= 0.1; hud.planes.insert(hud.planes.begin() + hudPlane + 1, p); hudPlane++; }
        else if (hudSel == 2) { auto& els = hud.planes[hudPlane].elements; HudElement e = els[hudEl]; e.name += mirror ? " (mirrored)" : " copy"; if (mirror) mirrorElement(e); else { e.x += 0.02f; e.y += 0.02f; } els.insert(els.begin() + hudEl + 1, e); hudEl++; }
        else if (hudSel == 3) { HudPart p = hud.parts[hudPart]; p.name += mirror ? " (mirrored)" : " copy"; if (mirror) mirrorPart(p); else p.pos.x += 0.1; hud.parts.insert(hud.parts.begin() + hudPart + 1, p); hudPart++; }
        SaveHud();
    }

void App::HudMirrorInPlace() {
        if (hudSel == 1) mirrorPlane(hud.planes[hudPlane]); else if (hudSel == 2) mirrorElement(hud.planes[hudPlane].elements[hudEl]); else if (hudSel == 3) mirrorPart(hud.parts[hudPart]);
        SaveHud();
    }

void App::HudDelete() {
        if (hudSel == 1) { hud.planes.erase(hud.planes.begin() + hudPlane); hudSel = 0; }
        else if (hudSel == 2) { auto& els = hud.planes[hudPlane].elements; els.erase(els.begin() + hudEl); hudSel = 1; hudEl = -1; }
        else if (hudSel == 3) { hud.parts.erase(hud.parts.begin() + hudPart); hudSel = 0; }
        SaveHud();
    }

void App::HudAddElement(HudKind k) {
        if (hud.planes.empty()) { HudPlane p; p.name = "Visor"; hud.planes.push_back(p); hudPlane = 0; }
        HudElement e; e.kind = k; e.name = std::string(hudKindName(k)) + " " + std::to_string(hud.planes[hudPlane].elements.size() + 1);
        if (k == HudKind::Text) { e.text = "TEXT"; e.textSize = 1; e.h = 0.06f; e.w = 0.25f; }
        if (k == HudKind::Bar) { e.value = HudValue::Health; e.h = 0.025f; e.w = 0.3f; e.segments = 10; }
        if (k == HudKind::Image) { e.color = 0xFFFFFF; e.alpha = 1; e.w = 0.12f; e.h = 0.2f; auto f = HudImageFiles(); if (!f.empty()) e.image = f[0]; }
        if (k == HudKind::Circle) { e.w = 0.1f; e.h = 0.18f; e.filled = false; e.thickness = 3; }
        if (k == HudKind::Minimap) { e.w = 0.18f; e.h = 0.3f; e.alpha = 0.9f; }
        if (k == HudKind::Tanks) { e.w = 0.2f; e.h = 0.05f; e.segments = 7; e.tankRows = 2; }
        if (k == HudKind::Radar) { e.w = 0.12f; e.h = 0.2f; e.alpha = 0.9f; e.mapRange = 30; e.filled = false; e.thickness = 2; }
        hud.planes[hudPlane].elements.push_back(e); hudSel = 2; hudEl = (int)hud.planes[hudPlane].elements.size() - 1; SaveHud();
    }

void App::HudList() {
        float ui = settings.uiScale;
        if (ImGui::Selectable("Sway and view", hudSel == 0)) hudSel = 0;
        ImGui::Spacing(); ImGui::TextDisabled("PLANES (2D)");
        for (int i = 0; i < (int)hud.planes.size(); i++) {
            ImGui::PushID(i); HudPlane& p = hud.planes[i];
            if (!p.visible) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.5f, 1));
            if (ImGui::Selectable(p.name.c_str(), hudSel == 1 && hudPlane == i)) { hudSel = 1; hudPlane = i; }
            if (!p.visible) ImGui::PopStyleColor();
            ImGui::Indent(12 * ui);
            for (int k = 0; k < (int)p.elements.size(); k++) {
                ImGui::PushID(k); const HudElement& e = p.elements[k];
                std::string label = std::string(e.name) + "  (" + hudKindName(e.kind) + ")";
                if (!e.visible) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.5f, 1));
                if (ImGui::Selectable(label.c_str(), hudSel == 2 && hudPlane == i && hudEl == k)) { hudSel = 2; hudPlane = i; hudEl = k; }
                if (!e.visible) ImGui::PopStyleColor();
                ImGui::PopID();
            }
            ImGui::Unindent(12 * ui); ImGui::PopID();
        }
        if (ImGui::SmallButton("+ Plane")) { HudPlane p; p.name = "Plane " + std::to_string(hud.planes.size() + 1); p.elements.clear(); hud.planes.push_back(p); hudSel = 1; hudPlane = (int)hud.planes.size() - 1; SaveHud(); }
        ImGui::SameLine(); if (ImGui::SmallButton("+ Extrusion layer")) { HudPlane p = extrusionLayerPreset(); int k = 2; std::string base = p.name; for (bool clash = true; clash;) { clash = false; for (const HudPlane& q : hud.planes) if (q.name == p.name) { p.name = base + " " + std::to_string(k++); clash = true; break; } } hud.planes.push_back(p); hudSel = 1; hudPlane = (int)hud.planes.size() - 1; SaveHud(); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A plane whose elements and pictures are a little 3D (their alpha is their shape). Any plane can be extruded too: its Extrusion settings.");
        ImGui::SameLine();
        if (ImGui::SmallButton("+ Element")) ImGui::OpenPopup("addel");
        if (ImGui::BeginPopup("addel")) { for (int k = 0; k < (int)HudKind::COUNT; k++) if (ImGui::MenuItem(hudKindName((HudKind)k))) HudAddElement((HudKind)k); ImGui::EndPopup(); }
        ImGui::Spacing(); ImGui::TextDisabled("3D PARTS");
        for (int i = 0; i < (int)hud.parts.size(); i++) {
            ImGui::PushID(1000 + i); const HudPart& p = hud.parts[i];
            std::string label = p.name + (p.mirror ? "  (mirrored)" : "");
            if (ImGui::Selectable(label.c_str(), hudSel == 3 && hudPart == i)) { hudSel = 3; hudPart = i; }
            ImGui::PopID();
        }
        if (ImGui::SmallButton("+ 3D part")) ImGui::OpenPopup("addpart");
        if (ImGui::BeginPopup("addpart")) {
            for (const std::string& n : PartModels()) if (ImGui::MenuItem(n.c_str())) { HudPart p; p.model = n; p.name = n == "@visor-strut" ? "Strut" : n; hud.parts.push_back(p); hudSel = 3; hudPart = (int)hud.parts.size() - 1; SaveHud(); }
            ImGui::Separator(); ImGui::TextDisabled("Import models in the Assets panel (Import...).");
            ImGui::EndPopup();
        }
        ImGui::Separator();
        bool can = hudSel != 0;
        ImGui::BeginDisabled(!can);
        if (FlowButton("Duplicate")) HudDuplicate(false);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Ctrl+D");
        if (FlowButton("Mirror copy")) HudDuplicate(true);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("A copy on the other side, flipped");
        if (FlowButton("Mirror")) HudMirrorInPlace();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Flip this one to the other side");
        if (FlowButton("Delete")) HudDelete();
        ImGui::EndDisabled();
        if (can && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D)) HudDuplicate(false);
    }

bool App::DragV3(const char* label, V3& v, float speed, const char* fmt) {
        float f[3] = { (float)v.x, (float)v.y, (float)v.z }; Prop(label);
        if (ImGui::DragFloat3((std::string("##") + label).c_str(), f, speed, 0, 0, fmt)) { v = { f[0], f[1], f[2] }; return true; } return false;
    }

bool App::VisorMaskEdit(uint8_t& m) {   // which visors show it
        bool ch = false; static const char* n[] = { "Combat", "Scan", "Thermal", "X-Ray" };
        Prop("Shown in visors");
        for (int v = 0; v < VISORS; v++) { bool b = (m >> v) & 1; if (v) ImGui::SameLine(); if (ImGui::Checkbox(n[v], &b)) { m = b ? (uint8_t)(m | (1 << v)) : (uint8_t)(m & ~(1 << v)); ch = true; } }
        return ch;
    }

void App::HudProps() {
        float ui = settings.uiScale; bool ch = false;
        if (hudSel == 0) {
            HudSwaySettings& s = hud.sway;
            ImGui::SeparatorText("Sway");
            Prop("On"); ch |= ImGui::Checkbox("##swon", &s.enabled);
            Prop("Strength"); ch |= ImGui::SliderFloat("##sws", &s.strength, 0, 3, "%.2f");
            Prop("Smoothness"); ch |= ImGui::SliderFloat("##swm", &s.smoothness, 0, 1, "%.2f");
            Prop("Walk bob"); ch |= ImGui::SliderFloat("##swb", &s.bob, 0, 2, "%.2f");
            Prop("Lean when turning"); ch |= ImGui::SliderFloat("##swt", &s.tilt, 0, 2, "%.2f");
            Prop("Landing shake"); ch |= ImGui::SliderFloat("##swl", &s.land, 0, 3, "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("A dip and a shake when you land; the faster you fall, the bigger.");
            Hint("When you turn, the HUD stays behind a little and springs back. Strength: how far. Smoothness: 0 snaps back, 1 floats back slowly. Each plane and part has its own sway amount too (helmet parts usually less than the visor).");
            if (ImGui::Button("Wiggle the preview")) hudWiggle = 0;
            ImGui::SameLine(); if (ImGui::Button("Land!")) previewSway.update(hud.sway, 0, 0, 0, 0, true, 24);
            ImGui::SameLine(); ImGui::TextDisabled("or fly and look around");
            ImGui::SeparatorText("View");
            Prop("HUD view angle"); ch |= ImGui::SliderFloat("##hfov", &hud.fov, 40, 120, "%.0f deg");
            Hint("The HUD is laid out for this view angle and always stays where you put it on the screen, whatever field of view the player picks in the settings.");
        } else if (hudSel == 1) {
            HudPlane& p = hud.planes[hudPlane];
            ImGui::SeparatorText("Plane");
            Prop("Name"); ch |= ImGui::InputText("##pn", &p.name);
            Prop("Shown"); ch |= ImGui::Checkbox("##pv", &p.visible);
            ch |= DragV3("Position", p.pos, 0.01f);
            Hint("x right, y up, z how far in front (blocks). Put it nearer or farther than the 3D parts to go in front of or behind them.");
            { float r[3] = { p.yaw, p.pitch, p.roll }; Prop("Turn"); if (ImGui::DragFloat3("##pr", r, 0.5f, -180, 180, "%.0f deg")) { p.yaw = r[0]; p.pitch = r[1]; p.roll = r[2]; ch = true; } }
            { float s[2] = { p.width, p.height }; Prop("Size"); if (ImGui::DragFloat2("##ps", s, 0.01f, 0.05f, 20, "%.2f")) { p.width = std::max(0.05f, s[0]); p.height = std::max(0.05f, s[1]); ch = true; } }
            if (ImGui::SmallButton("Fill the screen")) { double hh = 2 * p.pos.z * std::tan(XMConvertToRadians(hud.fov) * 0.5); p.height = (float)(hh * 0.94); p.width = (float)(hh * rw / std::max(1, rh) * 0.94); ch = true; }
            Prop("Bend side to side"); ch |= ImGui::SliderFloat("##pbx", &p.bendX, 0, 1, "%.2f");
            Prop("Bend top to bottom"); ch |= ImGui::SliderFloat("##pby", &p.bendY, 0, 1, "%.2f");
            Prop("Sway amount"); ch |= ImGui::SliderFloat("##psw", &p.sway, 0, 2, "%.2f");
            Prop("Opacity"); ch |= ImGui::SliderFloat("##pop", &p.opacity, 0, 1, "%.2f");
            Prop("Glow"); ch |= ImGui::Checkbox("##pgl", &p.glow); ImGui::SameLine(); ImGui::TextDisabled("(adds light, like a visor)");
            Prop("Bloom"); ch |= ImGui::SliderFloat("##pbl", &p.bloom, 0, 2, p.bloom <= 0 ? "none" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("A soft glow around everything drawn on this plane.");
            Prop("Lights the helmet"); ch |= ImGui::SliderFloat("##plu", &p.lightUp, 0, 2, p.lightUp <= 0 ? "no" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Its light falls a little on the 3D parts (helmet, struts, cannon), in its colours.\nBigger and brighter elements give more light. Shows in Play mode.");
            ImGui::SeparatorText("Extrusion (3D)");
            Prop("Extruded"); ch |= ImGui::Checkbox("##pex", &p.extrude);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Everything drawn on this plane - elements, pictures - gets a little depth, as if cut out of a thick sheet.\nWhat is see-through stays flat: a picture's own alpha is its shape.");
            if (p.extrude) {
                Prop("Depth"); ch |= ImGui::SliderFloat("##pexd", &p.extrudeDepth, -0.15f, 0.15f, "%.3f blocks");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("How thick. Above 0 its sides go back, away from you; below 0 the front comes toward you.");
                const char* em[] = { "Solid (all of it, the same depth)", "By alpha (more solid: deeper)" }; Prop("Shape"); ch |= ImGui::Combo("##pexm", &p.extrudeMode, em, 2);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("By alpha: a picture's soft, half see-through parts stay thin and its solid parts stand out the most -\na relief made from the picture's alpha.");
                Prop("Sides"); ch |= ImGui::SliderFloat("##pexs", &p.extrudeShade, 0, 1, p.extrudeShade <= 0.01f ? "black" : p.extrudeShade >= 0.99f ? "as bright as the front" : "%.2f");
                Prop("Smoothness"); ch |= ImGui::SliderInt("##pexl", &p.extrudeLayers, 2, 48, "%d layers");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("The sides are this many copies of the plane, one behind the other. More: smoother sides (a little slower). Deeper planes need more.");
                if (p.glow) Hint("A glowing plane's sides are light too: a lit volume behind what is drawn. Turn Glow off for solid, shaded sides.");
            }
        } else if (hudSel == 2) {
            HudElement& e = hud.planes[hudPlane].elements[hudEl];
            ImGui::SeparatorText(hudKindName(e.kind));
            Prop("Name"); ch |= ImGui::InputText("##en", &e.name);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Event cards show, hide and flash it by this name");
            { int k = (int)e.kind; Prop("Kind");
              if (ImGui::BeginCombo("##ek", hudKindName(e.kind))) { for (int q = 0; q < (int)HudKind::COUNT; q++) if (ImGui::Selectable(hudKindName((HudKind)q), q == k)) { e.kind = (HudKind)q; ch = true; } ImGui::EndCombo(); } }
            Prop("Shown at the start"); ch |= ImGui::Checkbox("##ev", &e.visible);
            Prop("Stays when paused"); ch |= ImGui::Checkbox("##eop", &e.onPause);
            Prop("Stays on the map (M)"); ch |= ImGui::Checkbox("##eom", &e.onMap);
            { Prop("Shows once you have");
              HudElement probe = e; probe.needs.clear(); std::string an = NeedOf(probe);
              std::string cur = e.needs.empty() ? (an.empty() ? "Automatic (always)" : "Automatic (" + an + ")") : e.needs == "*" ? "Always" : e.needs;
              if (ImGui::BeginCombo("##eneed", cur.c_str())) {
                  auto opt = [&](const std::string& label, const std::string& val) { if (ImGui::Selectable(label.c_str(), e.needs == val)) { e.needs = val; ch = true; } };
                  opt(an.empty() ? "Automatic (always)" : "Automatic (" + an + ")", ""); opt("Always", "*");
                  ImGui::Separator(); opt("Missiles", "Missiles"); opt("Power Bombs", "Power Bombs");
                  for (const Beam& b : weapons.beams) if (!b.startsOwned) opt(b.name, b.name);
                  for (const MissileType& t : weapons.missileTypes) if (!t.startsOwned) opt(t.name, t.name);
                  for (const ItemDef& d : items.items) if (d.used && !d.startsOwned) opt(d.name, d.name);
                  ImGui::EndCombo();
              }
              if (ImGui::IsItemHovered()) ImGui::SetTooltip("Hidden until you have it, then it glitches into view.\nAutomatic: missile parts (the missile counter, or \"missile\" in the name) wait for missiles,\npower bomb parts for power bombs."); }
            ch |= VisorMaskEdit(e.visors);
            { float r[4] = { e.x, e.y, e.w, e.h }; Prop("Place and size"); if (ImGui::DragFloat4("##er", r, 0.002f, 0, 1, "%.3f")) { e.x = r[0]; e.y = r[1]; e.w = std::max(0.002f, r[2]); e.h = std::max(0.002f, r[3]); ch = true; } }
            { float c[3] = { ((e.color >> 16) & 255) / 255.f, ((e.color >> 8) & 255) / 255.f, (e.color & 255) / 255.f }; Prop("Colour");
              if (ImGui::ColorEdit3("##ec", c)) { e.color = ((uint32_t)(c[0] * 255 + 0.5f) << 16) | ((uint32_t)(c[1] * 255 + 0.5f) << 8) | (uint32_t)(c[2] * 255 + 0.5f); ch = true; } }
            Prop("See-through"); ch |= ImGui::SliderFloat("##ea", &e.alpha, 0, 1, "%.2f");
            if (e.kind == HudKind::Text) {
                Prop("Text"); ch |= ImGui::InputTextWithHint("##et", "{value}", &e.text);
                Hint("{value} shows the value below, {max} the most it can be.");
                Prop("Letter size"); ch |= ImGui::SliderFloat("##ets", &e.textSize, 0.2f, 2, "%.2f");
                { int a = e.align; const char* an[] = { "Left", "Middle", "Right" }; Prop("Line up"); if (ImGui::Combo("##eal", &a, an, 3)) { e.align = a; ch = true; } }
            }
            if (e.kind == HudKind::Bar) { Prop("Pieces"); ch |= ImGui::SliderInt("##eseg", &e.segments, 1, 20); }
            if (e.kind == HudKind::Tanks) {
                Prop("Per row"); ch |= ImGui::SliderInt("##etpr", &e.segments, 1, 20);
                Prop("Rows"); ch |= ImGui::SliderInt("##etr", &e.tankRows, 1, 8);
                { int sh = e.tankShape; const char* sn[] = { "Squares", "Rounded", "Round" }; Prop("Shape"); if (ImGui::Combo("##ets2", &sh, sn, 3)) { e.tankShape = sh; ch = true; } }
                { int d = e.align == 2 ? 1 : 0; const char* dn[] = { "Left to right", "Right to left" }; Prop("Fills"); if (ImGui::Combo("##etd", &d, dn, 2)) { e.align = d ? 2 : 0; ch = true; } }
                Hint("A box for each Energy Tank the player has (none: nothing shown); the full ones are lit. The bottom row fills first. Pair it with a text showing \"Energy in this tank\".");
            }
            if (e.kind == HudKind::Radar) {
                { int sh = e.radarShape; const char* sn[] = { "Circle", "Arc (in front)", "Bar (all around)" }; Prop("Shape"); if (ImGui::Combo("##ers", &sh, sn, 3)) { e.radarShape = sh; ch = true; } }
                Prop("Reaches"); ch |= ImGui::SliderFloat("##err", &e.mapRange, 8, 120, "%.0f blocks");
                Prop("Sweeping line"); ch |= ImGui::Checkbox("##erw", &e.radarSweep);
                Prop("Filled"); ch |= ImGui::Checkbox("##erf", &e.filled);
                Prop("Line"); ch |= ImGui::SliderFloat("##erl", &e.thickness, 1, 8, "%.0f px");
                Prop("Enemy comes near"); ch |= SoundEdit("##ersnd", e.radarSound, false);
                Hint("Enemies near you as dots (their burst colour), straight ahead is always up. A small arrow: far above or below you. Bosses get a ring. Each enemy can be left off it (Enemies: \"Shows on the radar\"). Circle: all around you. Arc: only what is in front. Bar: all around, left to right like a compass.");
            }
            if (e.kind == HudKind::Minimap) {
                Prop("Shows around you"); ch |= ImGui::SliderFloat("##emr", &e.mapRange, 6, 80, "%.0f blocks");
                Prop("Looks down"); ch |= ImGui::SliderFloat("##emt", &e.mapTilt, 10, 90, "%.0f deg");
                Prop("Turns with you"); ch |= ImGui::Checkbox("##emtu", &e.mapTurns);
                Hint("The map (M) around you, see-through: blue what you have seen, orange what a Map Station showed you but you have not visited yet. Turning: you always point up. Not turning: north is up.");
            }
            if (e.kind == HudKind::Panel || e.kind == HudKind::Circle) {
                Prop("Filled"); ch |= ImGui::Checkbox("##ef", &e.filled);
                if (!e.filled) { Prop("Line"); ch |= ImGui::SliderFloat("##eth", &e.thickness, 1, 16, "%.0f px"); }
            }
            if (e.kind == HudKind::Image) {
                Prop("Picture");
                if (ImGui::BeginCombo("##eim", e.image.empty() ? "(none)" : e.image.c_str())) {
                    for (const std::string& f : HudImageFiles()) if (ImGui::Selectable(f.c_str(), e.image == f)) { e.image = f; ch = true; }
                    ImGui::EndCombo();
                }
                if (ImGui::SmallButton("Import pictures...")) {
                    std::error_code ec; fs::create_directories(fs::u8path(projectDir + "/hud"), ec); int n = 0;
                    for (const std::string& f : PickImages()) { fs::path s = fs::u8path(f); fs::copy_file(s, fs::u8path(projectDir + "/hud/" + s.filename().u8string()), fs::copy_options::overwrite_existing, ec); if (!ec) { n++; e.image = s.filename().u8string(); hudImages.erase(e.image); } }
                    if (n) { Toast(std::to_string(n) + " picture(s) added to the HUD folder"); ch = true; }
                }
            }
            if (e.kind == HudKind::Bar || e.kind == HudKind::Text) {
                int v = (int)e.value; Prop("Shows");
                if (ImGui::BeginCombo("##evl", hudValueName(e.value))) { for (int q = 0; q < (int)HudValue::COUNT; q++) if (ImGui::Selectable(hudValueName((HudValue)q), q == v)) { e.value = (HudValue)q; ch = true; } ImGui::EndCombo(); }
                if (e.value == HudValue::Counter || e.value == HudValue::Key) { Prop(e.value == HudValue::Key ? "Key" : "Counter"); ch |= ImGui::InputTextWithHint("##evn", e.value == HudValue::Key ? "Red key" : "Missile", &e.valueName); }
                if (e.value == HudValue::Counter) {
                    int fm = e.fullAtMost ? 1 : 0; const char* fn2[] = { "This number", "The most it can hold" }; Prop("Full at"); if (ImGui::Combo("##efm", &fm, fn2, 2)) { e.fullAtMost = fm != 0; ch = true; }
                    if (!e.fullAtMost) { Prop("... number"); ch |= ImGui::DragFloat("##emx", &e.max, 1, 1, 100000, "%.0f"); }
                    else Hint("Grows as the player finds expansions (Missiles, Power Bombs). {max} in a text shows it too. Other counters: full at the number below.");
                    if (e.fullAtMost) { Prop("... otherwise"); ch |= ImGui::DragFloat("##emx2", &e.max, 1, 1, 100000, "%.0f"); }
                }
                if (e.value == HudValue::None) { Prop("Full at"); ch |= ImGui::DragFloat("##emx", &e.max, 1, 1, 100000, "%.0f"); }
                if (e.value == HudValue::Health) Hint("Full at the player's most health (Game settings), Energy Tanks included.");
                if (e.value == HudValue::TankEnergy) Hint("Like Metroid's ENERGY 76: the energy in the tank being used now (full tanks are shown by an Energy tanks element).");
            }
            Hint("Drag it in the layout below the preview. Event cards can show, hide or flash \"%s\".", e.name.c_str());
        } else if (hudSel == 3) {
            HudPart& p = hud.parts[hudPart];
            ImGui::SeparatorText("3D part");
            Prop("Name"); ch |= ImGui::InputText("##qn", &p.name);
            Prop("Model");
            if (ImGui::BeginCombo("##qm", p.model.empty() ? "(none)" : p.model.c_str())) { for (const std::string& n : PartModels()) if (ImGui::Selectable(n.c_str(), p.model == n)) { p.model = n; ch = true; } ImGui::EndCombo(); }
            ModelMaterialUI(p.model);
            Prop("Shown"); ch |= ImGui::Checkbox("##qv", &p.visible);
            Prop("Stays when paused"); ch |= ImGui::Checkbox("##qop", &p.onPause);
            Prop("Stays on the map (M)"); ch |= ImGui::Checkbox("##qom", &p.onMap);
            ch |= VisorMaskEdit(p.visors);
            ch |= DragV3("Position", p.pos, 0.005f, "%.3f");
            { float r[3] = { p.yaw, p.pitch, p.roll }; Prop("Turn"); if (ImGui::DragFloat3("##qr", r, 0.5f, -180, 180, "%.0f deg")) { p.yaw = r[0]; p.pitch = r[1]; p.roll = r[2]; ch = true; } }
            { float s = (float)p.scale; Prop("Size"); if (ImGui::DragFloat("##qs", &s, 0.005f, 0.005f, 20, "x %.3f")) { p.scale = std::max(0.005f, s); ch = true; } }
            Prop("Mirrored"); ch |= ImGui::Checkbox("##qmi", &p.mirror);
            Prop("Sway amount"); ch |= ImGui::SliderFloat("##qsw", &p.sway, 0, 2, "%.2f");
            Prop("Glow behind it"); ch |= ImGui::SliderFloat("##qgl", &p.glow, 0, 2, p.glow <= 0 ? "none" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("A soft glow right behind the part: it shows around its outline, like a border of light.");
            if (p.glow > 0) { Prop("  colour"); ch |= ColorU32("##qgc", p.glowColor); Prop("  spreads"); ch |= ImGui::SliderFloat("##qgs", &p.glowSize, 0.3f, 4, "x %.2f"); }
            Hint("Camera space: x right, y up, z forward, in blocks. The camera is at 0, 0, 0.");
        }
        if (ch) SaveHud();
    }

void App::HudLayoutCanvas(ImVec2 size) {
        if (hud.planes.empty() || hudSel < 1 || hudSel > 2) { ImGui::Dummy(size); ImVec2 a = ImGui::GetItemRectMin(); ImGui::GetWindowDrawList()->AddText(ImVec2(a.x + 8, a.y + 8), IM_COL32(170, 170, 180, 200), "Pick a plane or an element to lay it out here."); return; }
        HudPlane& p = hud.planes[hudPlane]; float asp = p.width / std::max(0.01f, p.height);
        ImVec2 cs(size.x, size.x / asp); if (cs.y > size.y) cs = ImVec2(size.y * asp, size.y);
        ImVec2 o = ImGui::GetCursorScreenPos(); o.x += (size.x - cs.x) * 0.5f;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(o, ImVec2(o.x + cs.x, o.y + cs.y), IM_COL32(18, 24, 32, 255));
        if (hudPlane < (int)hudTargets.size() && hudTargets[hudPlane].srv) {   // the picture is premultiplied: draw it with the matching blend
            dl->AddCallback([](const ImDrawList*, const ImDrawCmd* c) { App* a = (App*)c->UserCallbackData; a->ctx->OMSetBlendState(a->bsPremul.Get(), nullptr, 0xFFFFFFFF); }, this);
            dl->AddImage((ImTextureID)(intptr_t)hudTargets[hudPlane].srv.Get(), o, ImVec2(o.x + cs.x, o.y + cs.y));
            dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        }
        dl->AddRect(o, ImVec2(o.x + cs.x, o.y + cs.y), IM_COL32(120, 130, 150, 160));
        ImGui::SetCursorScreenPos(o); ImGui::InvisibleButton("layout", cs);
        ImGuiIO& io = ImGui::GetIO(); ImVec2 m((io.MousePos.x - o.x) / cs.x, (io.MousePos.y - o.y) / cs.y);
        auto rectOf = [&](const HudElement& e) { return std::make_pair(ImVec2(o.x + e.x * cs.x, o.y + e.y * cs.y), ImVec2(o.x + (e.x + e.w) * cs.x, o.y + (e.y + e.h) * cs.y)); };
        for (int k = 0; k < (int)p.elements.size(); k++) { auto r = rectOf(p.elements[k]); bool s = hudSel == 2 && hudEl == k; dl->AddRect(r.first, r.second, s ? IM_COL32(255, 210, 80, 255) : IM_COL32(255, 255, 255, 50), 0, s ? 2.f : 1.f, 0);
            if (s) dl->AddRectFilled(ImVec2(r.second.x - 5, r.second.y - 5), ImVec2(r.second.x + 5, r.second.y + 5), IM_COL32(255, 210, 80, 255)); }
        if (ImGui::IsItemClicked()) {
            hudDrag = 0;
            if (hudSel == 2) { auto r = rectOf(p.elements[hudEl]); if (std::fabs(io.MousePos.x - r.second.x) < 8 && std::fabs(io.MousePos.y - r.second.y) < 8) hudDrag = 2; }
            if (!hudDrag) {
                int hit = -1; for (int k = (int)p.elements.size() - 1; k >= 0; k--) { const HudElement& e = p.elements[k]; if (m.x >= e.x && m.x <= e.x + e.w && m.y >= e.y && m.y <= e.y + e.h) { hit = k; break; } }
                if (hit >= 0) { hudSel = 2; hudEl = hit; hudDrag = 1; } else { hudSel = 1; }
            }
            if (hudDrag) { hudDragMouse = io.MousePos; hudDragFrom = p.elements[hudEl]; }
        }
        if (hudDrag && ImGui::IsItemActive() && hudSel == 2) {
            HudElement& e = p.elements[hudEl]; float dx = (io.MousePos.x - hudDragMouse.x) / cs.x, dy = (io.MousePos.y - hudDragMouse.y) / cs.y;
            auto snap = [&](float v) { return io.KeyShift ? std::round(v * 100) / 100 : v; };
            if (hudDrag == 1) { e.x = snap(hudDragFrom.x + dx); e.y = snap(hudDragFrom.y + dy); }
            else { e.w = std::max(0.005f, snap(hudDragFrom.w + dx)); e.h = std::max(0.005f, snap(hudDragFrom.h + dy)); }
        }
        if (hudDrag && !ImGui::IsItemActive()) { hudDrag = 0; SaveHud(); }
    }

void App::PlayerEditor() {
        if (!playerEdOpen) return;
        float ui = settings.uiScale;
        const ImGuiViewport* mv = ImGui::GetMainViewport();
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.92f, mv->WorkSize.y * 0.9f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (focusPlayerEd) { ImGui::SetNextWindowFocus(); focusPlayerEd = false; }
        hudViewWant = hudPrevWant = weapWant = ImVec2(0, 0);
        if (!ImGui::Begin("Player editor", &playerEdOpen)) { ImGui::End(); return; }
        if (ImGui::BeginTabBar("player")) {
            if (ImGui::BeginTabItem("HUD")) {
                if (hud.empty()) {
                    ImGui::Spacing(); Hint("Your HUD: flat pictures (energy, missiles, text, images...) on planes in front of the camera, which can bend like a visor, and 3D models fixed to the camera (your helmet). Everything sways behind the camera when you turn, like in Metroid Prime.");
                    if (ImGui::Button("Start with the example visor")) { hud = defaultHud(); hudSel = 1; hudPlane = 0; SaveHud(); }
                    ImGui::SameLine(); if (ImGui::Button("Start empty (one plane)")) { HudPlane p; p.elements.clear(); hud.planes.push_back(p); hudSel = 1; hudPlane = 0; SaveHud(); }
                } else {
                    HudSelValid();
                    float listW = 230 * ui, propW = 330 * ui, sp = ImGui::GetStyle().ItemSpacing.x;
                    ImGui::BeginChild("hudlist", ImVec2(listW, 0), ImGuiChildFlags_Borders); HudList(); ImGui::EndChild();
                    ImGui::SameLine();
                    float midW = std::max(200.f, ImGui::GetContentRegionAvail().x - propW - sp), midH = ImGui::GetContentRegionAvail().y;
                    ImGui::BeginChild("hudmid", ImVec2(midW, midH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
                    {   // around the camera
                        ImVec2 isz(midW, std::floor(midH * 0.52f)); hudViewWant = isz;
                        ImVec2 o = ImGui::GetCursorScreenPos();
                        if (hudView.srv) ImGui::Image((ImTextureID)(intptr_t)hudView.srv.Get(), isz); else ImGui::Dummy(isz);
                        ImGui::SetCursorScreenPos(o); ImGui::InvisibleButton("orbit", isz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
                        ImGuiIO& io = ImGui::GetIO();
                        if (ImGui::IsItemActive() && (std::fabs(io.MouseDelta.x) + std::fabs(io.MouseDelta.y) > 0)) { hudOrbYaw += io.MouseDelta.x * 0.01f; hudOrbPitch = std::clamp(hudOrbPitch + io.MouseDelta.y * 0.01f, -1.4f, 1.4f); }
                        if (ImGui::IsItemHovered() && io.MouseWheel != 0) hudOrbDist = std::clamp(hudOrbDist * (io.MouseWheel > 0 ? 0.88f : 1.14f), 0.4f, 30.f);
                        V3 target{ 0, 0, 0.7 };
                        hudOrbEye = { target.x + std::sin(hudOrbYaw) * std::cos(hudOrbPitch) * hudOrbDist, target.y + std::sin(hudOrbPitch) * hudOrbDist, target.z - std::cos(hudOrbYaw) * std::cos(hudOrbPitch) * hudOrbDist };
                        hudOrbVP = XMMatrixLookAtLH(XMVectorSet((float)hudOrbEye.x, (float)hudOrbEye.y, (float)hudOrbEye.z, 1), XMVectorSet((float)target.x, (float)target.y, (float)target.z, 1), XMVectorSet(0, 1, 0, 0))
                                 * XMMatrixPerspectiveFovLH(XMConvertToRadians(45), isz.x / isz.y, 0.02f, 200);
                        ImDrawList* dl = ImGui::GetWindowDrawList(); dl->PushClipRect(o, ImVec2(o.x + isz.x, o.y + isz.y), true);
                        auto L = [&](V3 a, V3 b, ImU32 c, float t = 1.f) { bool ka, kb; V3 p = HudOrbProject(a, o, isz, ka), q = HudOrbProject(b, o, isz, kb); if (ka && kb) dl->AddLine(ImVec2((float)p.x, (float)p.y), ImVec2((float)q.x, (float)q.y), c, t); };
                        // the camera: a little body and what it sees (out to 1.6 blocks)
                        double th = std::tan(XMConvertToRadians(hud.fov) * 0.5), asp = (double)rw / std::max(1, rh);
                        for (double z : { 1.0, 1.6 }) { V3 c[4] = { { -th * asp * z, th * z, z }, { th * asp * z, th * z, z }, { th * asp * z, -th * z, z }, { -th * asp * z, -th * z, z } };
                            for (int k = 0; k < 4; k++) { L(c[k], c[(k + 1) & 3], IM_COL32(255, 255, 255, z == 1.0 ? 90 : 50)); if (z > 1.5) L({ 0, 0, 0 }, c[k], IM_COL32(255, 255, 255, 50)); } }
                        L({ -0.08, -0.06, -0.12 }, { 0.08, -0.06, -0.12 }, IM_COL32(255, 200, 120, 200), 2); L({ 0.08, -0.06, -0.12 }, { 0.08, 0.06, -0.12 }, IM_COL32(255, 200, 120, 200), 2);
                        L({ 0.08, 0.06, -0.12 }, { -0.08, 0.06, -0.12 }, IM_COL32(255, 200, 120, 200), 2); L({ -0.08, 0.06, -0.12 }, { -0.08, -0.06, -0.12 }, IM_COL32(255, 200, 120, 200), 2);
                        { bool k; V3 p = HudOrbProject({ 0, 0.1, -0.12 }, o, isz, k); if (k) dl->AddText(ImVec2((float)p.x - 20, (float)p.y - 16), IM_COL32(255, 200, 120, 230), "Camera"); }
                        // what is picked
                        if (hudSel == 1 || hudSel == 2) {
                            const HudPlane& p = hud.planes[hudPlane]; float u0 = 0, v0 = 0, u1 = 1, v1 = 1; ImU32 c = IM_COL32(120, 200, 255, 220);
                            if (hudSel == 2) { const HudElement& e = p.elements[hudEl]; u0 = e.x; v0 = e.y; u1 = e.x + e.w; v1 = e.y + e.h; c = IM_COL32(255, 210, 80, 255); }
                            for (int k = 0; k < 24; k++) { float a = k / 24.f, b = (k + 1) / 24.f;
                                L(planePoint(p, u0 + (u1 - u0) * a, v0), planePoint(p, u0 + (u1 - u0) * b, v0), c, 2); L(planePoint(p, u0 + (u1 - u0) * a, v1), planePoint(p, u0 + (u1 - u0) * b, v1), c, 2);
                                L(planePoint(p, u0, v0 + (v1 - v0) * a), planePoint(p, u0, v0 + (v1 - v0) * b), c, 2); L(planePoint(p, u1, v0 + (v1 - v0) * a), planePoint(p, u1, v0 + (v1 - v0) * b), c, 2); }
                        }
                        if (hudSel == 3) { const HudPart& p = hud.parts[hudPart]; V3 ax, ay, az; partAxes(p, ax, ay, az); double s = 1.0 / std::max(1e-6, p.scale) * 0.15;
                            L(p.pos, p.pos + ax * s, IM_COL32(255, 90, 90, 255), 2); L(p.pos, p.pos + ay * s, IM_COL32(90, 255, 90, 255), 2); L(p.pos, p.pos + az * s, IM_COL32(90, 150, 255, 255), 2); }
                        // click (not drag): pick the nearest plane middle or part
                        if (ImGui::IsItemDeactivated() && std::fabs(io.MouseDragMaxDistanceSqr[0]) < 16) {
                            float best = 40 * 40 * ui * ui; int kind = 0, idx = -1;
                            for (int i = 0; i < (int)hud.planes.size(); i++) { bool k; V3 s = HudOrbProject(planePoint(hud.planes[i], 0.5f, 0.5f), o, isz, k); float d = (float)((s.x - io.MousePos.x) * (s.x - io.MousePos.x) + (s.y - io.MousePos.y) * (s.y - io.MousePos.y)); if (k && d < best) { best = d; kind = 1; idx = i; } }
                            for (int i = 0; i < (int)hud.parts.size(); i++) { bool k; V3 s = HudOrbProject(hud.parts[i].pos, o, isz, k); float d = (float)((s.x - io.MousePos.x) * (s.x - io.MousePos.x) + (s.y - io.MousePos.y) * (s.y - io.MousePos.y)); if (k && d < best) { best = d; kind = 3; idx = i; } }
                            if (kind == 1) { hudSel = 1; hudPlane = idx; } else if (kind == 3) { hudSel = 3; hudPart = idx; }
                        }
                        dl->AddText(ImVec2(o.x + 8, o.y + 6), IM_COL32(200, 200, 210, 200), "Around the camera: drag to turn, wheel to zoom, click a plane or part to pick it");
                        dl->PopClipRect();
                    }
                    {   // through the camera, and the plane laid out flat
                        float rowH = ImGui::GetContentRegionAvail().y - ImGui::GetTextLineHeightWithSpacing(), half = (midW - sp) * 0.5f;
                        float asp = (float)rw / std::max(1, rh); ImVec2 psz(half, half / asp); if (psz.y > rowH) psz = ImVec2(rowH * asp, rowH);
                        ImGui::TextDisabled("Camera preview"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("The world as the editor camera sees it, with the HUD. Fly and look around to see the sway."); ImGui::SameLine(half + sp); ImGui::TextDisabled("Layout (Shift: snap)");
                        ImVec2 o = ImGui::GetCursorScreenPos(); hudPrevWant = ImVec2(std::floor(psz.x), std::floor(psz.y));
                        if (hudPrev.srv) ImGui::Image((ImTextureID)(intptr_t)hudPrev.srv.Get(), psz); else ImGui::Dummy(psz);
                        ImGui::SetCursorScreenPos(ImVec2(o.x + half + sp, o.y));
                        HudLayoutCanvas(ImVec2(half, rowH));
                    }
                    ImGui::EndChild();
                    ImGui::SameLine();
                    ImGui::BeginChild("hudprops", ImVec2(0, 0), ImGuiChildFlags_Borders); HudProps(); ImGui::EndChild();
                }
                ImGui::EndTabItem();
            }
            playerTabWeapons = false;
            if (ImGui::BeginTabItem("Weapons", nullptr, selectWeaponsTab ? ImGuiTabItemFlags_SetSelected : 0)) { playerTabWeapons = true; WeaponsTab(); ImGui::EndTabItem(); }
            selectWeaponsTab = false;
            if (ImGui::BeginTabItem("Sounds", nullptr, selectSoundsTab ? ImGuiTabItemFlags_SetSelected : 0)) { SoundsTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Soundtrack")) { SoundtrackTab(); ImGui::EndTabItem(); }
            selectSoundsTab = false;
            if (ImGui::BeginTabItem("Surfaces")) { SurfacesTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Body and movement", nullptr, selectBodyTab ? ImGuiTabItemFlags_SetSelected : 0)) { ImGui::BeginChild("body"); BodyTab(); ImGui::EndChild(); ImGui::EndTabItem(); }
            selectBodyTab = false;
            if (ImGui::BeginTabItem("Items", nullptr, selectItemsTab ? ImGuiTabItemFlags_SetSelected : 0)) { ImGui::BeginChild("items"); ItemsTab(); ImGui::EndChild(); ImGui::EndTabItem(); }
            selectItemsTab = false;
            if (ImGui::BeginTabItem("Menu", nullptr, selectMenuTab ? ImGuiTabItemFlags_SetSelected : 0)) { MenuTab(); ImGui::EndTabItem(); }
            selectMenuTab = false;
            if (ImGui::BeginTabItem("Visors", nullptr, selectVisorsTab ? ImGuiTabItemFlags_SetSelected : 0)) { VisorsTab(); ImGui::EndTabItem(); }
            selectVisorsTab = false;
            if (ImGui::BeginTabItem("Enemies", nullptr, selectEnemiesTab ? ImGuiTabItemFlags_SetSelected : 0)) { EnemiesTab(); ImGui::EndTabItem(); }
            selectEnemiesTab = false;
            if (ImGui::BeginTabItem("Bosses", nullptr, selectBossesTab ? ImGuiTabItemFlags_SetSelected : 0)) { BossesTab(); ImGui::EndTabItem(); }
            selectBossesTab = false;
            ImGui::EndTabBar();
        }
        ImGui::End();
    }

void App::BodyTab() {
        PlayerRules& r = game.player; bool ch = false;
        auto sl = [&](const char* l, float* v, float a, float b, const char* f) { Prop(l); ImGui::PushID(l); ch |= ImGui::SliderFloat("##v", v, a, b, f); ImGui::PopID(); };
        ImGui::SeparatorText("Body");
        float hb = r.height; sl("Height", &r.height, 0.3f, 6, "%.2f blocks");
        if (r.height != hb && hb > 0) r.eyeHeight = std::min(r.height - 0.05f, r.eyeHeight * r.height / hb);   // the eyes stay at the same place on the body
        sl("Width", &r.width, 0.2f, 4, "%.2f blocks");
        sl("Eye height", &r.eyeHeight, 0.1f, std::max(0.15f, r.height - 0.02f), "%.2f blocks");
        sl("Steps up by itself", &r.stepHeight, 0, 2, "%.2f blocks");
        Hint("Fits through gaps at least %.2f wide and %.2f tall.", r.width, r.height);
        ImGui::SeparatorText("Moving");
        sl("Walk speed", &r.walkSpeed, 1, 15, "%.1f blocks/s");
        Prop("Can sprint (Ctrl)"); ch |= ImGui::Checkbox("##sprint", &r.canSprint);
        if (r.canSprint) sl("Sprint speed", &r.sprintSpeed, 1, 25, "%.1f blocks/s");
        sl("Gets up to speed in", &r.accelTime, 0, 1, "%.2f s");
        sl("Stops in", &r.stopTime, 0, 1, "%.2f s");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How long Samus takes to stop when you let go (0: at once). A little makes her feel heavy and smooth.");
        sl("Steering in the air", &r.airControl, 0, 1, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("1: steer and stop in the air as on the ground. Lower: jumps keep their momentum (Metroid Prime keeps quite a lot).");
        sl("Jump height", &r.jumpHeight, 0.3f, 8, "%.2f blocks");
        sl("Gravity", &r.gravity, 4, 80, "%.0f");
        Hint("Items change some of this while playing (Hi-Jump Boots, Space Jump, Speed Booster, the Gravity Suit...): Items tab.");
        ImGui::SeparatorText("Morph Ball (C)");
        sl("Size", &r.ballSize, 0.2f, 3, "%.2f blocks");
        sl("Rolling speed", &r.ballSpeed, 1, 20, "%.1f blocks/s");
        sl("Boost Ball: between boosts", &r.bbCool, 0, 3, "%.2f s");
        sl("Boost Ball: speed lasts", &r.bbFade, 0.2f, 4, "about %.1f s");
        Hint("Boost Ball (an item): rolled up, hold Sprint to charge, let go to boost. Its strength, charge time and damage: Items tab.\nBoosted up a ramp it flies off the top; up a steep wall it rides up and rolls back out (half-pipes).");
        sl("Morph effect", &r.morphFx, 0, 2, r.morphFx <= 0 ? "none" : "%.2f");
        if (r.morphFx > 0) {
            float c[3] = { ((r.morphColor >> 16) & 255) / 255.f, ((r.morphColor >> 8) & 255) / 255.f, (r.morphColor & 255) / 255.f }; Prop("... colour");
            if (ImGui::ColorEdit3("##mfc", c, ImGuiColorEditFlags_NoInputs)) { r.morphColor = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); ch = true; }
            Prop("... the HUD too"); ch |= ImGui::Checkbox("##mfh", &r.morphHudFx);
            Hint("Morphing: an energy shell collapses onto the ball (or bursts from it), sparks, a flash of light; the HUD flares up and its energy sparks away. Standing up next to a wall or a step: you are pushed to where you fit.");
        }
        Prop("Model");
        if (ImGui::BeginCombo("##bm", r.ballModel.c_str())) {
            if (ImGui::Selectable("@morph-ball (built in)", r.ballModel == "@morph-ball")) { r.ballModel = "@morph-ball"; ch = true; }
            for (const std::string& n : PartModels()) if (ImGui::Selectable(n.c_str(), r.ballModel == n)) { r.ballModel = n; ch = true; }
            ImGui::EndCombo();
        }
        ModelMaterialUI(r.ballModel.empty() ? std::string("@morph-ball") : r.ballModel);
        if (ImGui::TreeNode("How it rolls (3D editor)")) { ch |= BallEditorUI(r); ImGui::TreePop(); }
        Hint("Whether you have it (and the Bombs, Spring Ball, Power Bombs...): Items tab.");
        ImGui::SeparatorText("Her body (first person)");
        Prop("Model"); if (ImGui::BeginCombo("##bdm", r.bodyModel.empty() ? "(none)" : r.bodyModel.c_str())) {
            if (ImGui::Selectable("(none)", r.bodyModel.empty())) { r.bodyModel.clear(); ch = true; }
            for (auto& kv : meshModels) if (!IsBuiltin(kv.first) && !kv.second.parts.empty() && ImGui::Selectable(kv.first.c_str(), r.bodyModel == kv.first)) { r.bodyModel = kv.first; ch = true; }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("An imported model with moving parts (legs, torso, arms, head). Looking down you see her legs and torso;\nher shadow and mirrors (shiny floors' planar reflections, water) show all of her.");
        if (!r.bodyModel.empty()) {
            GpuModel(r.bodyModel); auto mi = meshModels.find(r.bodyModel);
            sl("Size", &r.bodyScale, 0, 3, r.bodyScale <= 0 ? "as tall as the player" : "%.2f");
            sl("Behind the eye", &r.bodyBack, 0, 0.6f, "%.2f blocks");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pushed back a little, so the camera is never inside her chest - and you still see her feet.");
            sl("Faces", &r.bodyTurn, -180, 180, "%.0f degrees");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("180 for a model whose front is its own -z (as most imported characters).");
            if (mi != meshModels.end()) {
                const MeshModel& m = mi->second;
                if (ImGui::TreeNode("Parts the camera leaves out")) {
                    bool autoPick = r.bodyHide.empty(); if (ImGui::Checkbox("By their names (head, shoulders, arms, hands, cannon)", &autoPick)) {
                        r.bodyHide.clear(); if (!autoPick) for (const MeshPart& p : m.parts) if (bodyPartAutoHidden(p.name)) r.bodyHide.push_back(p.name);
                        if (!autoPick && r.bodyHide.empty() && !m.parts.empty()) r.bodyHide.push_back(m.parts[0].name);
                        ch = true;
                    }
                    std::vector<bool> h = bodyHiddenParts(m, r.bodyHide);
                    for (size_t i = 0; i < m.parts.size(); i++) {
                        bool own = autoPick ? bodyPartAutoHidden(m.parts[i].name) : std::find(r.bodyHide.begin(), r.bodyHide.end(), m.parts[i].name) != r.bodyHide.end();
                        bool v = own; ImGui::BeginDisabled(autoPick);
                        if (ImGui::Checkbox((m.parts[i].name + "##bh" + std::to_string(i)).c_str(), &v)) {
                            if (v) r.bodyHide.push_back(m.parts[i].name); else r.bodyHide.erase(std::remove(r.bodyHide.begin(), r.bodyHide.end(), m.parts[i].name), r.bodyHide.end());
                            ch = true;
                        }
                        ImGui::EndDisabled();
                        if (h[i] && !own) { ImGui::SameLine(); ImGui::TextDisabled("(on a hidden part)"); }
                    }
                    ImGui::TreePop();
                }
                if (ImGui::TreeNode("Animations")) {
                    const char* what[6] = { "Standing", "Walking", "Running", "Falling", "Landing", "Looking around (now and then)" };
                    for (int i = 0; i < 6; i++) {
                        Prop(what[i]); ImGui::PushID(9100 + i);
                        if (ImGui::BeginCombo("##bc", r.bodyClips[i].empty() ? "(none)" : r.bodyClips[i].c_str())) {
                            if (ImGui::Selectable("(none)", r.bodyClips[i].empty())) { r.bodyClips[i].clear(); ch = true; }
                            for (const AnimClip& c : m.clips) if (ImGui::Selectable(c.name.c_str(), r.bodyClips[i] == c.name)) { r.bodyClips[i] = c.name; ch = true; }
                            ImGui::EndCombo();
                        }
                        ImGui::PopID();
                    }
                    Hint("Walking and running play faster or slower with her speed (backwards when she walks back). The jump (legs tucked going up) and morphing in and out (curling up into the ball) are made here from her parts - no animation needed.");
                    ImGui::TreePop();
                }
            }
        }
        ImGui::SeparatorText("Health and dying");
        sl("Health", &r.maxHealth, 1, 500, "%.0f");
        sl("Lava damage", &r.lavaDamage, 0, 200, "%.0f per second");
        sl("Fall damage", &r.fallDamage, 0, 50, r.fallDamage <= 0 ? "off" : "%.0f per block (after 4)");
        sl("Death below height", &r.voidDepth, -512, 0, "y = %.0f");
        sl("Respawn after", &r.respawnDelay, 0, 10, "%.1f s");
        sl("Bounced shots hurt you", &r.bounceDamage, 0, 2, r.bounceDamage <= 0 ? "never" : "%.2f x their damage");
        Prop("Quick save from the pause menu"); ch |= ImGui::Checkbox("##qsave", &r.quickSave);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: the pause menu's Quick save saves anywhere.\nOff: only Save Stations save (like Prime); the button is greyed out.");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A door that needs another weapon sends the shot back; if it hits you, this much of its damage.\nOnce a door is opened with the right weapon, any shot opens it from then on (saved).");
        ImGui::SeparatorText("The death sequence");
        Prop("Death sequence"); ch |= ImGui::Checkbox("##dfx", &r.deathFx);
        if (r.deathFx) {
            sl("The hit", &r.deathHit, 0, 2, r.deathHit <= 0 ? "left out" : "%.2f s");
            Prop("... in slow motion"); ch |= ImGui::Checkbox("##dsm", &r.deathSlowMo);
            sl("Static", &r.deathStatic, 0, 4, r.deathStatic <= 0 ? "left out" : "%.2f s");
            sl("... how strong", &r.deathStaticAmount, 0, 2, "%.2f");
            { float c[3] = { ((r.deathStaticColor >> 16) & 255) / 255.f, ((r.deathStaticColor >> 8) & 255) / 255.f, (r.deathStaticColor & 255) / 255.f }; Prop("... its colour");
              if (ImGui::ColorEdit3("##dsc", c, ImGuiColorEditFlags_NoInputs)) { r.deathStaticColor = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); ch = true; } }
            sl("The suit shuts down", &r.deathShutdown, 0, 4, r.deathShutdown <= 0 ? "left out" : "%.2f s");
            Prop("... the view sinks"); ch |= ImGui::Checkbox("##ddr", &r.deathDrop);
            sl("Switching off", &r.deathOff, 0, 2, r.deathOff <= 0 ? "left out" : "%.2f s");
            Prop("... like an old TV"); ch |= ImGui::Checkbox("##dtv", &r.deathTvOff);
            Prop("Any button skips"); ch |= ImGui::Checkbox("##dsk", &r.deathSkip);
            Hint("%.1f s in all. The hit: slow motion, a flash. Static: the visor fills with noise, the HUD flickers and drops out piece by piece. The suit shuts down: colour drains away, it goes dark, the view sinks. Then it switches off - and the Death screen (Screens) comes, or you come back. Sounds: Player > Sounds > Death.", r.deathLength());
        }
        Hint("Energy Tanks add to the health, suits take damage away: Items tab.");
        ImGui::Spacing();
        if (ImGui::Button("Reset all of this")) { r = PlayerRules{}; ch = true; }
        if (ch) game.save(gamePath);
        Hint("Saved by itself. Press F5 to try it.");
    }

void App::UpdateItemRules() {   // what the items you have do: the rules the player plays by right now
        playRules = game.player;
        if (!playMode) { itemFx = ItemEffects{}; itemFx.maxHealth = game.player.maxHealth; return; }
        itemFx = itemEffects(items, game.player, [this](const std::string& n) { return ItemHave(n); });
        playRules.maxHealth = itemFx.maxHealth; playRules.jumpHeight = itemFx.jumpHeight; playRules.lavaDamage = game.player.lavaDamage * itemFx.lavaTaken;
        playRules.damageTaken = itemFx.damageTaken; playRules.freeInLiquid = itemFx.freeInLiquid; playRules.airJumps = itemFx.airJumps;
        playRules.speedBooster = itemFx.speedBooster; playRules.boostAfter = itemFx.boostAfter; playRules.boostSpeed = itemFx.boostSpeed;
        playRules.springBall = itemFx.springBall; playRules.springJump = itemFx.springJump;
        playRules.bbOn = itemFx.boostBall; playRules.bbSpeed = itemFx.bbSpeed; playRules.bbCharge = itemFx.bbCharge; playRules.bbDamage = itemFx.bbDamage;
    }

int App::MissileMax() const {   // the base + expansions + what the found-later launchers add
        int n = weapons.missileMax + itemFx.missileBonus;
        for (const MissileType& t : weapons.missileTypes) if (!t.startsOwned && inv.keys.count(t.name)) n += t.adds;
        return n;
    }

int App::PopupHintOf(const std::string& n, int pickupType) const {
        for (const Beam& b : weapons.beams) if (b.name == n) return HINT_BEAM;
        for (const MissileType& m : weapons.missileTypes) if (m.name == n) return HINT_MISSILE;
        if (n == "Morph Ball") return HINT_MORPH;
        if (n == "Bombs") return HINT_BOMBS;
        if (pickupType == (int)PickupType::Key || pickupType == (int)PickupType::Collectible) return HINT_KEY;
        return HINT_NONE;
    }

void App::ItemGetShow(const WorldObject& o) {   // a pickup was taken: its pop-up, banner or just the sound
        const std::string& n = o.pickup.name; SlowTimer st{ this, "picking up: the pop-up / banner / sound (ItemGetShow " + n + ")" };
        if (!poppedIds.insert(o.id).second) return;   // (never twice for the same pickup)
        if (CurScreen() && CurScreen()->role == ScreenRole::ItemGet) return;   // (one is showing already)
        GetPopup p = popupFor(items, n, PopupHintOf(n, (int)o.pickup.type));
        std::string key = "got:" + n; bool first = !evRun.flags.count(key); evRun.flags.insert(key);   // (saved with the game: the first one stays the first)
        bool counted = popupCounted(items, n) || o.pickup.type == PickupType::Collectible;
        int style = popupStyleNow(p, counted, first ? 1 : 2);
        itemGetNow = { n, p.title, p.text, p.model.empty() ? o.model : p.model };
        int scr = screens.byRole(ScreenRole::ItemGet);
        if (style == POPUP_BIG && scr >= 0) {
            const SoundUse& fan = !p.fanfare.empty() ? p.fanfare : items.fanfare;
            StopSounds(TAG_FANFARE);
            if (!fan.empty()) PlaySoundIn(SND_MUSIC, fan, 1.f, nullptr, TAG_FANFARE, false); else GameSnd(&PlayerSounds::itemGet, SND_WORLD);
            itemGetKeyPrev = true; ShowScreen(scr, false);
            return;
        }
        GameSnd(&PlayerSounds::itemGet, SND_WORLD);
        if (style == POPUP_NONE) return;
        itemBanner.title = ItemFill(p.title); itemBanner.text = ItemFill(p.text); itemBanner.t = 0;   // a banner: the game goes on
    }

void App::ItemGetInput() {   // the pop-up: after its hold time, jump / fire / Enter / a click closes it
        mc::Screen* sc = CurScreen();
        bool any = GetForegroundWindow() == hwnd && (ActDown(Act::Jump) || ActDown(Act::Fire) || Down(VK_RETURN) || Down(VK_SPACE) || Down(VK_LBUTTON));
        bool press = any && !itemGetKeyPrev; itemGetKeyPrev = any;
        if (!sc || screenT < sc->holdMin || !press) return;
        PlayUi(1); StopSounds(TAG_FANFARE); CloseScreens(); if (playMode) { paused = false; Capture(true); }
    }

void App::RenderItemModel() {   // the found item, turning (an Item model on the shown screen)
        if (imModel.empty() || imWantW < 8 || imWantH < 8) { imModel.clear(); return; }
        RenderModelSpin(itemModelView, itemModelDSV, imDW, imDH, imWantW, imWantH, imModel, 0, 0, 0, 0);
        imModel.clear();
    }

void App::DrawItemBanner(ImDrawList* dl) {   // small finds: a strip at the top that slides in and out (the game goes on)
        if (itemBanner.t < 0) return;
        itemBanner.t += ImGui::GetIO().DeltaTime; const double life = 3.5;
        if (itemBanner.t > life) { itemBanner.t = -1; return; }
        float ui = settings.uiScale, k = (float)std::min({ 1.0, itemBanner.t / 0.25, (life - itemBanner.t) / 0.4 }); k = std::clamp(k, 0.f, 1.f);
        ImVec2 ts = ImGui::CalcTextSize(itemBanner.title.c_str()), xs = ImGui::CalcTextSize(itemBanner.text.c_str());
        float w = std::max(ts.x * 1.25f, xs.x) + 48 * ui, h = (itemBanner.text.empty() ? 34 : 56) * ui;
        ImVec2 a(vx + (rw - w) * 0.5f, vy + 18 * ui - (1 - k) * (h + 20 * ui)), b(a.x + w, a.y + h);
        int al = (int)(255 * k);
        dl->AddRectFilled(a, b, IM_COL32(4, 16, 26, (int)(200 * k)), 6 * ui); dl->AddRect(a, b, IM_COL32(108, 240, 255, (int)(200 * k)), 6 * ui, 2 * ui, 0);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 1.25f, ImVec2(a.x + (w - ts.x * 1.25f) * 0.5f, a.y + 7 * ui), IM_COL32(108, 240, 255, al), itemBanner.title.c_str());
        if (!itemBanner.text.empty()) dl->AddText(ImVec2(a.x + (w - xs.x) * 0.5f, a.y + 32 * ui), IM_COL32(216, 238, 248, al), itemBanner.text.c_str());
    }

bool App::PopupEditor(const std::string& name, int hint) {   // Items tab: an item's pop-up
        bool ch = false; float ui = settings.uiScale; GetPopup p = popupFor(items, name, hint);
        ImGui::SeparatorText(("Pop-up: " + name).c_str());
        const char* st[] = { "Big pop-up (the game stops)", "Banner (the game goes on)", "None (just the sound)" };
        Prop("Style"); ImGui::SetNextItemWidth(240 * ui); ch |= ImGui::Combo("##ps", &p.style, st, 3);
        if (popupCounted(items, name) && p.style == POPUP_BIG) { Prop("Big only the first time"); ch |= ImGui::Checkbox("##pbf", &p.bigFirstOnly); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Tanks and expansions: the first one is the big pop-up, the ones after only a banner."); }
        if (p.style != POPUP_NONE) {
            Prop("Title"); ImGui::SetNextItemWidth(320 * ui); ch |= ImGui::InputText("##pt", &p.title);
            Prop("Text"); ch |= ImGui::InputTextMultiline("##px", &p.text, ImVec2(320 * ui, 70 * ui));
            Hint("Filled in: {name} {missiles} {energy} {maxenergy}, and the keys: {key:jump} {key:fire} {key:missile} {key:ball} {key:visor} {key:map} {key:use}.");
        }
        if (p.style == POPUP_BIG) {
            Prop("Fanfare"); ch |= SoundEdit("##pf", p.fanfare, true);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Plays with the pop-up (empty: the shared fanfare at the top of this tab).");
            Prop("Model"); ImGui::SetNextItemWidth(240 * ui);
            if (ImGui::BeginCombo("##pm", p.model.empty() ? "(the pickup's own)" : p.model.c_str())) {
                if (ImGui::Selectable("(the pickup's own)", p.model.empty())) { p.model.clear(); ch = true; }
                for (const std::string& m : AllModelNames()) if (ImGui::Selectable(m.c_str(), p.model == m)) { p.model = m; ch = true; }
                ImGui::EndCombo();
            }
        }
        if (ImGui::SmallButton("Default text")) { p = defaultPopup(items, name, hint); ch = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Back to the ready-made text for it.");
        ImGui::SameLine(); if (ImGui::SmallButton("Edit the pop-up's look")) { int i = screens.byRole(ScreenRole::ItemGet); if (i >= 0) { screensEdOpen = true; focusScreensEd = true; scrEd = i; } }
        if (ch) setPopup(items, p);
        return ch;
    }

void App::PopupButton(const std::string& name, int hint, bool& ch) {   // the small button next to an item
        ImGui::SameLine(); ImGui::PushID(("pop" + name).c_str());
        if (ImGui::SmallButton("Pop-up")) ImGui::OpenPopup("popedit");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("What shows when you pick it up");
        if (ImGui::BeginPopup("popedit")) { ch |= PopupEditor(name, hint); ImGui::EndPopup(); }
        ImGui::PopID();
    }

void App::ItemPicked(const std::string& name) {   // a pickup with an item's name: what it does right away
        for (const MissileType& t : weapons.missileTypes)   // a missile launcher (a found-later kind): adds to the most, then fills them up
            if (!t.startsOwned && t.name == name && !weapons.missileCounter.empty()) { inv.counts[weapons.missileCounter] = MissileMax(); break; }
        for (const ItemDef& d : items.items) {
            if (!d.used || d.name != name) continue;
            UpdateItemRules();
            if (d.type == ItemType::EnergyTank) play.health = playRules.maxHealth;   // a tank fills you up
            else if (d.type == ItemType::MissileExpansion && !weapons.missileCounter.empty()) inv.counts[weapons.missileCounter] = MissileMax();   // more room, and filled right up
            else if (d.type == ItemType::PowerBombExpansion) { int& c = inv.counts[items.powerBombCounter]; c = std::min(PowerBombMax(), c + (int)std::lround(d.v[0])); }
            else if (d.type == ItemType::PowerBomb) { int& c = inv.counts[items.powerBombCounter]; c = std::max(c, std::min(PowerBombMax(), items.powerBombStart)); }
            if (!itemWorks(d.type)) Toast(d.name + " (its ability is coming later)");
        }
    }

void App::PlaceItemPickup(const std::string& name, bool counted) {   // a pickup for it, in front of you (editor)
        WorldObject o; o.id = nextObjId++; o.model = counted ? "@gem" : "@key"; ApplyPreset(o);
        o.pickup.type = counted ? PickupType::Collectible : PickupType::Key; o.pickup.name = name; o.name = UniqueObjectName(name); o.folder = "Pickups";
        V3 f = player.forward(); o.pos = { std::floor(player.feet.x + f.x * 3) + 0.5, std::floor(player.feet.y + 0.01), std::floor(player.feet.z + f.z * 3) + 0.5 };
        objects.push_back(o); sel = Sel::Object; selIndex = (int)objects.size() - 1; SaveObjectsNow(); Toast("Placed a pickup for the " + name);
    }

void App::ItemsTab() {
        bool ch = false; float ui = settings.uiScale;
        Hint("Everything Samus can find. Ticked: in this game. \"Found later\": place a pickup for it (the button), or give it with an event card. Grey: its ability is coming later (you can already set it up and place it).");
        auto have = [&](bool& start, const char* id) { int o = start ? 0 : 1; const char* hv[] = { "From the start", "Found later" }; ImGui::SetNextItemWidth(150 * ui); ImGui::PushID(id); bool c = ImGui::Combo("##have", &o, hv, 2); ImGui::PopID(); if (c) start = o == 0; return c; };
        if (ImGui::CollapsingHeader("Item pop-up (when you pick something up)")) {
            Prop("Fanfare (all items)"); ch |= SoundEdit("##fanall", items.fanfare, true);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Plays with the big pop-up (an item can have its own). Empty: the \"item get\" sound.");
            Prop("Music meanwhile"); ImGui::SetNextItemWidth(200 * ui); ch |= ImGui::SliderFloat("##duck", &items.musicDuck, 0, 1, items.musicDuck <= 0.001f ? "silent" : "%.2f as loud");
            Hint("Each item's \"Pop-up\" button sets what it says. The pop-up's look: the \"Item get\" screen in the Screens editor.");
            if (ImGui::SmallButton("Edit the pop-up's look")) { int i = screens.byRole(ScreenRole::ItemGet); if (i >= 0) { screensEdOpen = true; focusScreensEd = true; scrEd = i; } }
        }
        auto pickupBtn = [&](const std::string& name, bool counted) {
            PopupButton(name, PopupHintOf(name), ch);
            ImGui::SameLine(); ImGui::PushID(name.c_str()); if (ImGui::SmallButton("Place pickup")) PlaceItemPickup(name, counted); ImGui::PopID();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(counted ? "A counted pickup called \"%s\" in front of you (each one adds more)." : "A pickup called \"%s\" in front of you.", name.c_str());
        };
        if (ImGui::CollapsingHeader("Beams and missiles", ImGuiTreeNodeFlags_DefaultOpen)) {   // from the Weapons tab
            bool wch = false;
            for (Beam& b : weapons.beams) {
                ImGui::PushID(&b); ImGui::Bullet(); ImGui::SameLine(); ImGui::Text("%s", b.name.c_str()); ImGui::SameLine(240 * ui);
                wch |= have(b.startsOwned, "bh"); if (!b.startsOwned) pickupBtn(b.name, false);
                ImGui::PopID();
            }
            for (MissileType& m : weapons.missileTypes) {
                ImGui::PushID(&m); ImGui::Bullet(); ImGui::SameLine(); ImGui::Text("%s", m.name.c_str()); ImGui::SameLine(240 * ui);
                wch |= have(m.startsOwned, "mh"); if (!m.startsOwned) pickupBtn(m.name, false);
                ImGui::PopID();
            }
            if (wch) SaveHud();
            if (ImGui::SmallButton("Edit them in the Weapons tab")) selectWeaponsTab = true;
        }
        if (ImGui::CollapsingHeader("Morph Ball and bombs", ImGuiTreeNodeFlags_DefaultOpen)) {
            PlayerRules& r = game.player; bool gch = false;
            const char* mo[] = { "Not in the game", "From the start", "Found later" };
            ImGui::Bullet(); ImGui::SameLine(); ImGui::Text("Morph Ball (C)"); ImGui::SameLine(240 * ui); ImGui::SetNextItemWidth(150 * ui); gch |= ImGui::Combo("##mb", &r.morphBall, mo, 3);
            if (r.morphBall == 2) pickupBtn("Morph Ball", false);
            if (r.morphBall) {
                ImGui::Bullet(); ImGui::SameLine(); ImGui::Text("Bombs (fire, rolled up)"); ImGui::SameLine(240 * ui); ImGui::SetNextItemWidth(150 * ui); gch |= ImGui::Combo("##bb", &r.bombs, mo, 3);
                if (r.bombs == 2) pickupBtn("Bombs", false);
                if (r.bombs && ImGui::TreeNode("Bomb settings")) {
                    auto sl = [&](const char* l, float* v, float a, float b, const char* f) { Prop(l); ImGui::PushID(l); gch |= ImGui::SliderFloat("##v", v, a, b, f); ImGui::PopID(); };
                    sl("Bomb jump", &r.bombJump, 0, 6, "%.1f blocks"); Prop("Bombs at once"); gch |= ImGui::SliderInt("##bao", &r.bombsAtOnce, 1, 6);
                    sl("Fuse", &r.bombFuse, 0.2f, 3, "%.2f s"); sl("Reach", &r.bombReach, 0.5f, 4, "%.1f blocks"); sl("Impact sphere", &r.bombSphere, 0, 10, "%.1f blocks across");
                    ImGui::TreePop();
                }
            }
            if (gch) game.save(gamePath);
        }
        const char* groups[] = { "Morph Ball", "Suits", "Boots and moves", "Beam upgrades", "Visors", "Tanks and expansions" };
        for (const char* g : groups) {
            bool any = false; for (const ItemDef& d : items.items) any |= std::string(itemGroup(d.type)) == g;
            if (!any && std::string(g) != "Suits") continue;
            std::string head = std::string(g) == "Morph Ball" ? "Morph Ball upgrades" : g;
            if (!ImGui::CollapsingHeader(head.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) continue;
            int del = -1;
            for (int i = 0; i < (int)items.items.size(); i++) {
                ItemDef& d = items.items[i]; if (std::string(itemGroup(d.type)) != g) continue;
                ImGui::PushID(i);
                ch |= ImGui::Checkbox("##used", &d.used); if (ImGui::IsItemHovered()) ImGui::SetTooltip("In this game");
                ImGui::SameLine();
                bool works = itemWorks(d.type), grey = !works || !d.used;
                if (grey) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                bool open = ImGui::TreeNodeEx("it", 0, "%s%s", d.name.c_str(), works ? "" : "  (coming)");
                if (grey) ImGui::PopStyleColor();
                if (d.type == ItemType::Suit) {
                    ImGui::SameLine(); ImVec2 p = ImGui::GetCursorScreenPos(); float h = ImGui::GetTextLineHeight();
                    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + 2), ImVec2(p.x + h, p.y + h), IM_COL32((d.color >> 16) & 255, (d.color >> 8) & 255, d.color & 255, 255), 3.f); ImGui::Dummy(ImVec2(h, h));
                }
                if (d.used) {
                    ImGui::SameLine(240 * ui);
                    if (itemCounted(d.type)) { ImGui::TextDisabled("each one adds more"); pickupBtn(d.name, true); }
                    else { ch |= have(d.startsOwned, "h"); if (!d.startsOwned) pickupBtn(d.name, false); }
                }
                if (open) {
                    Prop("Name"); ch |= ImGui::InputText("##nm", &d.name);
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Also the name of its pickup.");
                    for (int k = 0; k < 3; k++) if (const char* vn = itemValueName(d.type, k)) { Prop(vn); ImGui::PushID(k); ch |= ImGui::DragFloat("##v", &d.v[k], 0.01f, 0, 1000, "%.2f"); ImGui::PopID(); }
                    if (d.type == ItemType::Suit) {
                        float c[3] = { ((d.color >> 16) & 255) / 255.f, ((d.color >> 8) & 255) / 255.f, (d.color & 255) / 255.f };
                        Prop("Colour"); if (ImGui::ColorEdit3("##sc", c)) { d.color = ((uint32_t)(c[0] * 255 + 0.5f) << 16) | ((uint32_t)(c[1] * 255 + 0.5f) << 8) | (uint32_t)(c[2] * 255 + 0.5f); ch = true; }
                        if (ImGui::SmallButton("Delete this suit")) del = i;
                        Hint("The best suit you have counts: the last one in this list you own. Put them in upgrade order.");
                    }
                    if (d.type == ItemType::PowerBomb) {
                        Prop("Counter"); ch |= ImGui::InputText("##pbc", &items.powerBombCounter);
                        Prop("You get with it"); ch |= ImGui::SliderInt("##pbs", &items.powerBombStart, 0, 50);
                        Prop("Most"); ch |= ImGui::SliderInt("##pbm", &items.powerBombMax, 1, 99);
                        Hint("Rolled up: F (the missile key) drops one (one at a time). It breaks blocks marked \"Power Bomb\" (and \"Bomb\"), and opens Power Bomb and bomb doors.");
                    }
                    if (d.type == ItemType::SpeedBooster) Hint("Sprint forward on the ground (or just run forward, if there is no sprint) for that long. While it lasts, blocks marked \"Speed Booster\" break when you run into them.");
                    if (d.type == ItemType::ChargeBeam) Hint("In the game and found later: no beam can charge until you have it. Not in the game: each beam charges as set in the Weapons tab.");
                    if (d.type == ItemType::SpaceJump) Hint("Press jump again in the air (as many times as set).");
                    if (d.type == ItemType::SpringBall) Hint("Rolled up: jump.");
                    if (d.type == ItemType::EnergyTank) Hint("Each one adds to the health (Body and movement > Health) and fills it up.");
                    if (!works) Hint("Coming later: it can already be set up and placed as a pickup, but it does nothing yet.");
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            if (del >= 0) { items.items.erase(items.items.begin() + del); ch = true; }
            if (std::string(g) == "Suits" && ImGui::SmallButton("+ Suit")) { ItemDef d; d.type = ItemType::Suit; d.name = "New Suit"; d.v[0] = 0.5f; d.v[1] = 0.5f; d.color = 0x60C0FF; items.items.push_back(d); ch = true; }
        }
        if (ch) SaveItems();
    }

const Beam* App::CurrentBeam() {
        if (weapons.empty()) return nullptr;
        weapState.current = std::clamp(weapState.current, 0, (int)weapons.beams.size() - 1);
        return &weapons.beams[weapState.current];
    }

float App::ClipLenOf(const std::string& model, const std::string& clip) {
        auto it = meshModels.find(model); if (it == meshModels.end() || clip.empty()) return 0;
        int c = it->second.findClip(clip); return c < 0 ? 0.f : it->second.clips[c].length / ClipSpeed(model, c);   // seconds, at its own speed
    }

float App::ClipSpeed(const std::string& model, int clip) {   // the speed set for one of a model's animations (3D viewer)
        auto it = meshModels.find(model); if (it == meshModels.end() || clip < 0 || clip >= (int)it->second.clips.size()) return 1.f;
        return std::max(0.01f, animBlends.speedOf(model, it->second.clips[clip].name));
    }

float App::PlayCannonClip(const std::string& clip, bool loop) {   // one of the cannon's own animations (if the model has it)
        const Beam* b = CurrentBeam(); if (!b) return 0;
        auto it = meshModels.find(b->model); if (it == meshModels.end() || clip.empty()) return 0;
        int c = it->second.findClip(clip); if (c < 0) return 0;
        cannonClip = c; cannonT = 0; cannonSpeed = 1; cannonLoop = loop; cannonPlayId++; return it->second.clips[c].length / ClipSpeed(b->model, c);
    }

void App::UpdateCannon(double dt) {   // its animation, blended smoothly into the next one (and back to rest when it ends)
        const Beam* b = CurrentBeam(); cannonPosed = false;
        if (!b) { cannonClip = -1; return; }
        auto mi = meshModels.find(b->model); if (mi == meshModels.end() || mi->second.parts.empty()) { cannonClip = -1; cannonBlend.reset(); return; }
        if (b->model != cannonBlendModel) { cannonBlend.reset(); cannonBlendModel = b->model; }   // another cannon: nothing to blend from
        const MeshModel& m = mi->second;
        if (cannonClip >= (int)m.clips.size()) cannonClip = -1;
        if (cannonClip >= 0) {
            float len = m.clips[cannonClip].length; cannonT += (float)dt * cannonSpeed * ClipSpeed(b->model, cannonClip);
            if (cannonT >= len) { if (cannonLoop && len > 0) cannonT = std::fmod(cannonT, len); else { cannonClip = -1; cannonT = 0; } }
        }
        int key = cannonClip >= 0 ? cannonPlayId * 2 : cannonPlayId * 2 + 1;   // each new play (and its end) is a change
        const PartPose& p = cannonBlend.update(m.pose(cannonClip, cannonT), key, (float)dt, animBlends.of(b->model));
        cannonPosed = cannonClip >= 0 || cannonBlend.busy();
        if (cannonPosed) { UploadMeshVerts(cannonGpu, m, m.posedFrom(p)); cannonGpu.mesh = true; cannonGpu.tex = GpuModel(b->model).tex; }
    }

bool App::CannonPlacement(const Beam& b, const HudSway& sw, const WeaponPose& wp, CannonXf& x) {
        FrameRef f = ModelNamed(b.model); if (!f) return false;
        WorldObject vo; vo.model = b.model;
        float y = b.viewYaw + wp.yaw + aimYaw, p = b.viewPitch + wp.pitch - aimPitch, r = b.viewRoll + wp.roll, k = b.sway;   // aim: free aim turns it toward the cursor
        x.ax = rotateDeg({ 1, 0, 0 }, y, p, r) * b.scale; x.ay = rotateDeg({ 0, 1, 0 }, y, p, r) * b.scale; x.az = rotateDeg({ 0, 0, 1 }, y, p, r) * b.scale;
        V3 pr = objectPoint(vo, *f, b.pivot.pos);
        x.base = b.viewPos + wp.offset - (x.ax * pr.x + x.ay * pr.y + x.az * pr.z);
        x.ax = rotateDeg(x.ax, sw.yaw * k, sw.pitch * k, sw.roll * k); x.ay = rotateDeg(x.ay, sw.yaw * k, sw.pitch * k, sw.roll * k); x.az = rotateDeg(x.az, sw.yaw * k, sw.pitch * k, sw.roll * k);
        x.base = sw.apply(x.base, k);
        return true;
    }

V3 App::CannonPoint(const CannonXf& x, const Beam& b, V3 local) {
        FrameRef f = ModelNamed(b.model); if (!f) return x.base;
        WorldObject vo; vo.model = b.model; V3 l = objectPoint(vo, *f, local);
        return x.base + x.ax * l.x + x.ay * l.y + x.az * l.z;
    }

std::vector<App::CamPart> App::CameraParts(const HudSway& sw, const WeaponPose& wp) {
        std::vector<CamPart> out;
        if (playMode && player.ball) return out;   // the morph ball: no helmet, no cannon
        for (const HudPart& p : hud.parts) {
            if (!p.visible || !ModelNamed(p.model)) continue;
            if (playMode && (mapOpen ? !p.onMap : paused && !p.onPause)) continue;   // the map screen / the pause menu: only what is set to stay
            if (!ShownInVisor(p.visors)) continue;
            CamPart c; c.model = p.model; partAxes(p, c.ax, c.ay, c.az); float k = p.sway;
            c.ax = rotateDeg(c.ax, sw.yaw * k, sw.pitch * k, sw.roll * k); c.ay = rotateDeg(c.ay, sw.yaw * k, sw.pitch * k, sw.roll * k); c.az = rotateDeg(c.az, sw.yaw * k, sw.pitch * k, sw.roll * k);
            c.base = sw.apply(p.pos, p.sway); c.glow = p.glow; c.glowColor = p.glowColor; c.glowSize = p.glowSize; out.push_back(c);
        }
        if (const Beam* b = playMode && mapOpen ? nullptr : CurrentBeam()) {   // (no cannon on the map screen)
            CannonXf x; if (CannonPlacement(*b, sw, wp, x)) { CamPart c; c.model = b->model; c.base = x.base; c.ax = x.ax; c.ay = x.ay; c.az = x.az; c.gpu = cannonPosed ? &cannonGpu : nullptr; c.cannon = true; out.push_back(c); }
        }
        return out;
    }

bool App::CannonWorld(const Beam& b, V3 local, V3& out, const V3* dirLocal, V3* dirOut) {
        V3 eye = player.eye(), fw = player.forward(), rr = Norm(cross({ 0, 1, 0 }, fw)), uu = cross(fw, rr);
        double fk = std::tan(XMConvertToRadians(settings.fov) * 0.5) / std::max(1e-3, std::tan(XMConvertToRadians(hud.fov) * 0.5));
        auto W = [&](V3 c) { return rr * (c.x * fk) + uu * (c.y * fk) + fw * c.z; };
        CannonXf x; if (!CannonPlacement(b, hudSway, weapPose, x)) return false;
        out = eye + W(CannonPoint(x, b, local)); if (dirLocal && dirOut) *dirOut = W(CannonDir(x, *dirLocal));
        return true;
    }

void App::LaunchShot(const Beam& b, int beamIdx, const MissileType* m, bool charged) {
        bool missile = m != nullptr; shotsLaunched++;
        V3 eye = player.eye(), fw = player.forward(), rr = Norm(cross({ 0, 1, 0 }, fw)), uu = cross(fw, rr);
        // the cannon is drawn with the HUD's view angle: points move to where they show on screen with the player's own field of view
        double fk = std::tan(XMConvertToRadians(settings.fov) * 0.5) / std::max(1e-3, std::tan(XMConvertToRadians(hud.fov) * 0.5));
        auto W = [&](V3 c) { return rr * (c.x * fk) + uu * (c.y * fk) + fw * c.z; };
        V3 from = eye + fw * 0.6, mpos = from, mdir = fw;
        CannonXf x;
        if (CannonPlacement(b, hudSway, weapPose, x)) { from = eye + W(CannonPoint(x, b, b.emitter.pos)); mpos = eye + W(CannonPoint(x, b, b.muzzle.pos)); mdir = W(CannonDir(x, pointDir(b.muzzle))); }
        V3 ad = AimDir();   // through the crosshair (the middle, or the free-aim cursor)
        double range = std::max(2.f, b.range), hitT = range; Hit h;
        if (world->raycast(eye, ad, range, h)) hitT = h.t;
        for (const Box3& bx : world->objectSolids) { double t; if (rayBox(eye, ad, bx, t) && t > 0.05 && t < hitT) hitT = t; }
        V3 target = eye + ad * hitT, d = target - from; double L = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
        { V3 md = target - mpos; double ml = length(md); if (ml > 0.3) mdir = md * (1 / ml); }   // the muzzle's arrow: always at what the crosshair is on (the flash, the shot)
        Shot sh; sh.pos = from; sh.dir = L > 0.8 ? d * (1 / L) : ad;
        sh.speed = missile ? m->speed : b.speed; sh.size = missile ? m->size : b.size; sh.range = (float)range; sh.weapon = missile ? m->name : b.name; sh.missile = missile;
        sh.hitLook = missile ? m->hitLook : b.hitLook; sh.beam = beamIdx; sh.orb = !missile && b.shotStyle == 1;
        if (missile) sh.mtype = (int)(m - weapons.missileTypes.data());
        if (charged) { sh.speed *= std::max(0.05f, b.chargeSpeed); sh.size *= std::max(0.1f, b.chargeSize); sh.charged = true; }
        uint32_t col = missile ? m->color : b.color; sh.tint = col; V3 lc = Linear(col); sh.color = lc * (charged ? 6.0 : 3.0);
        ParticleSettings tp = particlePreset(missile ? (m->trailLook.empty() ? "Smoke" : m->trailLook) : b.shotLook); tp.color0 = charged ? 0xFFFFFF : col; tp.color1 = col;
        if (charged) { tp.size0 *= 2.5f; tp.size1 *= 2.5f; tp.rate *= 1.5f; }
        if (sh.orb) { tp.size0 *= 0.7f; tp.size1 *= 0.7f; }   // the orb is the bright part now: a thinner trail behind it
        sh.trail = ParticleEmitter(tp, (uint32_t)(shots.size() * 7919 + GetTickCount()));
        if (visor != 1) sh.homeId = lockId;
        shots.push_back(sh);
        ParticleSettings fp = particlePreset(b.flashLook); fp.burst = std::max(fp.burst, 8) * (charged ? 3 : 1); if (charged) { fp.size0 *= 2; fp.speed *= 1.6f; } SpawnFx(fp, mpos, mdir, col);
        if (missile) PlaySoundIn(SND_WEAPONS, const_cast<MissileType*>(m)->launch);
        else PlaySoundIn(SND_WEAPONS, charged ? const_cast<Beam&>(b).chargedShotSound : const_cast<Beam&>(b).fireSound);   // the moment it leaves
    }

const MissileType* App::CurrentMissile() {
        if (weapons.missileTypes.empty()) return nullptr;
        weapState.missile = std::clamp(weapState.missile, 0, (int)weapons.missileTypes.size() - 1);
        return &weapons.missileTypes[weapState.missile];
    }

void App::PickBestWeapons() {
        std::vector<char> ob, om; for (const Beam& b : weapons.beams) ob.push_back(OwnsBeam(b)); for (const MissileType& m : weapons.missileTypes) om.push_back(OwnsMissile(m));
        int bb = bestOwned(ob, weapState.current), bm = bestOwned(om, weapState.missile);
        if (bb != weapState.current) { StopChargeTimeline(); chargeTlOn = false; weapState.current = bb; weapState.charging = false; weapState.charge = 0; cannonClip = -1; firedPending += 0.4f; }
        weapState.missile = bm;
    }

void App::SwitchMissile(int to, bool quiet) {
        if (to < 0 || to >= (int)weapons.missileTypes.size()) return;
        if (!OwnsMissile(weapons.missileTypes[to])) { if (!quiet) Toast("You have not found the " + weapons.missileTypes[to].name + " yet"); return; }
        if (to != weapState.missile && !quiet) GameSnd(&PlayerSounds::missileSwitch, SND_WEAPONS);
        weapState.missile = to; if (!quiet) Toast(weapons.missileTypes[to].name);
    }

void App::NextMissile() {   // Q: the next missile kind you have
        int n = (int)weapons.missileTypes.size();
        for (int k = 1; k < n; k++) { int i = (weapState.missile + k) % n; if (OwnsMissile(weapons.missileTypes[i])) { SwitchMissile(i); return; } }
        if (n > 1) Toast("No other missiles yet");
    }

void App::FireWeapons(double dt) {
        weapState.tick((float)dt);
        if (player.ball) {   // the morph ball: the fire button lays a bomb
            bool L = (Playing() && !play.dead() && ActDown(Act::Fire)) || holdBeam;
            if (L && !shootPrev) DropBomb();
            bool R = Playing() && !play.dead() && ActDown(Act::Missile);
            if (R && !missilePrev) DropPowerBomb();   // F (the missile key): a Power Bomb
            shootPrev = L; missilePrev = ActDown(Act::Missile); UpdateTimelines(dt, true); return;
        }
        if (weapons.switchMode == 1) PickBestWeapons();
        const Beam* b = CurrentBeam(); if (!b) return;
        bool can = Playing() && !play.dead() && OwnsBeam(*b) && visor == 0;   // (other visors: no shooting, like in Prime)
        bool L = (can && ActDown(Act::Fire)) || (holdBeam && OwnsBeam(*b)), R = (can && ActDown(Act::Missile)) || forceMissile;   // F: missiles (the right mouse button is kept for lock-on)
        const std::string& counter = weapons.missileCounter;
        const MissileType* mt = CurrentMissile();
        if (R && !missilePrev && mt) {
            int left = inv.counts.count(counter) ? inv.counts[counter] : 0;
            if (!OwnsMissile(*mt)) Toast("You have not found the " + mt->name + " yet");
            else if (weapState.fire(*b, mt, AnimLen(*b, Beam::MissileShot), left)) { inv.counts[counter] = left; StartTimeline(weapState.current, Beam::MissileShot); weapShotAt = animTime; firedPending += mt->cost > 1 ? 3.5f : 2.5f; }
            else if (left < std::max(1, mt->cost)) { Toast(left <= 0 ? std::string("No missiles left") : "Not enough missiles (a " + mt->name + " needs " + std::to_string(mt->cost) + ")"); GameSnd(&PlayerSounds::empty, SND_WEAPONS); }
        }
        {   // the beam: a press fires, holding charges (if the beam can), letting go when full fires the charged shot
            Beam use = *b; use.charge = b->charge && itemFx.canCharge;   // the Charge Beam item (if it is in the game)
            auto r = weapState.beamButton(use, L, shootPrev, (float)dt, AnimLen(*b, Beam::Fire));
            if (r == WeaponState::Shot::Normal) { StartTimeline(weapState.current, Beam::Fire); firedPending += 1; weapShotAt = animTime; }
            if (r == WeaponState::Shot::Charged) { weapShotAt = animTime; StopChargeTimeline(); chargeTlOn = false; StartTimeline(weapState.current, Beam::Charged); firedPending += 2.2f; }
            bool chargingNow = weapState.charging && weapState.charge > 0;   // the charging sounds (and animation) while it fills
            if (chargingNow && !chargeTlOn) {   // charging starts: its sound (cut when it is full or you let go) and its timeline
                StartTimeline(weapState.current, Beam::Charging); chargeTlOn = true;
                if (const SoundUse* u = const_cast<Beam*>(b)->chargeUp.pick(soundSeed)) PlaySoundIn(SND_WEAPONS, *u, 1, nullptr, TAG_CHARGE);
            }
            if (!chargingNow && chargeTlOn) { StopChargeTimeline(); chargeTlOn = false; }
            if (weapState.full() && !chargedOn) StartCharged(*b);       // full: the charging sound stops, "done" + the charged loop start together
            if (!weapState.full() && chargedOn) StopCharged();
        }
        // the charge gathering at the muzzle: more and bigger as it fills
        {
            bool showing = weapState.charging && weapState.charge > 0;
            if (showing) {
                ParticleSettings cs = particlePreset(b->chargeLook.empty() ? "Charge" : b->chargeLook); float k = weapState.charge;
                cs.color1 = b->color; cs.rate *= 0.4f + k; cs.size1 *= 0.6f + k * 1.4f; cs.areaSize = cs.areaSize * (0.5 + k * 0.8);
                if (k >= 1) { cs.size1 *= 1.25f + 0.25f * (float)std::sin(animTime * 20); }   // full: it throbs
                chargeFx.s = cs; CannonWorld(*b, b->muzzle.pos, chargeAt);
            }
            chargeFx.update(dt, chargeAt, 0, nullptr, showing);
        }
        shootPrev = L; missilePrev = ActDown(Act::Missile);
        UpdateTimelines(dt, true);
    }

void App::SwitchBeam(int to) {
        if (weapons.empty() || to < 0 || to >= (int)weapons.beams.size() || to == weapState.current) return;
        if (!OwnsBeam(weapons.beams[to])) { Toast("You have not found the " + weapons.beams[to].name + " yet"); return; }
        if (playMode && weapons.switchMode == 1) return;   // no switching: always the best one
        StopChargeTimeline(); chargeTlOn = false;
        weapState.current = to; weapState.charging = false; weapState.charge = 0; cannonClip = -1; firedPending += 0.4f; Toast(weapons.beams[to].name); GameSnd(&PlayerSounds::beamSwitch, SND_WEAPONS);
    }

void App::MigrateLegacyScans() {   // older files kept the scan text on each object: one entry per name
        bool made = false;
        for (WorldObject& o : objects) {
            if (o.scan.id > 0 || o.scan.legacyName.empty()) continue;
            if (const ScanDef* d = scanLib.findName(o.scan.legacyName)) o.scan.id = d->id;
            else { ScanDef nd; nd.name = o.scan.legacyName; nd.category = o.scan.legacyCategory.empty() ? "Research" : o.scan.legacyCategory; nd.text = o.scan.legacyText; nd.important = o.scan.legacyImportant; nd.time = o.scan.legacyTime; o.scan.id = scanLib.add(nd); made = true; }
            o.scan.legacyName.clear();
        }
        if (made) SaveScans();
    }

const ScanDef* App::ScanDefOf(const WorldObject& o) const {   // its scan entry: its own, or (enemies) its type's
        if (o.kind == ObjKind::Enemy) { const EnemyType* t = enemies.find(o.enemyType); return t && t->scanId ? scanLib.find(t->scanId) : nullptr; }
        return o.scan.on ? scanLib.find(o.scan.id) : nullptr;
    }

bool App::VisorOwned(int v) const {
        if (v == 0) return true;
        return HasItemType(v == 1 ? ItemType::ScanVisor : v == 2 ? ItemType::ThermalVisor : ItemType::XRayVisor);
    }

void App::SetVisor(int v) {
        if (v == visor || v < 0 || v >= VISORS) return;
        visor = v; visorFlash = visors.switchFlash; scanProgress = 0; scanTargetId = 0; Toast(visorName((VisorKind)v));
        SoundSet PlayerSounds::* own[] = { &PlayerSounds::visorCombat, &PlayerSounds::visorScan, &PlayerSounds::visorThermal, &PlayerSounds::visorXRay };
        GameSnd(v < 4 && !(playerSounds.*own[v]).sounds.empty() ? own[v] : &PlayerSounds::visor);
    }

void App::NextVisor() {
        for (int k = 1; k < VISORS; k++) { int v = (visor + k) % VISORS; if (VisorOwned(v)) { SetVisor(v); return; } }
        Toast("No other visors yet");
    }

const VisorFx& App::CurrentVisorFx() const {
        static const VisorFx plain;
        if (playMode) return CutHidesHud() ? plain : visors.fx[std::clamp(visor, 0, VISORS - 1)];   // (a film-camera cutscene: no visor between you and it)
        return previewVisor >= 0 && previewVisor < VISORS ? visors.fx[previewVisor] : plain;
    }

bool App::ShownInVisor(uint8_t mask) const {   // the HUD: which visors show an element / part
        int v = playMode ? visor : previewVisor; if (v < 0) return true;
        return (mask >> v) & 1;
    }

void App::UpdateScanCands() {
        scanCands.clear();
        if (!playMode || visor != 1 || player.ball || play.dead() || !world) return;
        V3 eye = player.eye(), f = player.forward(); double range = visors.scanRange, half = settings.fov * 3.14159265358979 / 180 * 0.5 * 1.25;
        for (const WorldObject& o : objects) {
            const ScanDef* def = ScanDefOf(o);
            if (!def || Hid(o.id)) continue;
            FrameRef fr = ModelOf(o); V3 c = o.pos + V3{ 0, 0.5, 0 }; double rad = 0.5;
            if (o.kind == ObjKind::Enemy) {   // an enemy: where it is now (and only while alive)
                auto it = enemyRt.find(o.id); const EnemyType* et = enemies.find(o.enemyType); if (it == enemyRt.end() || !it->second.alive() || !et) continue;
                Box3 b = enemyBox(it->second, *et); c = (b.lo + b.hi) * 0.5; V3 e = (b.hi - b.lo) * 0.5; rad = std::max(0.3, std::sqrt(e.x * e.x + e.y * e.y + e.z * e.z) * 0.6);
            } else if (fr) { Box3 b = objectBounds(o, *fr); c = (b.lo + b.hi) * 0.5; V3 e = (b.hi - b.lo) * 0.5; rad = std::max(0.3, std::sqrt(e.x * e.x + e.y * e.y + e.z * e.z) * 0.6); }
            V3 d = c - eye; double l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); if (l > range || l < 1e-3) continue;
            double ang = std::acos(std::clamp((d.x * f.x + d.y * f.y + d.z * f.z) / l, -1.0, 1.0)); if (ang > half) continue;
            if (!canSee(*world, eye, c, range) && !canSee(*world, eye, c + V3{ 0, rad * 0.7, 0 }, range)) continue;
            scanCands.push_back({ o.id, def->id, c, l, ang, rad, scanLog.has(def->id), def->important, def->name });
        }
    }

void App::UpdateScan(double dt) {
        visorFlash = std::max(0.f, visorFlash - (float)dt);
        UpdateScanCands();
        if (visor != 1) { scanProgress = 0; scanTargetId = 0; return; }
        const ScanSeen* best = nullptr;   // the one nearest the crosshair (within its own size, or a few degrees)
        for (const ScanSeen& s : scanCands) { double reach = std::max(0.09, std::atan2(s.radius, s.dist)); if (s.ang <= reach && (!best || s.ang < best->ang)) best = &s; }
        uint32_t id = best ? best->id : 0;
        if (id != scanTargetId) { scanTargetId = id; scanProgress = 0; if (id) GameSnd(&PlayerSounds::scanTarget); }
        bool hold = (Playing() && ActDown(Act::LockOn)) || holdScan;
        if (!best || !hold) { scanProgress = 0; return; }
        const WorldObject* o = nullptr; for (const WorldObject& q : objects) if (q.id == id) { o = &q; break; }
        const ScanDef* def = o ? ScanDefOf(*o) : nullptr;
        if (!o || !def) return;
        float time = best->done ? 0.3f : (def->time > 0 ? def->time : visors.scanTime);
        scanProgress += (float)dt / std::max(0.05f, time);
        if (scanProgress >= 1) {   // done: into the scan index (every object with this entry counts as scanned), and its text on a pane
            ScanEntry e; e.id = def->id; e.name = def->name; e.category = def->category.empty() ? "Research" : def->category; e.text = def->text; e.model = o->model; e.important = def->important;
            bool isNew = scanLog.add(e); scanShown = e; scanProgress = 0; StopScanLoop(); scanSignal = o->name.empty() ? std::string(" ") : o->name; scanSignalEntry = def->name; if (!o->coords.empty()) GiveCoords(o->coords, "Decoded from " + (def->name.empty() ? std::string("a scan") : def->name));   // (event cards: when its text is closed)
            GameSnd(isNew && !playerSounds.scanNew.sounds.empty() ? &PlayerSounds::scanNew : &PlayerSounds::scanDone);
            Log("scanned: " + e.name + " (ID " + std::to_string(e.id) + (isNew ? ", new)" : ")"));
            OpenScan();
        }
    }

void App::OpenScan() { scanOpen = true; paused = true; Capture(false); menuSlideT = 0; menuSlideDir = 0; menuScrollWho[0] = -1; GameSnd(&PlayerSounds::scanOpen); }   // (its text starts at the top)

void App::CloseScan() {
        if (!scanOpen) return; scanOpen = false; paused = false; Capture(true); GameSnd(&PlayerSounds::scanClose);
        if (!scanSignal.empty()) { std::string n = scanSignal == " " ? std::string() : scanSignal; scanSignal.clear(); Signal(When::Scanned, n, scanSignalEntry); }
    }

void App::ScanTextScroll(int pane) {   // the wheel, W / S or the arrow keys scroll the texts on a pane
        ImGuiIO& io = ImGui::GetIO(); float d = -io.MouseWheel * 70;
        if (ImGui::IsKeyDown(ImGuiKey_DownArrow) || ImGui::IsKeyDown(ImGuiKey_S)) d += io.DeltaTime * 520;
        if (ImGui::IsKeyDown(ImGuiKey_UpArrow) || ImGui::IsKeyDown(ImGuiKey_W)) d -= io.DeltaTime * 520;
        if (ImGui::IsKeyPressed(ImGuiKey_PageDown)) d += 300;
        if (ImGui::IsKeyPressed(ImGuiKey_PageUp)) d -= 300;
        if (d == 0) return;
        for (auto& kv : menuScrollWho) if (kv.first / 256 == pane) menuScroll[kv.first] += d;
    }

void App::ScanInput() {   // the scan's text is up: the wheel / W / S scroll it; a click, E, Enter or Space closes it
        ScanTextScroll(0);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsKeyPressed(ImGuiKey_E) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_Space)) CloseScan();
    }

bool App::DrawScanMask() {
        if (!playMode || visor != 1 || scanCands.empty() || player.ball) return false;
        MakeTarget(scanMask, rw, rh);
        const float clear[4] = { 0, 0, 0, 0 };
        ctx->OMSetRenderTargets(1, scanMask.rtv.GetAddressOf(), dsv.Get()); ctx->ClearRenderTargetView(scanMask.rtv.Get(), clear);
        D3D11_VIEWPORT v{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &v);
        ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->RSSetState(rsNoCull.Get());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0); ctx->PSSetShader(psFlat.Get(), nullptr, 0);
        ID3D11Buffer* cbs[2] = { cbFrame.Get(), cbChunk.Get() }; ctx->VSSetConstantBuffers(0, 2, cbs); ctx->PSSetConstantBuffers(7, 1, cbFlat.GetAddressOf());
        for (const ScanSeen& sc : scanCands) {
            const WorldObject* o = nullptr; for (const WorldObject& q : objects) if (q.id == sc.id) { o = &q; break; }
            if (!o) continue;
            uint32_t c = sc.done ? visors.doneColor : sc.important ? visors.importantColor : visors.markColor;
            float k = sc.id == scanTargetId ? 1.25f : 1.f;
            float col[4] = { std::min(1.f, ((c >> 16) & 255) / 255.f * k), std::min(1.f, ((c >> 8) & 255) / 255.f * k), std::min(1.f, (c & 255) / 255.f * k), 1 };
            ctx->UpdateSubresource(cbFlat.Get(), 0, nullptr, col, 0, 0);
            if (o->kind == ObjKind::Enemy) DrawEnemy(*o, 0, camPos); else { DrawObject(*o, 0); DrawObject(*o, 1); }
        }
        ctx->RSSetState(rsCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        return true;
    }

void App::DrawScanMarkers(ImDrawList* dl) {   // the Scan Visor: a marker on everything scannable, the target with its progress
        if (!playMode || visor != 1 || paused || mapOpen || hideHud) return;
        float ui = settings.uiScale, t = (float)uiClock;
        auto col = [&](uint32_t c, float a) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); };
        for (const ScanSeen& s : scanCands) {
            ImVec2 p; if (!Project(s.c, p)) continue;
            uint32_t c = s.done ? visors.doneColor : s.important ? visors.importantColor : visors.markColor;
            bool tgt = s.id == scanTargetId; float r = (tgt ? 15.f : 9.f) * ui;
            ImVec2 d[4] = { ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y), ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y) };
            dl->AddQuad(d[0], d[1], d[2], d[3], col(c, 0.95f), 2.f * ui);
            if (!s.done) dl->AddQuadFilled(ImVec2(p.x, p.y - r * 0.4f), ImVec2(p.x + r * 0.4f, p.y), ImVec2(p.x, p.y + r * 0.4f), ImVec2(p.x - r * 0.4f, p.y), col(c, 0.8f));
            if (!tgt) continue;
            float R = 30 * ui, a0 = t * 2.f;   // turning brackets around the target
            for (int k = 0; k < 4; k++) { float a = a0 + k * 1.5708f; dl->PathArcTo(p, R, a, a + 0.7f, 10); dl->PathStroke(col(c, 0.9f), 0, 2.5f * ui); }
            if (scanProgress > 0) {   // the progress: a ring filling up
                dl->PathArcTo(p, R + 7 * ui, -1.5708f, -1.5708f + 6.2832f * std::clamp(scanProgress, 0.f, 1.f), 48); dl->PathStroke(col(c, 1), 0, 4 * ui);
                char pc[32]; snprintf(pc, sizeof pc, "%d%%", (int)(scanProgress * 100)); dl->AddText(ImVec2(p.x + R + 14 * ui, p.y - 8 * ui), col(c, 1), pc);
            } else {
                std::string label = s.done ? s.name : "Hold right mouse to scan";
                dl->AddText(ImVec2(p.x + R + 12 * ui, p.y - 8 * ui), col(c, 0.95f), label.c_str());
            }
        }
    }
