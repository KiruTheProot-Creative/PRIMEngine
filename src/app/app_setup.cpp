// app_setup.cpp : part of App (app.h)
#include "app.h"

void App::DrawGrass(const XMMATRIX& vp) {
        grassDrawn = grassBlades = 0; float maxDist = settings.grassDistance; if (maxDist <= 0 || !vsGrass) return;
        const int LOTS = 8; static thread_local std::vector<GrassInstGpu> lot[LOTS], inst; for (auto& l : lot) l.clear(); inst.clear();   // by how many blades they need (32, 64 .. 256)
        double reach = maxDist + CS; std::vector<std::pair<double, const std::pair<const I3, GpuChunk>*>> close;
        for (auto& kv : gpu) {
            if (kv.second.grass.empty() || kv.second.fadeGone || (!grassAll && (hizHiddenChunks.count(kv.first) || (caveOn && !CaveIn(kv.first))))) continue;   // (as the camera's view of the blocks)
            double ox = kv.first.x * (double)CS - camPos.x, oy = kv.first.y * (double)CS - camPos.y, oz = kv.first.z * (double)CS - camPos.z;
            double cx = ox + CS * 0.5, cy = oy + CS * 0.5, cz = oz + CS * 0.5, d2 = cx * cx + cy * cy + cz * cz; if (d2 > reach * reach) continue;
            if (!grassAll && !BoxVisible(vp, (float)ox - 1, (float)oy - 1, (float)oz - 1, (float)CS + 3)) continue;
            close.push_back({ d2, &kv });
        }
        std::sort(close.begin(), close.end(), [](const auto& a, const auto& b) { return a.first < b.first; });   // (the nearest first: they hide the ones behind)
        for (const auto& c : close) {
            const auto& kv = *c.second; double ox = kv.first.x * (double)CS - camPos.x, oy = kv.first.y * (double)CS - camPos.y, oz = kv.first.z * (double)CS - camPos.z;
            for (const GrassTop& t : kv.second.grass) {
                float px = (float)(ox + t.x), py = (float)(oy + t.y), pz = (float)(oz + t.z);
                float dx = px + 0.5f, dy = py + 0.5f, dz = pz + 0.5f, d2 = dx * dx + dy * dy + dz * dz; if (d2 > maxDist * maxDist) continue;
                if (!grassAll && !BoxVisible(vp, px - 0.8f, py - 0.6f, pz - 0.8f, 3.2f)) continue;
                const float fade = std::clamp((maxDist - std::sqrt(d2)) / std::max(maxDist * 0.3f, 1.f), 0.f, 1.f), need = t.density / 255.f * (0.4f + 0.6f * fade) * 256; if (fade <= 0) continue;   // (as VS_Grass works it out)
                GrassInstGpu g{ { px, py, pz, (float)t.face }, { t.layer, (uint32_t)t.height | ((uint32_t)t.density << 8) | ((uint32_t)t.edges << 16), t.lit, t.corners }, { t.quad[0], t.quad[1], t.quad[2], t.flat }, { t.uv[0], t.uv[1], 0, 0 } };
                lot[grassAll ? LOTS - 1 : std::clamp((int)((need + 1) / 32), 0, LOTS - 1)].push_back(g); grassBlades += (int)need;
            }
        }
        for (int k = LOTS - 1; k >= 0; k--) inst.insert(inst.end(), lot[k].begin(), lot[k].end());
        if (inst.empty()) return;
        if (inst.size() > grassCap) { grassCap = (UINT)std::max<size_t>(inst.size() * 3 / 2, 1024); grassBuf = MakeStructured(grassCap, sizeof(GrassInstGpu), grassSRV); }
        Upload(grassBuf.Get(), inst.data(), inst.size() * sizeof(GrassInstGpu));
        ctx->IASetInputLayout(nullptr); ctx->RSSetState(rsNoCull.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsGrass.Get(), nullptr, 0); ctx->PSSetShader(psGrass.Get(), nullptr, 0);
        ctx->VSSetShaderResources(56, 1, grassSRV.GetAddressOf()); ctx->VSSetShaderResources(123, 1, chunkSRV.GetAddressOf());
        size_t at = 0;
        for (int k = LOTS - 1; k >= 0; k--) { if (lot[k].empty()) continue;   // (each lot only as many blades as it can need)
            ChunkCB cc{}; cc.offset[0] = (float)at; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
            ctx->DrawInstanced((UINT)((k + 1) * 32 * 6), (UINT)lot[k].size(), 0, 0); at += lot[k].size(); }
        grassDrawn = (int)inst.size();
        ID3D11ShaderResourceView* n1 = nullptr; ctx->VSSetShaderResources(56, 1, &n1);
        ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0); ctx->RSSetState(rsCull.Get());   // (back to the world's blocks)
    }

void App::EnsureReflLow(int w, int h) {
        if (reflLowTex && w == reflLowW && h == reflLowH) return;
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        reflLowTex.Reset(); reflLowRTV.Reset(); reflLowSRV.Reset();
        HR(dev->CreateTexture2D(&d, nullptr, &reflLowTex)); HR(dev->CreateRenderTargetView(reflLowTex.Get(), nullptr, &reflLowRTV)); HR(dev->CreateShaderResourceView(reflLowTex.Get(), nullptr, &reflLowSRV));
        D3D11_TEXTURE2D_DESC dz = d; dz.Format = DXGI_FORMAT_R32_FLOAT;
        for (int k = 0; k < 2; k++) {   // (the memory for reusing them: the same size)
            reflHistTex[k].Reset(); reflHistRTV[k].Reset(); reflHistSRV[k].Reset(); reflHistZTex[k].Reset(); reflHistZRTV[k].Reset(); reflHistZSRV[k].Reset();
            HR(dev->CreateTexture2D(&d, nullptr, &reflHistTex[k])); HR(dev->CreateRenderTargetView(reflHistTex[k].Get(), nullptr, &reflHistRTV[k])); HR(dev->CreateShaderResourceView(reflHistTex[k].Get(), nullptr, &reflHistSRV[k]));
            HR(dev->CreateTexture2D(&dz, nullptr, &reflHistZTex[k])); HR(dev->CreateRenderTargetView(reflHistZTex[k].Get(), nullptr, &reflHistZRTV[k])); HR(dev->CreateShaderResourceView(reflHistZTex[k].Get(), nullptr, &reflHistZSRV[k]));
        }
        reflHistOk = false;
        reflLowW = w; reflLowH = h;
    }

void App::EnsureProbes(int spacing) {   // the atlas: 32 x 16 x 32 probes, six sides each; made again (empty) when the spacing changes
        if (probeTex[0] && probeSpacing == spacing) return;
        const int W = 32 * 6, H = 16 * 32;
        std::vector<float> init((size_t)W * H * 4, 0.f); for (size_t k = 3; k < init.size(); k += 4) init[k] = -1;   // (nothing known yet)
        D3D11_TEXTURE2D_DESC d{}; d.Width = W; d.Height = H; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{ init.data(), (UINT)W * 16, 0 };
        for (int k = 0; k < 2; k++) { probeTex[k].Reset(); probeRTV[k].Reset(); probeSRV[k].Reset(); HR(dev->CreateTexture2D(&d, &sd, &probeTex[k])); HR(dev->CreateRenderTargetView(probeTex[k].Get(), nullptr, &probeRTV[k])); HR(dev->CreateShaderResourceView(probeTex[k].Get(), nullptr, &probeSRV[k])); }
        probeSpacing = spacing; probeCur = 0;
    }

std::string App::CurrentLookName() const {   // the zone you are in (when it has its own look), else the world's
        if (const AmbientSettings* a = AmbientAt(camPos)) if (!a->look.empty()) return a->look;   // an ambient light's room (or a room's own)
        if (envState.inZone) for (const auto& z : info.zones) if (z.name == envState.zoneName && !z.look.empty()) return z.look;
        return info.look;
    }

bool App::AmbientSettingsUI(AmbientSettings& A, bool room) {   // an ambient light's settings (an object's, or a room's own)
        AmbientSettings before = A;
        if (!room) {
        Hint("Fills the room it stands in - through the air, up to walls, doors and its reach - with its own light from each direction, its own fog and its own colour look while you are in it. Doors stop it (it spills a few blocks through them, so rooms change softly). Lamps, lava and the sun come on top.");
        }
        // your presets: it can follow one (editing it here then changes the preset, and everything that follows it)
        AmbientSettings* linked = nullptr; for (AmbientPreset& p : ambPresets) if (!A.preset.empty() && p.name == A.preset) linked = &p.s;
        AmbientSettings& E = linked ? *linked : A; AmbientSettings beforeE = E;
        {
            std::string cur = linked ? "follows: " + A.preset : "(its own)";
            Prop("Preset"); ImGui::SetNextItemWidth(-1);
            if (ImGui::BeginCombo("##ambp", cur.c_str())) {
                if (ImGui::Selectable("(its own)", !linked)) { if (linked) { std::string lk = A.preset; float rc = A.reach; int bl = A.blend; A = *linked; A.reach = rc; A.blend = bl; A.preset.clear(); (void)lk; } }
                if (!ambPresets.empty()) ImGui::SeparatorText("Yours (follow it)");
                for (AmbientPreset& p : ambPresets) if (ImGui::Selectable(p.name.c_str(), linked == &p.s)) A.preset = p.name;
                ImGui::SeparatorText("Ready-made (a copy)");
                for (int i = 0; ambientPresetName(i); i++) if (ImGui::Selectable(ambientPresetName(i))) { std::string lk = A.look; float rc = A.reach; int bl = A.blend; A = ambientPreset(i); A.look = lk; A.reach = rc; A.blend = bl; A.preset.clear(); }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Yours: it follows the preset - change the preset once, every light and room that follows it changes.\nReady-made: its settings are copied in.");
            static char newName[64] = "";
            if (ImGui::SmallButton(linked ? "Save as another preset..." : "Save as a preset...")) { std::snprintf(newName, sizeof newName, "%s", linked ? (A.preset + " 2").c_str() : "My preset"); ImGui::OpenPopup("##newambp"); }
            if (ImGui::BeginPopup("##newambp")) {
                ImGui::TextUnformatted("Name:"); ImGui::SetNextItemWidth(220 * settings.uiScale);
                if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
                bool ok = ImGui::InputText("##nm", newName, sizeof newName, ImGuiInputTextFlags_EnterReturnsTrue);
                ok |= ImGui::Button("Save"); ImGui::SameLine(); if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
                if (ok && newName[0]) {
                    std::string n = newName; AmbientSettings v = E; v.preset.clear();
                    bool found = false; for (AmbientPreset& p : ambPresets) if (p.name == n) { p.s = v; found = true; }
                    if (!found) ambPresets.push_back({ n, v });
                    A.preset = n; ambPresetsDirty = true; ImGui::CloseCurrentPopup(); ImGui::EndPopup(); return true;   // (the list changed: nothing more this frame)
                }
                ImGui::EndPopup();
            }
            if (linked) {
                ImGui::SameLine(); if (ImGui::SmallButton("Stop following")) { float rc = A.reach; int bl = A.blend; A = *linked; A.reach = rc; A.blend = bl; A.preset.clear(); return true; }
                ImGui::SameLine(); if (ImGui::SmallButton("Delete the preset")) { DeleteAmbientPreset(A.preset); return true; }
                ImGui::TextColored(ImVec4(0.55f, 0.85f, 1, 1), "Changes below change the preset \"%s\" (%d use it).", A.preset.c_str(), AmbientPresetUsers(A.preset));
            }
        }
        auto col = [&](const char* label, const char* id, uint32_t& c) {
            float f[3] = { ((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f };
            Prop(label); if (ImGui::ColorEdit3(id, f, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel)) c = ((uint32_t)std::lround(f[0] * 255) << 16) | ((uint32_t)std::lround(f[1] * 255) << 8) | (uint32_t)std::lround(f[2] * 255);
        };
        col("Light from above", "##amu", E.up); col("Light from below", "##amd", E.down);
        col("From the north (-Z)", "##amn", E.north); col("From the south (+Z)", "##ams", E.south); col("From the east (+X)", "##ame", E.east); col("From the west (-X)", "##amw", E.west);
        if (ImGui::SmallButton("Sides: all like north")) { E.south = E.east = E.west = E.north; }
        Prop("Strength"); ImGui::SetNextItemWidth(-1); ImGui::SliderFloat("##amst", &E.strength, 0, 4, "%.2f");
        Prop("Instead of the sky's light"); ImGui::SetNextItemWidth(-1); ImGui::SliderFloat("##ammx", &E.mix, 0, 1, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("1: inside, only its own light (like a closed room). 0: it only adds to the sky's light.");
        col("Fog colour", "##amfc", E.fog);
        Prop("Fog"); ImGui::SetNextItemWidth(-1); ImGui::SliderFloat("##amfa", &E.fogAmount, 0, 1, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Its room's own haze (with Smooth fog on): it stops at the doors too.");
        Prop("Colour look inside"); if (ImGui::BeginCombo("##aml", E.look.empty() ? "(the world's / the zone's)" : E.look.c_str())) {
            if (ImGui::Selectable("(the world's / the zone's)", E.look.empty())) E.look.clear();
            for (const auto& n : looks.names()) if (ImGui::Selectable(n.c_str(), E.look == n)) E.look = n;
            ImGui::EndCombo();
        }
        if (!room) {
            Prop("Reach"); ImGui::SetNextItemWidth(-1); ImGui::SliderFloat("##amr", &A.reach, 4, 128, "%.0f blocks");
            Prop("Soft edge"); ImGui::SetNextItemWidth(-1); ImGui::SliderInt("##amb", &A.blend, 0, 8, "%d blocks");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("How far it spills through doorways and openings, fading: walking into the next room changes the light softly.");
            ImGui::Checkbox("Shines through glass##amg", &A.throughGlass);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: glass walls (and grates, leaf blocks) stop it like any wall - the room behind keeps its own light.\nOn: it fills on through them. Plants never stop it.");
        }
        auto diff = [](const AmbientSettings& A, const AmbientSettings& B) {
            return A.up != B.up || A.down != B.down || A.north != B.north || A.south != B.south || A.east != B.east || A.west != B.west || A.strength != B.strength || A.mix != B.mix
                || A.fog != B.fog || A.fogAmount != B.fogAmount || A.reach != B.reach || A.blend != B.blend || A.throughGlass != B.throughGlass || A.look != B.look || A.preset != B.preset; };
        if (linked && diff(E, beforeE)) ambPresetsDirty = true;
        return diff(A, before) || (linked && diff(E, beforeE));
    }

const AmbientSettings& App::AmbEff(const AmbientSettings& A) const {   // what a light / room really uses (its preset's, if it follows one)
        if (!A.preset.empty()) for (const AmbientPreset& p : ambPresets) if (p.name == A.preset) return p.s;
        return A;
    }

int App::AmbientPresetUsers(const std::string& n) const {
        int k = 0; for (const WorldObject& o : objects) if (o.kind == ObjKind::Ambient && o.ambient.preset == n) k++;
        return k;
    }

void App::DeleteAmbientPreset(const std::string& n) {   // the ones following it keep a copy of it
        const AmbientPreset* p = nullptr; for (const AmbientPreset& q : ambPresets) if (q.name == n) p = &q; if (!p) return;
        auto keep = [&](AmbientSettings& A) { if (A.preset != n) return; float rc = A.reach; int bl = A.blend; A = p->s; A.reach = rc; A.blend = bl; A.preset.clear(); };
        for (WorldObject& o : objects) if (o.kind == ObjKind::Ambient) keep(o.ambient);
        ambPresets.erase(std::remove_if(ambPresets.begin(), ambPresets.end(), [&](const AmbientPreset& q) { return q.name == n; }), ambPresets.end());
        ambPresetsDirty = true; Toast("Preset deleted (the lights that followed it keep its settings)");
    }

void App::AmbientInspector(WorldObject& o) {
        ImGui::SeparatorText("Ambient light");
        Hint("Tip: a room can have its own ambient light too (the Rooms window): it fills exactly that room, no reach to set.");
        AmbientSettingsUI(o.ambient, false);
        auto it = ambRt.find(o.id);
        if (it != ambRt.end()) {
            if (it->second.fill->stuck) {
                ImGui::TextColored(ImVec4(1, 0.6f, 0.3f, 1), "It stands inside blocks (no air within 6 blocks).");
                if (ImGui::SmallButton("Move it to the nearest air")) {
                    I3 c{ ifloor(o.pos.x), ifloor(o.pos.y), ifloor(o.pos.z) }; bool done = false;
                    for (int r = 1; r <= 24 && !done; r++) for (int dy = -r; dy <= r && !done; dy++) for (int dz = -r; dz <= r && !done; dz++) for (int dx = -r; dx <= r && !done; dx++) {
                        if (std::max({ std::abs(dx), std::abs(dy), std::abs(dz) }) != r) continue;
                        BlockId v = world->get(c.x + dx, c.y + dy, c.z + dz); if (v != AIR && reg.get(v).solid && !reg.get(v).liquid) continue;
                        o.pos = { c.x + dx + 0.5, (double)(c.y + dy), c.z + dz + 0.5 }; done = true;
                    }
                    if (!done) Toast("No air nearby");
                }
            }
            else { const AmbientFill& f = *it->second.fill; ImGui::TextDisabled("Fills %zu blocks of air (%d x %d x %d)", f.cells.size(), f.hi.x - f.lo.x + 1, f.hi.y - f.lo.y + 1, f.hi.z - f.lo.z + 1); }
        }
    }

WeatherLook App::EffWeather() const {
        WeatherLook w = weather.now; const EnvLook& E = envState.now; float a = E.atmosphere;
        w.cover *= E.clouds * a; w.dim *= a; w.dark *= a; w.strikesPerMin *= a;
        if (E.cold > 0.5f) { w.snow = std::max(w.snow, w.rain); w.rain = 0; }
        w.rain *= a; w.snow *= a; w.wind *= a;
        return w;
    }

void App::SetTextureSharpness(float bias) {   // PrimeScaler below 100%: the textures pick their detail as if drawn at the screen's size (pixel art stays crisp)
        if (std::fabs(bias - sampBias) < 1e-3f && sampBlocks) return;
        sampBias = bias;
        D3D11_SAMPLER_DESC sm{}; sm.Filter = D3D11_FILTER_MIN_MAG_POINT_MIP_LINEAR; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; sm.MaxLOD = D3D11_FLOAT32_MAX; sm.MipLODBias = bias;
        ComPtr<ID3D11SamplerState> s; if (SUCCEEDED(dev->CreateSamplerState(&sm, &s))) sampBlocks = s;
    }      // ... with clouds and fog

void App::MakeDisplayTargets() {   // at the screen's size: the picture the editor shows / a screen's world background, the HUD's depth, and the scaled world before it is fitted
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)rw; d.Height = (UINT)rh; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (sceneSRV) retired.push_back(sceneSRV);
        sceneTex.Reset(); sceneRTV.Reset(); sceneSRV.Reset(); HR(dev->CreateTexture2D(&d, nullptr, &sceneTex)); HR(dev->CreateRenderTargetView(sceneTex.Get(), nullptr, &sceneRTV)); HR(dev->CreateShaderResourceView(sceneTex.Get(), nullptr, &sceneSRV));
        D3D11_TEXTURE2D_DESC z = d; z.Format = DXGI_FORMAT_D32_FLOAT; z.BindFlags = D3D11_BIND_DEPTH_STENCIL; ComPtr<ID3D11Texture2D> zt; HR(dev->CreateTexture2D(&z, nullptr, &zt)); dispDSV.Reset(); HR(dev->CreateDepthStencilView(zt.Get(), nullptr, &dispDSV));
        dispDW = rw; dispDH = rh;
        D3D11_TEXTURE2D_DESC u = d; u.Width = (UINT)std::max(16, sceneW); u.Height = (UINT)std::max(16, sceneH); upSrc = BloomLevel{}; upSrc.w = (int)u.Width; upSrc.h = (int)u.Height;
        HR(dev->CreateTexture2D(&u, nullptr, &upSrc.tex)); HR(dev->CreateRenderTargetView(upSrc.tex.Get(), nullptr, &upSrc.rtv)); HR(dev->CreateShaderResourceView(upSrc.tex.Get(), nullptr, &upSrc.srv));
    }

void App::Init() {
        DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount = 3; sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd; sd.SampleDesc.Count = 1; sd.Windowed = TRUE; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        {   // VSync off: really off (the screen may tear) where Windows allows it
            ComPtr<IDXGIFactory1> f1; ComPtr<IDXGIFactory5> f5; BOOL ok = FALSE;
            if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f1))) && SUCCEEDED(f1.As(&f5)) && SUCCEEDED(f5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &ok, sizeof ok)) && ok) tearing = true;
            if (tearing) sd.Flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
        }
        D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0, got;
        if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, driverVariant == 1 ? D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS : 0, &fl, 1, D3D11_SDK_VERSION, &sd, &swap, &dev, &got, &ctx))) {
            driverName = "software (WARP)";   // no usable graphics card (e.g. the build machine): Windows draws it on the processor
            HR(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, &fl, 1, D3D11_SDK_VERSION, &sd, &swap, &dev, &got, &ctx));
        }
        {   // how much memory the graphics card has (baked lamp shadows use up to an eighth of it)
            ComPtr<IDXGIDevice> dd; ComPtr<IDXGIAdapter> ad; DXGI_ADAPTER_DESC desc{};
            if (SUCCEEDED(dev.As(&dd)) && SUCCEEDED(dd->GetAdapter(&ad)) && SUCCEEDED(ad->GetDesc(&desc))) vramBytes = desc.DedicatedVideoMemory;
        }
        MakeBackbuffer(); rw = cw; rh = ch; MakeTargets();

        LogI("Memory before the shaders: " + MemoryLine());
        std::string src = ReadShader("block.hlsl");
        PrecompileShaders(src);   // (all at once on every core; after the first start they come from the cache)
        auto vb = Compile(src, "VS_Block", "vs_5_0"); HR(dev->CreateVertexShader(vb->GetBufferPointer(), vb->GetBufferSize(), nullptr, &vsBlock));
        auto b = Compile(src, "PS_Opaque", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psOpaque));
        b = Compile(src, "PS_Cutout", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psCutout));
        b = Compile(src, "PS_Ghost", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psGhost));
        b = Compile(src, "VS_Shadow", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsShadow));
        b = Compile(src, "PS_ShadowCutout", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psShadowCut));
        b = Compile(src, "PS_CutoutDepth", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psCutoutDepth));
        b = Compile(src, "PS_FadeDepth", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psFadeDepth));
        b = Compile(src, "PS_Volume", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psVolume));
        b = Compile(src, "PS_FogGrid", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psFogGrid));
        b = Compile(src, "PS_HiZ", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psHiZ));
        b = Compile(src, "PS_HillFog", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psHillFog));
        b = Compile(src, "PS_VolumeLow", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psVolumeLow));
        b = Compile(src, "PS_BloomDown", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psBloomDown));
        b = Compile(src, "PS_BloomUp", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psBloomUp));
        b = Compile(src, "VS_SkyMap", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsSkyMap));
        b = Compile(src, "VS_WaterMap", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsWaterMap));
        b = Compile(src, "VS_Rain", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsRain));
        b = Compile(src, "VS_RainFar", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsRainFar));
        b = Compile(src, "VS_Drips", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsDrips));
        b = Compile(src, "VS_Dust", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsDust));
        b = Compile(src, "PS_Rain", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psRain));
        b = Compile(src, "PS_Bolt", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psBolt));
        {   // "what is above": a depth picture of the world seen from straight above (512 x 512 over 128 x 128 blocks)
            D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = 512; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R32_TYPELESS; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture2D(&d, nullptr, &skyMapTex));
            D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D; HR(dev->CreateDepthStencilView(skyMapTex.Get(), &dv, &skyMapDSV));
            D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_FLOAT; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = 1; HR(dev->CreateShaderResourceView(skyMapTex.Get(), &sv, &skyMapSRV));
            HR(dev->CreateTexture2D(&d, nullptr, &waterMapTex));   // the water map: the same size, only the water's tops (caustics, light shafts)
            HR(dev->CreateDepthStencilView(waterMapTex.Get(), &dv, &waterMapDSV)); HR(dev->CreateShaderResourceView(waterMapTex.Get(), &sv, &waterMapSRV));
        }
        { auto g = Compile(src, "VS_Grass", "vs_5_0"); HR(dev->CreateVertexShader(g->GetBufferPointer(), g->GetBufferSize(), nullptr, &vsGrass));
          g = Compile(src, "PS_Grass", "ps_5_0"); HR(dev->CreatePixelShader(g->GetBufferPointer(), g->GetBufferSize(), nullptr, &psGrass)); }
        b = Compile(src, "PS_Reflect", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psReflect));
        b = Compile(src, "PS_ReflComp", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psReflComp));
        b = Compile(src, "PS_ReflTemp", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psReflTemp));
        b = Compile(src, "PS_AA", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psAA));
        b = Compile(src, "PS_Upscale", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psUpscale));
        b = Compile(src, "PS_UpscalePoint", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psUpscalePoint));
        b = Compile(src, "VS_Particle", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsParticle));
        { D3D11_INPUT_ELEMENT_DESC pe[] = {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 2, DXGI_FORMAT_R32G32B32_FLOAT, 0, 52, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
          HR(dev->CreateInputLayout(pe, 5, b->GetBufferPointer(), b->GetBufferSize(), &layoutParticle)); }
        b = Compile(src, "PS_Particle", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psParticle));
        b = Compile(src, "VS_Preview", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsPreview));
        b = Compile(src, "PS_Preview", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psPreview));
        InitAudio();
        b = Compile(src, "PS_AO", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psAO));
        b = Compile(src, "PS_AOApply", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psAOApply));
        b = Compile(src, "PS_AOBlur", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psAOBlur));
        b = Compile(src, "PS_PrimeScale", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psPrimeScale));
        b = Compile(src, "PS_PrimeSharpen", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psPrimeSharpen));
        b = Compile(src, "PS_FocusDown", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psFocusDown));
        b = Compile(src, "PS_FocusBlur", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psFocusBlur));
        b = Compile(src, "PS_FocusMix", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psFocusMix));
        b = Compile(src, "PS_MotionBlur", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psMotionBlur));
        b = Compile(src, "PS_Water", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psWater));
        b = Compile(src, "PS_Post", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psPost));
        MakeLightResources();
        b = Compile(src, "PS_BlurComp", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psBlurComp));
        b = Compile(src, "PS_GI", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psGI));
        b = Compile(src, "PS_GIApply", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psGIApply));
        b = Compile(src, "PS_GITemp", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psGITemp));
        b = Compile(src, "PS_ProbeUpdate", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psProbeUpdate));
        b = Compile(src, "VS_Cockpit", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsCockpit));
        b = Compile(src, "PS_CockpitGlow", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psCockpitGlow)); b = Compile(src, "VS_CockpitGlow", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsCockpitGlow));
        { D3D11_BUFFER_DESC d{}; d.ByteWidth = 2048 * sizeof(PVtx); d.Usage = D3D11_USAGE_DYNAMIC; d.BindFlags = D3D11_BIND_VERTEX_BUFFER; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; HR(dev->CreateBuffer(&d, nullptr, &vbCockpitGlow)); }
        b = Compile(src, "PS_Cockpit", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psCockpit));
        b = Compile(src, "PS_HudDepth", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psHudDepth));
        b = Compile(src, "PS_CockpitDepth", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psCockpitDepth));
        NumberBuffer(sizeof(CockpitCB), cbCockpit, cockpitNumSRV);
        b = Compile(src, "PS_LumLog", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psLumLog));
        b = Compile(src, "PS_Adapt", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psAdapt));
        {   // eye adaptation: the picture's brightness (256x256 with mips: the last one is the average) and the eye (1x1, two of them, back and forth)
            D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = 256; d.MipLevels = 0; d.ArraySize = 1; d.Format = DXGI_FORMAT_R16G16_FLOAT; d.SampleDesc.Count = 1;
            d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
            HR(dev->CreateTexture2D(&d, nullptr, &lumTex)); HR(dev->CreateRenderTargetView(lumTex.Get(), nullptr, &lumRTV)); HR(dev->CreateShaderResourceView(lumTex.Get(), nullptr, &lumSRV));
            d.Width = d.Height = 1; d.MipLevels = 1; d.Format = DXGI_FORMAT_R32_FLOAT; d.MiscFlags = 0;
            for (int k = 0; k < 2; k++) { HR(dev->CreateTexture2D(&d, nullptr, &adaptTex[k])); HR(dev->CreateRenderTargetView(adaptTex[k].Get(), nullptr, &adaptRTV[k])); HR(dev->CreateShaderResourceView(adaptTex[k].Get(), nullptr, &adaptSRV[k]));
                                          const float z[4] = { 0, 0, 0, 0 }; ctx->ClearRenderTargetView(adaptRTV[k].Get(), z); }
        }
        b = Compile(src, "VS_Sky", "vs_5_0"); HR(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vsSky));
        b = Compile(src, "PS_Sky", "ps_5_0"); HR(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &psSky));
        D3D11_INPUT_ELEMENT_DESC el[] = {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "TEXCOORD", 2, DXGI_FORMAT_R32_UINT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 3, DXGI_FORMAT_R32_UINT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 4, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1 },   // (slot 1: the world chunks' origins, one per draw; nothing bound: zeros)
            { "TEXCOORD", 5, DXGI_FORMAT_R32G32B32_UINT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0 },   // (connected textures)
            { "TEXCOORD", 6, DXGI_FORMAT_R32_UINT, 0, 44, D3D11_INPUT_PER_VERTEX_DATA, 0 } };      // (an overlay texture)
        HR(dev->CreateInputLayout(el, 8, vb->GetBufferPointer(), vb->GetBufferSize(), &layout));
        auto cb = [&](UINT size, ComPtr<ID3D11Buffer>& out) { D3D11_BUFFER_DESC d{}; d.ByteWidth = size; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_CONSTANT_BUFFER; HR(dev->CreateBuffer(&d, nullptr, &out)); };
        MakeFrameBlocks(); NumberBuffer(sizeof(ChunkCB), cbChunk, chunkSRV); cb(sizeof(PreviewCB), cbPreview); NumberBuffer(sizeof(MeshMatCB), cbMeshMat, meshMatSRV); cb(sizeof(VisorCB), cbVisor); cb(sizeof(LookCB), cbLook);

        D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_BACK; rd.FrontCounterClockwise = FALSE; rd.DepthClipEnable = TRUE; HR(dev->CreateRasterizerState(&rd, &rsCull));
        rd.CullMode = D3D11_CULL_FRONT; HR(dev->CreateRasterizerState(&rd, &rsCullFront));   // mirrored views turn every triangle around
        rd.CullMode = D3D11_CULL_NONE; HR(dev->CreateRasterizerState(&rd, &rsNoCull));   // full-screen passes (sky, final picture)
        rd.SlopeScaledDepthBias = 1.5f; rd.DepthClipEnable = FALSE; HR(dev->CreateRasterizerState(&rd, &rsShadow));
        rd.DepthClipEnable = TRUE; HR(dev->CreateRasterizerState(&rd, &rsLightShadow));   // lamps' shadows: what is nearer than the view's start is left out (a lamp block's own faces), not pressed flat onto it
        { D3D11_RASTERIZER_DESC gd{}; gd.FillMode = D3D11_FILL_SOLID; gd.CullMode = D3D11_CULL_BACK; gd.DepthClipEnable = TRUE; gd.DepthBias = -64; gd.SlopeScaledDepthBias = -1.5f; HR(dev->CreateRasterizerState(&gd, &rsGhostBias)); }   // build-mode previews: pulled a little toward you (they sit on the blocks they replace)
        D3D11_DEPTH_STENCIL_DESC dd{}; dd.DepthEnable = TRUE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL; HR(dev->CreateDepthStencilState(&dd, &dsOn));
        dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; HR(dev->CreateDepthStencilState(&dd, &dsTestOnly));
        dd.DepthEnable = FALSE; HR(dev->CreateDepthStencilState(&dd, &dsOff));
        D3D11_BLEND_DESC bd{}; bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL; HR(dev->CreateBlendState(&bd, &bsOff));
        auto& rt = bd.RenderTarget[0]; rt.BlendEnable = TRUE; rt.SrcBlend = D3D11_BLEND_SRC_ALPHA; rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOp = D3D11_BLEND_OP_ADD;
        rt.SrcBlendAlpha = D3D11_BLEND_ONE; rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOpAlpha = D3D11_BLEND_OP_ADD; HR(dev->CreateBlendState(&bd, &bsAlpha));
        rt.SrcBlend = rt.DestBlend = rt.SrcBlendAlpha = rt.DestBlendAlpha = D3D11_BLEND_ONE; HR(dev->CreateBlendState(&bd, &bsAdd));
        rt.SrcBlend = D3D11_BLEND_ONE; rt.DestBlend = D3D11_BLEND_SRC_ALPHA; rt.SrcBlendAlpha = D3D11_BLEND_ZERO; rt.DestBlendAlpha = D3D11_BLEND_SRC_ALPHA; HR(dev->CreateBlendState(&bd, &bsAir));   // (air in front of air: what it adds, and what it lets through of the rest)
        rt.BlendEnable = FALSE; rt.RenderTargetWriteMask = 0; HR(dev->CreateBlendState(&bd, &bsNoColor)); rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;   // depth only
        D3D11_SAMPLER_DESC sm{}; sm.Filter = D3D11_FILTER_MIN_MAG_POINT_MIP_LINEAR; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; sm.MaxLOD = D3D11_FLOAT32_MAX; HR(dev->CreateSamplerState(&sm, &sampBlocks));
        sm.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; HR(dev->CreateSamplerState(&sm, &sampPoint));
        sm.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; HR(dev->CreateSamplerState(&sm, &sampLinear));
        sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; HR(dev->CreateSamplerState(&sm, &sampClamp));
        {   // the cloud noise volume
            const int N = 64; std::vector<uint8_t> nz = makeCloudNoise(N);
            D3D11_TEXTURE3D_DESC td{}; td.Width = td.Height = td.Depth = N; td.MipLevels = 1; td.Format = DXGI_FORMAT_R8G8_UNORM; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA sd3{ nz.data(), N * 2, N * N * 2 }; ComPtr<ID3D11Texture3D> t3; HR(dev->CreateTexture3D(&td, &sd3, &t3)); HR(dev->CreateShaderResourceView(t3.Get(), nullptr, &noiseSRV));
        }
        D3D11_SAMPLER_DESC ss{}; ss.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT; ss.AddressU = ss.AddressV = ss.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
        ss.BorderColor[0] = ss.BorderColor[1] = ss.BorderColor[2] = ss.BorderColor[3] = 1; ss.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL; ss.MaxLOD = D3D11_FLOAT32_MAX; HR(dev->CreateSamplerState(&ss, &sampShadow));

        Shapes::get();   // prepares every shape in every rotation (a few milliseconds)
        UploadTextures();   // only the "missing" texture until a project is opened
        DragAcceptFiles(hwnd, TRUE);

        IMGUI_CHECKVERSION(); ImGui::CreateContext();
        {   // the menus' letters (assets\fonts, SIL Open Font License): the editor keeps ImGui's own font
            ImGuiIO& io = ImGui::GetIO(); io.Fonts->AddFontDefault();
            auto load = [&](const char* f) -> ImFont* { std::string p = ExeDir() + "assets\\fonts\\" + f, d;   // (a built game: from its pak)
                if (!vfsRead(p, d) || d.empty()) return nullptr; void* mem = IM_ALLOC(d.size()); memcpy(mem, d.data(), d.size()); return io.Fonts->AddFontFromMemoryTTF(mem, (int)d.size(), 18.f); };
            fontDisplay = load("ChakraPetch-SemiBold.ttf"); fontBody = load("Barlow-Medium.ttf"); fontMono = load("LiberationMono-Regular.ttf");
        }
        static std::string ini = ExeDir() + "imgui.ini"; ImGui::GetIO().IniFilename = gameOnly ? nullptr : ini.c_str();
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        ImGui::GetCurrentContext()->ConfigNavWindowingKeyNext = ImGui::GetCurrentContext()->ConfigNavWindowingKeyPrev = 0;   // (no Ctrl+Tab window switcher: Ctrl is sprint and Tab the menu, and it lays a white veil over everything)
        { ComPtr<IDXGIFactory> fac; if (SUCCEEDED(swap->GetParent(IID_PPV_ARGS(&fac)))) fac->MakeWindowAssociation(hwnd, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER); }   // (DirectX leaves the window alone: no Alt+Enter of its own)
        Style(); { ImVec4* c = ImGui::GetStyle().Colors; c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.02f, 0.02f, 0.03f, 0.55f); c[ImGuiCol_NavWindowingDimBg] = ImVec4(0, 0, 0, 0); }   // (behind a question: dark, not a white veil)
        ImGui_ImplWin32_Init(hwnd); ImGui_ImplDX11_Init(dev.Get(), ctx.Get());
        PadInit();   // (controllers)

        if (gameOnly) { settingsPath = savedDir + "\\settings.txt"; if (!settings.load(settingsPath)) settings.load(ExeDir() + "default_settings.txt"); }   // (a built game: the player's own, else the ones it was built with)
        else { settingsPath = ExeDir() + "settings.txt"; settings.load(settingsPath); Projects::migrateOld(ExeDir(), ProjectsRoot()); }   // the game\ and worlds\ folders from before projects become "My First Game"
        RAWINPUTDEVICE rid{ 0x01, 0x02, 0, hwnd }; RegisterRawInputDevices(&rid, 1, sizeof rid);   // raw mouse movement for looking around
        if (gameOnly) StartBuiltGame(); else RefreshProjects();
    }

void App::MakeTargets() {
        rw = std::max(16, rw); rh = std::max(16, rh);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        if (sceneSRV) retired.push_back(sceneSRV);
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)rw; d.Height = (UINT)rh; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R32_TYPELESS; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        depthTex.Reset(); dsv.Reset(); depthSRV.Reset(); HR(dev->CreateTexture2D(&d, nullptr, &depthTex));
        { D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D; HR(dev->CreateDepthStencilView(depthTex.Get(), &dv, &dsv));
          D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_FLOAT; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = 1; HR(dev->CreateShaderResourceView(depthTex.Get(), &sv, &depthSRV));
          depthCopy.Reset(); depthCopySRV.Reset(); depthCopyDSV.Reset(); depthCopyRODSV.Reset(); D3D11_TEXTURE2D_DESC cd = d; cd.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_DEPTH_STENCIL;
          HR(dev->CreateTexture2D(&cd, nullptr, &depthCopy)); HR(dev->CreateShaderResourceView(depthCopy.Get(), &sv, &depthCopySRV)); HR(dev->CreateDepthStencilView(depthCopy.Get(), &dv, &depthCopyDSV));
          dv.Flags = D3D11_DSV_READ_ONLY_DEPTH; HR(dev->CreateDepthStencilView(depthCopy.Get(), &dv, &depthCopyRODSV)); dv.Flags = 0; }   // (read-only: tested against and read at once - particles over water)
        d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        hdrTex.Reset(); hdrRTV.Reset(); hdrSRV.Reset();
        HR(dev->CreateTexture2D(&d, nullptr, &hdrTex)); HR(dev->CreateRenderTargetView(hdrTex.Get(), nullptr, &hdrRTV)); HR(dev->CreateShaderResourceView(hdrTex.Get(), nullptr, &hdrSRV));
        { D3D11_TEXTURE2D_DESC id = d; id.Format = DXGI_FORMAT_R11G11B10_FLOAT; indTex.Reset(); indRTV.Reset(); indSRV.Reset();
          HR(dev->CreateTexture2D(&id, nullptr, &indTex)); HR(dev->CreateRenderTargetView(indTex.Get(), nullptr, &indRTV)); HR(dev->CreateShaderResourceView(indTex.Get(), nullptr, &indSRV));
          { int div = VrBench() ? 4 : std::clamp((int)std::lround(rh / 720.0), 2, 4); lowW = std::max(1, rw / div); lowH = std::max(1, rh / div); }   // (the smaller pictures' size)
          id.Width = (UINT)lowW; id.Height = (UINT)lowH; id.Format = DXGI_FORMAT_R8_UNORM; aoTex.Reset(); aoRTV.Reset(); aoSRV.Reset(); aoTex2.Reset(); aoRTV2.Reset(); aoSRV2.Reset();
          HR(dev->CreateTexture2D(&id, nullptr, &aoTex)); HR(dev->CreateRenderTargetView(aoTex.Get(), nullptr, &aoRTV)); HR(dev->CreateShaderResourceView(aoTex.Get(), nullptr, &aoSRV));
          HR(dev->CreateTexture2D(&id, nullptr, &aoTex2)); HR(dev->CreateRenderTargetView(aoTex2.Get(), nullptr, &aoRTV2)); HR(dev->CreateShaderResourceView(aoTex2.Get(), nullptr, &aoSRV2));   // (blurred)
          id.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; volLowTex.Reset(); volLowRTV.Reset(); volLowSRV.Reset();   // the air: what it adds, what it lets through
          HR(dev->CreateTexture2D(&id, nullptr, &volLowTex)); HR(dev->CreateRenderTargetView(volLowTex.Get(), nullptr, &volLowRTV)); HR(dev->CreateShaderResourceView(volLowTex.Get(), nullptr, &volLowSRV)); }
        reflTex.Reset(); reflRTV.Reset(); reflSRV.Reset();
        HR(dev->CreateTexture2D(&d, nullptr, &reflTex)); HR(dev->CreateRenderTargetView(reflTex.Get(), nullptr, &reflRTV)); HR(dev->CreateShaderResourceView(reflTex.Get(), nullptr, &reflSRV));
        { D3D11_TEXTURE2D_DESC sd2 = d; sd2.Format = DXGI_FORMAT_R8G8B8A8_UNORM; surfTex.Reset(); surfRTV.Reset(); surfSRV.Reset();
          HR(dev->CreateTexture2D(&sd2, nullptr, &surfTex)); HR(dev->CreateRenderTargetView(surfTex.Get(), nullptr, &surfRTV)); HR(dev->CreateShaderResourceView(surfTex.Get(), nullptr, &surfSRV));
          albTex.Reset(); albRTV.Reset(); albSRV.Reset(); HR(dev->CreateTexture2D(&sd2, nullptr, &albTex)); HR(dev->CreateRenderTargetView(albTex.Get(), nullptr, &albRTV)); HR(dev->CreateShaderResourceView(albTex.Get(), nullptr, &albSRV));
          D3D11_TEXTURE2D_DESC gd = d; gd.Width = (UINT)lowW; gd.Height = (UINT)lowH; gd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
          giTex.Reset(); giRTV.Reset(); giSRV.Reset(); HR(dev->CreateTexture2D(&gd, nullptr, &giTex)); HR(dev->CreateRenderTargetView(giTex.Get(), nullptr, &giRTV)); HR(dev->CreateShaderResourceView(giTex.Get(), nullptr, &giSRV));
          for (int k = 0; k < 2; k++) { giHistTex[k].Reset(); giHistRTV[k].Reset(); giHistSRV[k].Reset(); HR(dev->CreateTexture2D(&gd, nullptr, &giHistTex[k])); HR(dev->CreateRenderTargetView(giHistTex[k].Get(), nullptr, &giHistRTV[k])); HR(dev->CreateShaderResourceView(giHistTex[k].Get(), nullptr, &giHistSRV[k])); }
          giHistOk = false; }
        {   // the mirror view: half size, own depth
            D3D11_TEXTURE2D_DESC md = d; md.Width = std::max<UINT>(1, d.Width / 2); md.Height = std::max<UINT>(1, d.Height / 2);
            mirTex.Reset(); mirRTV.Reset(); mirSRV.Reset(); mirDepth.Reset(); mirDSV.Reset();
            HR(dev->CreateTexture2D(&md, nullptr, &mirTex)); HR(dev->CreateRenderTargetView(mirTex.Get(), nullptr, &mirRTV)); HR(dev->CreateShaderResourceView(mirTex.Get(), nullptr, &mirSRV));
            md.Format = DXGI_FORMAT_D32_FLOAT; md.BindFlags = D3D11_BIND_DEPTH_STENCIL; HR(dev->CreateTexture2D(&md, nullptr, &mirDepth)); HR(dev->CreateDepthStencilView(mirDepth.Get(), nullptr, &mirDSV));
        }
        volTex.Reset(); volRTV.Reset(); volSRV.Reset();
        HR(dev->CreateTexture2D(&d, nullptr, &volTex)); HR(dev->CreateRenderTargetView(volTex.Get(), nullptr, &volRTV)); HR(dev->CreateShaderResourceView(volTex.Get(), nullptr, &volSRV));
        { D3D11_TEXTURE2D_DESC sd3 = d; sd3.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sceneTex.Reset(); sceneRTV.Reset(); sceneSRV.Reset();
          HR(dev->CreateTexture2D(&sd3, nullptr, &sceneTex)); HR(dev->CreateRenderTargetView(sceneTex.Get(), nullptr, &sceneRTV)); HR(dev->CreateShaderResourceView(sceneTex.Get(), nullptr, &sceneSRV)); }
        {   // the menu blur: the picture, then four ever smaller copies
            auto mk = [&](BloomLevel& L, int w, int h) { L = BloomLevel{}; L.w = std::max(1, w); L.h = std::max(1, h);
                D3D11_TEXTURE2D_DESC bd2{}; bd2.Width = (UINT)L.w; bd2.Height = (UINT)L.h; bd2.MipLevels = 1; bd2.ArraySize = 1; bd2.Format = DXGI_FORMAT_R8G8B8A8_UNORM; bd2.SampleDesc.Count = 1; bd2.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
                HR(dev->CreateTexture2D(&bd2, nullptr, &L.tex)); HR(dev->CreateRenderTargetView(L.tex.Get(), nullptr, &L.rtv)); HR(dev->CreateShaderResourceView(L.tex.Get(), nullptr, &L.srv)); };
            mk(aaSrc, rw, rh);
            mk(blurSrc, rw, rh); blurLv.resize(4); for (int i = 0, w = rw / 2, h = rh / 2; i < 4; i++, w /= 2, h /= 2) mk(blurLv[i], w, h);
        }
        for (BloomLevel& L : focusLv) {   // depth of field: half size, with how blurred each pixel is
            L = BloomLevel{}; L.w = std::max(1, rw / 2); L.h = std::max(1, rh / 2);
            D3D11_TEXTURE2D_DESC bd2{}; bd2.Width = (UINT)L.w; bd2.Height = (UINT)L.h; bd2.MipLevels = 1; bd2.ArraySize = 1; bd2.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; bd2.SampleDesc.Count = 1; bd2.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture2D(&bd2, nullptr, &L.tex)); HR(dev->CreateRenderTargetView(L.tex.Get(), nullptr, &L.rtv)); HR(dev->CreateShaderResourceView(L.tex.Get(), nullptr, &L.srv));
        }
        bloomLv.clear();   // half size, quarter size, ... six levels
        for (int i = 0, w = rw / 2, h = rh / 2; i < 6; i++, w = std::max(1, w / 2), h = std::max(1, h / 2)) {
            BloomLevel L; L.w = std::max(1, w); L.h = std::max(1, h);
            D3D11_TEXTURE2D_DESC bd2{}; bd2.Width = (UINT)L.w; bd2.Height = (UINT)L.h; bd2.MipLevels = 1; bd2.ArraySize = 1; bd2.Format = DXGI_FORMAT_R11G11B10_FLOAT; bd2.SampleDesc.Count = 1; bd2.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture2D(&bd2, nullptr, &L.tex)); HR(dev->CreateRenderTargetView(L.tex.Get(), nullptr, &L.rtv)); HR(dev->CreateShaderResourceView(L.tex.Get(), nullptr, &L.srv));
            bloomLv.push_back(L);
        }
    }

void App::MakeShadowMap(int size) {   // four shadow maps in one array: cascade 0 near you (sharp) .. 3 far out (coarse)
        shadowTex.Reset(); shadowDSV.Reset(); shadowSRV.Reset(); for (auto& d : cascDSV) d.Reset(); shadowSize = size; if (!size) return;
        D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = (UINT)size; d.MipLevels = 1; d.ArraySize = CASCADES; d.Format = DXGI_FORMAT_R32_TYPELESS; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        while (FAILED(dev->CreateTexture2D(&d, nullptr, &shadowTex)) && size > 1024) { size /= 2; d.Width = d.Height = (UINT)size; shadowTex.Reset(); }   // (no room on the card: half the size)
        if (!shadowTex) HR(dev->CreateTexture2D(&d, nullptr, &shadowTex));
        if (size != shadowSize) { Toast("Not enough graphics memory for " + std::to_string(shadowSize) + " shadow maps: using " + std::to_string(size)); shadowSize = size; }
        for (int i = 0; i < CASCADES; i++) {
            D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY; dv.Texture2DArray.FirstArraySlice = i; dv.Texture2DArray.ArraySize = 1;
            HR(dev->CreateDepthStencilView(shadowTex.Get(), &dv, &cascDSV[i]));
        }
        shadowDSV = cascDSV[0];
        {   // one more, not shown: the next map is drawn into it bit by bit while the sun moves
            cascNext.Reset(); cascNextDSV.Reset(); sunBuild = SunBuild{}; D3D11_TEXTURE2D_DESC nd = d; nd.ArraySize = 1; nd.BindFlags = D3D11_BIND_DEPTH_STENCIL; D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
            if (FAILED(dev->CreateTexture2D(&nd, nullptr, &cascNext)) || FAILED(dev->CreateDepthStencilView(cascNext.Get(), &dv, &cascNextDSV))) { cascNext.Reset(); cascNextDSV.Reset(); }   // (no room: whole maps, as before)
        }
        {   // the kept still part of every map, the near one too (same size: copied over the live map, then what moves drawn on top)
            cascStatic.Reset(); for (auto& v : cascStaticDSV) v.Reset(); for (bool& o : cascStaticOk) o = false;
            D3D11_TEXTURE2D_DESC sd = d; sd.ArraySize = CASCADES; sd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
            if (SUCCEEDED(dev->CreateTexture2D(&sd, nullptr, &cascStatic)))
                for (int i = 0; i < CASCADES; i++) {
                    D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY; dv.Texture2DArray.FirstArraySlice = i; dv.Texture2DArray.ArraySize = 1;
                    HR(dev->CreateDepthStencilView(cascStatic.Get(), &dv, &cascStaticDSV[i]));
                }
        }
        D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_FLOAT; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY; sv.Texture2DArray.MipLevels = 1; sv.Texture2DArray.ArraySize = CASCADES;
        HR(dev->CreateShaderResourceView(shadowTex.Get(), &sv, &shadowSRV));
    }

void App::ApplyFullscreen() {
        if (settings.fullscreen == fsOn || !hwnd) return;
        fsOn = settings.fullscreen;
        if (fsOn) {
            GetWindowRect(hwnd, &fsWindowed);
            MONITORINFO mi{ sizeof mi }; GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
            SetWindowLongA(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        } else {
            SetWindowLongA(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
            RECT r = fsWindowed; if (r.right - r.left < 200) r = { 100, 100, 1380, 860 };
            SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOOWNERZORDER);
        }
        resized = true;
    }

void App::OnResize() {
        SlowTimer slow{ this, "the window's new size" };
        resized = false; ctx->OMSetRenderTargets(0, nullptr, nullptr); backRTV.Reset();
        HR(swap->ResizeBuffers(0, 0, 0, DXGI_FORMAT_UNKNOWN, tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0));
        RECT r; GetClientRect(hwnd, &r); cw = std::max<int>(2, r.right); ch = std::max<int>(2, r.bottom);
        MakeBackbuffer();
    }

ID3D11ShaderResourceView* App::ShinePic(const std::string& file) {
        if (file.empty() || projectDir.empty()) return nullptr;
        auto it = shinePics.find(file); if (it != shinePics.end()) return it->second.Get();
        ComPtr<ID3D11ShaderResourceView>& srv = shinePics[file]; int w = 0, h = 0; std::vector<uint8_t> rgba;
        if (readImage(ShineDir() + "/" + file, w, h, rgba) && w > 0 && h > 0) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA sd{ rgba.data(), (UINT)w * 4, 0 }; ComPtr<ID3D11Texture2D> t;
            if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &srv);
        }
        return srv.Get();
    }

const App::ModelEmit& App::ModelEmitOf(const std::string& model) {
        auto it = modelEmit.find(model); if (it != modelEmit.end()) return it->second;
        ModelEmit& e = modelEmit[model]; std::string f = EmitFileFor(ModelMatKey(model)); int w = 0, h = 0; std::vector<uint8_t> rgba;
        if (!f.empty() && readImage(f, w, h, rgba) && w > 0 && h > 0) {
            EmitInfo a = EmitAverage(rgba); e.on = a.on; e.col = a.col;
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA sd{ rgba.data(), (UINT)w * 4, 0 }; ComPtr<ID3D11Texture2D> t;
            if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &e.srv);
            if (!e.srv) e.on = false;
        }
        return e;
    }

GlowAnimSettings App::BlockGlowAnim(const BlockDef& d) const { for (int f = 0; f < 6; f++) if (!d.faces[f].empty()) { TexMaterial m = materials.of(d.faces[f]); if (m.anim.on()) return m.anim; } return {}; }

bool App::GlowAnimUI(const char* id, GlowAnimSettings& a) {   // the animation, how fast, how dim at its lowest, out of step - with a live preview
        bool ch = false; ImGui::PushID(id); float ui = settings.uiScale;
        Prop("Animation");
        if (ImGui::BeginCombo("##ga", glowAnimName(a.kind))) { for (int k = 0; k < (int)GlowAnim::COUNT; k++) if (ImGui::Selectable(glowAnimName((GlowAnim)k), (int)a.kind == k)) { a.kind = (GlowAnim)k; ch = true; } ImGui::EndCombo(); }
        if (a.on() && a.kind != GlowAnim::Off) {
            Prop("Speed"); ch |= ImGui::SliderFloat("##gs", &a.speed, 0.1f, 5, "x %.2f", ImGuiSliderFlags_Logarithmic);
            Prop("At its lowest"); ch |= ImGui::SliderFloat("##gl", &a.low, 0, 1, a.low <= 0.001f ? "dark" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("How dim it gets: 0 goes dark, 0.5 only half as bright.");
            Prop("Out of step"); ch |= ImGui::Checkbox("##go", &a.outOfStep);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: each one at its own moment (a row of lights doesn't blink all together).\nOff: all of them together.");
            ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 p = ImGui::GetCursorScreenPos(); float w = std::min(260 * ui, ImGui::GetContentRegionAvail().x), h = 26 * ui;
            ImGui::Dummy(ImVec2(w, h));
            float now = glowAt(a, GlowTime(), 0); int c = (int)(40 + 215 * now);
            dl->AddRectFilled(p, ImVec2(p.x + h, p.y + h), IM_COL32(c, (int)(c * 0.85f), (int)(c * 0.4f), 255), 4);   // (the glow now)
            ImVec2 g0(p.x + h + 6 * ui, p.y), g1(p.x + w, p.y + h); dl->AddRectFilled(g0, g1, IM_COL32(20, 22, 28, 255), 3);
            for (int i = 1; i < 120; i++) {   // the next 4 seconds
                float t0 = (i - 1) / 119.f * 4, t1 = i / 119.f * 4; float v0 = glowAt(a, GlowTime() + t0, 0), v1 = glowAt(a, GlowTime() + t1, 0);
                dl->AddLine(ImVec2(g0.x + (g1.x - g0.x) * (i - 1) / 119.f, g1.y - 3 - (h - 6) * v0), ImVec2(g0.x + (g1.x - g0.x) * i / 119.f, g1.y - 3 - (h - 6) * v1), IM_COL32(255, 200, 90, 230), 1.5f);
            }
        }
        ImGui::PopID(); return ch;
    }

void App::BindModelTex(const ModelGpu& g, const std::string& model, float glowNow) {   // glowNow: its glow animation right now (1: as it is)
        if (g.mesh) ctx->PSSetShaderResources(9, 1, g.tex.GetAddressOf());
        const ModelEmit& me = ModelEmitOf(model); ID3D11ShaderResourceView* es = me.on ? me.srv.Get() : nullptr; ctx->PSSetShaderResources(15, 1, &es);
        TexMaterial m = materials.of(ModelMatKey(model)); MeshMatCB d{};
        float mm[8] = { m.shine, m.metal, m.glow * glowNow, m.glowFrom, m.bumps, m.coat, (me.on ? m.emit : 0.f) * glowNow, drawLumen }; std::memcpy(d.mm0, mm, sizeof mm);
        if (m.fake != FakeShine::Off && m.fakeStrength > 0) {   // fake shine
            ID3D11ShaderResourceView* pic = m.fake == FakeShine::Picture && m.fakePreset >= SHINE_PRESETS ? ShinePic(m.fakeMap) : nullptr;
            ID3D11ShaderResourceView* mask = ShinePic(m.fakeMask);
            d.fs0[0] = (float)(int)m.fake; d.fs0[1] = m.fakeStrength; d.fs0[2] = m.fakeWorld ? 1.f : 0.f; d.fs0[3] = mask ? 1.f : 0.f;
            uint32_t tint = m.fakeTint;
            for (int k = 0; k < 3; k++) d.fsTint[k] = std::pow(((tint >> (16 - 8 * k)) & 255) / 255.f, 2.2f);
            d.fsTint[3] = m.fakePreset >= SHINE_PRESETS && !pic ? 0.f : (float)m.fakePreset;   // (your own picture missing: the first built-in one)
            for (int g = 0; g < 3; g++) {
                const Glint& gl = m.glints[g]; double ya = gl.yaw * 3.14159265358979 / 180, pa = gl.pitch * 3.14159265358979 / 180;
                d.gdir[g][0] = (float)(std::sin(ya) * std::cos(pa)); d.gdir[g][1] = (float)std::sin(pa); d.gdir[g][2] = (float)(std::cos(ya) * std::cos(pa)); d.gdir[g][3] = std::clamp(gl.sharp, 0.f, 1.f);
                for (int k = 0; k < 3; k++) d.gcol[g][k] = std::pow(((gl.color >> (16 - 8 * k)) & 255) / 255.f, 2.2f) * gl.power;
                d.gcol[g][3] = gl.on ? 1.f : 0.f;
            }
            ID3D11ShaderResourceView* two[2] = { pic, mask }; ctx->PSSetShaderResources(27, 2, two);
        }
        ctx->UpdateSubresource(cbMeshMat.Get(), 0, nullptr, &d, 0, 0); ctx->PSSetShaderResources(125, 1, meshMatSRV.GetAddressOf());
    }

bool App::MaterialSliders(TexMaterial& m, const std::string& key) {
        TexMaterial before = m;
        Prop("Shiny"); ImGui::SliderFloat("##msh", &m.shine, 0, 1, m.shine <= 0 ? "matt" : "%.2f");
        if (m.shine > 0) {
            Prop("Roughness"); ImGui::SliderFloat("##mrough", &m.rough, 0, 1, m.rough <= 0.001f ? "sharp (like a mirror)" : m.rough > 0.75f ? "very blurry %.2f" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("How blurry its reflections are: 0 sharp (polished stone, glass), higher: glossy and soft (brushed metal, wet rock, plastic).");
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Reflects the world (with Reflections on) and catches the sun as a highlight.");
        Prop("Metal"); ImGui::SliderFloat("##mme", &m.metal, 0, 1, m.metal <= 0 ? "no" : "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Metal shows less of its plain colour and reflects in its own colour (gold looks golden).\nWorks best together with Shiny.");
        Prop("Glows"); ImGui::SliderFloat("##mgl", &m.glow, 0, 2, m.glow <= 0 ? "no" : "%.2f");
        if (m.glow > 0) { Prop("Only pixels brighter than"); ImGui::SliderFloat("##mgf", &m.glowFrom, 0, 0.95f, m.glowFrom <= 0 ? "all of it" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("0: all of it glows. Higher: only its bright parts (a lamp's bulb, lava's cracks, a helmet's lights)."); }
        Prop("Bumps"); ImGui::SliderFloat("##mbu", &m.bumps, 0, 3, m.bumps <= 0 ? "flat" : "x %.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Generated normals: light and dark pixels become little bumps and dents.\nTimes the global setting (Settings > Look > Bumpy textures).");
        Prop("Coat"); ImGui::SliderFloat("##mco", &m.coat, 0, 3, m.coat <= 0 ? "none" : "x %.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Coated textures: a fine noise inside each pixel, so flat pixels look like a material.\nTimes the global setting (Settings > Look > Texture coat).");
        if (!key.empty()) {   // an emission map: a picture of what glows (and it lights up what is around it)
            ImGui::SeparatorText("Emission map");
            bool isModel = key.rfind("model:", 0) == 0; std::string base = isModel ? key.substr(6) : key;
            TexMaterial probe = materials.of(key); probe.emitMap = m.emitMap; std::string found;
            { TexMaterial keep = materials.of(key); bool had = materials.isSet(key); materials.put(key, probe); found = EmitFileFor(key); if (had) materials.put(key, keep); else materials.reset(key); }
            std::string shown = found.empty() ? "(none)" : fs::u8path(found).filename().u8string() + (m.emitMap.empty() ? "  (found by itself)" : "");
            Prop("Picture");
            if (ImGui::BeginCombo("##mem", shown.c_str())) {
                if (ImGui::Selectable("(none, or found by itself)", m.emitMap.empty())) m.emitMap.clear();
                std::error_code ec; std::vector<std::string> files;
                for (auto& e : fs::directory_iterator(fs::u8path(EmissionDir()), ec)) if (e.is_regular_file(ec)) { std::string x = ExtOf(e.path().u8string()); if (x == ".png" || x == ".jpg" || x == ".jpeg") files.push_back(e.path().filename().u8string()); }
                std::sort(files.begin(), files.end());
                for (const std::string& f : files) if (ImGui::Selectable(f.c_str(), m.emitMap == f)) m.emitMap = f;
                ImGui::Separator();
                if (ImGui::Selectable("Pick a picture...")) {
                    auto pick = PickFiles("Pictures\0*.png;*.jpg;*.jpeg\0", "The emission map (black: nothing glows)");
                    if (!pick.empty()) {
                        fs::create_directories(fs::u8path(EmissionDir()), ec);
                        std::string to = base + ExtOf(pick[0]); for (char& c : to) if (c == '/' || c == '\\' || c == ':') c = '_';
                        fs::copy_file(fs::u8path(pick[0]), fs::u8path(EmissionDir() + "/" + to), fs::copy_options::overwrite_existing, ec);
                        m.emitMap = to; emissionDirty = true;
                    }
                }
                if (ImGui::Selectable("Open the emission folder")) { fs::create_directories(fs::u8path(EmissionDir()), ec); ShowInExplorer(EmissionDir()); }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("A picture laid out like the %s: black where nothing glows, colours where it does.\nA picture called \"%s.png\" in the project's emission folder is found by itself.", isModel ? "model's own picture" : "texture", base.c_str());
            if (!found.empty()) {
                Prop("Brightness"); ImGui::SliderFloat("##meb", &m.emit, 0, 6, m.emit <= 0 ? "off" : "%.2f");
                Prop("Lights up around it"); ImGui::SliderFloat("##mel", &m.lights, 0, 15, m.lights <= 0 ? "no" : isModel ? "%.0f blocks" : "light level %.0f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip(isModel ? "A light at the model's middle, in the colour it glows, reaching this far." : "Blocks built from it light up what is around them in the colour they glow,\nlike a lamp (15: as far as a lamp). A block's own Glows setting comes first.");
                if (!isModel && m.lights > 0) {
                    Prop("Real-time light"); ImGui::Checkbox("##mreal", &m.realLight);
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: blocks built from it are real lamps (with the game's \"Lamp blocks\" set to real light): they light by direction, with shadows.\nOff: the classic light that spreads block by block - free, good for big glowing areas and many lights.");
                }
            }
            if (m.emitMap != before.emitMap || m.lights != before.lights || m.realLight != before.realLight) emissionDirty = true;
            if (m.glow > 0 || !found.empty()) {   // its glow over time: pulsing, blinking, flickering ...
                ImGui::SeparatorText("Glow animation");
                GlowAnimUI("mga", m.anim);
                if (!isModel && m.anim.on()) Hint("Blocks built from it glow this way, and their real-time light with them (the old spreading light stays steady).");
                if (isModel && m.anim.on()) Hint("Every placed object of this model, unless it has its own (Objects: pick it, \"Its own glow animation\").");
            }
            if (isModel) FakeShineUI(m);
        }
        return m != before;
    }

void App::PicCombo(const char* id, std::string& file, const char* none, const char* pickTitle) {
        if (ImGui::BeginCombo(id, file.empty() ? none : file.c_str())) {
            if (ImGui::Selectable(none, file.empty())) file.clear();
            std::error_code ec; std::vector<std::string> files;
            for (auto& e : fs::directory_iterator(fs::u8path(ShineDir()), ec)) if (e.is_regular_file(ec)) { std::string x = ExtOf(e.path().u8string()); if (x == ".png" || x == ".jpg" || x == ".jpeg") files.push_back(e.path().filename().u8string()); }
            std::sort(files.begin(), files.end());
            for (const std::string& f : files) if (ImGui::Selectable(f.c_str(), file == f)) file = f;
            ImGui::Separator();
            if (ImGui::Selectable("Pick a picture...")) {
                auto pick = PickFiles("Pictures\0*.png;*.jpg;*.jpeg\0", pickTitle);
                if (!pick.empty()) {
                    fs::create_directories(fs::u8path(ShineDir()), ec); std::string to = fs::u8path(pick[0]).filename().u8string();
                    fs::copy_file(fs::u8path(pick[0]), fs::u8path(ShineDir() + "/" + to), fs::copy_options::overwrite_existing, ec); shinePics.erase(to); file = to;
                }
            }
            if (ImGui::Selectable("Open the shine folder")) { std::error_code e2; fs::create_directories(fs::u8path(ShineDir()), e2); ShowInExplorer(ShineDir()); }
            if (ImGui::Selectable("Reload the pictures")) shinePics.clear();
            ImGui::EndCombo();
        }
    }

void App::FakeShineUI(TexMaterial& m) {
        ImGui::SeparatorText("Fake shine");
        { int k = (int)m.fake; const char* kn[] = { "Off", "Shine picture", "Glint lights" }; Prop("Fake shine"); ImGui::Combo("##fsk", &k, kn, 3); m.fake = (FakeShine)k; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Highlights painted on, like Metroid Prime's arm cannon: they always glint (even in the dark)\nand slide over the model as you turn. Added on top of the real lighting.");
        if (m.fake == FakeShine::Off) return;
        Prop("Strength"); ImGui::SliderFloat("##fss", &m.fakeStrength, 0, 4, "%.2f");
        { float c[3] = { ((m.fakeTint >> 16) & 255) / 255.f, ((m.fakeTint >> 8) & 255) / 255.f, (m.fakeTint & 255) / 255.f }; Prop("Tint");
          ImGui::BeginDisabled(m.fakeBeam); if (ImGui::ColorEdit3("##fst", c, ImGuiColorEditFlags_NoInputs)) m.fakeTint = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); ImGui::EndDisabled();
          ImGui::SameLine(); ImGui::Checkbox("the beam's colour##fsb", &m.fakeBeam); }
        { int w = m.fakeWorld ? 0 : 1; const char* wn[] = { "Slides when you turn (like Prime)", "Stays put (fixed to the camera)" }; Prop("The glints"); if (ImGui::Combo("##fsw", &w, wn, 2)) m.fakeWorld = w == 0; }
        if (m.fake == FakeShine::Picture) {
            Prop("Shine picture");
            if (ImGui::BeginCombo("##fsp", shinePresetName(m.fakePreset))) { for (int p = 0; p <= SHINE_PRESETS; p++) if (ImGui::Selectable(shinePresetName(p), m.fakePreset == p)) m.fakePreset = p; ImGui::EndCombo(); }
            if (m.fakePreset >= SHINE_PRESETS) { Prop("... picture"); PicCombo("##fsm", m.fakeMap, "(none)", "The shine picture (black: nothing, bright: a highlight)"); }
            Hint("Your own: a picture of a shiny ball seen from the front (black with bright spots and streaks). Where the model faces up shows its top, where it faces left its left side.");
        } else {
            for (int g = 0; g < 3; g++) {
                Glint& gl = m.glints[g]; ImGui::PushID(g);
                ImGui::Checkbox("##gon", &gl.on); ImGui::SameLine();
                if (ImGui::TreeNode("gl", "Glint light %d", g + 1)) {
                    Prop("From (turn)"); ImGui::SliderFloat("##gy", &gl.yaw, -180, 180, "%.0f deg");
                    Prop("From (height)"); ImGui::SliderFloat("##gp", &gl.pitch, -90, 90, "%.0f deg");
                    { float c[3] = { ((gl.color >> 16) & 255) / 255.f, ((gl.color >> 8) & 255) / 255.f, (gl.color & 255) / 255.f }; Prop("Colour");
                      if (ImGui::ColorEdit3("##gc", c, ImGuiColorEditFlags_NoInputs)) gl.color = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); }
                    Prop("Sharpness"); ImGui::SliderFloat("##gs", &gl.sharp, 0, 1, gl.sharp < 0.3f ? "soft sheen %.2f" : gl.sharp > 0.8f ? "tiny dot %.2f" : "%.2f");
                    Prop("Brightness"); ImGui::SliderFloat("##gb", &gl.power, 0, 4, "%.2f");
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            Hint("Lights that only make highlights (they light nothing else). Fixed to the camera: turn 0 / height 0 shines from where you look from.");
        }
        Prop("Only where"); PicCombo("##fsmask", m.fakeMask, "everywhere", "A mask laid out like the model's own picture: white shines, black does not");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A picture laid out like the model's own picture (imported models): white where it shines, black where not.");
    }

void App::ModelMaterialUI(const std::string& model, bool openFirst) {
        if (model.empty()) return;
        ImGui::PushID(("mm" + model).c_str());
        std::string key = ModelMatKey(model); bool own = materials.isSet(key);
        bool emits = !EmitFileFor(key).empty();
        if (openFirst) ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (ImGui::TreeNode("mat", "Material of %s%s%s", model.c_str(), own ? "" : "  (plain)", emits ? "  (glows)" : "")) {
            TexMaterial m = materials.of(key);
            if (MaterialSliders(m, key)) { materials.put(key, m); SaveMaterials(); }
            ImGui::SeparatorText("Light"); { ImGui::PushID("modellight");   // (its own names: "Glows" above is ##mgl too)
                bool ch = false; Prop("Gives light"); if (ImGui::Checkbox("##mgl", &m.givesLight)) ch = true;
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Every placed object of this model is a light source: it lights the blocks, objects and people around it.\nIts glow animation (above) moves the light too. One object can have a light of its own: pick it, \"Gives light\".");
                if (m.givesLight) {
                    float c[3] = { ((m.lightColor >> 16) & 255) / 255.f, ((m.lightColor >> 8) & 255) / 255.f, (m.lightColor & 255) / 255.f };
                    Prop("Light colour"); if (ImGui::ColorEdit3("##mlc", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel)) { m.lightColor = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); ch = true; }
                    Prop("Brightness"); ch |= ImGui::SliderFloat("##mli", &m.lightPower, 0.1f, 10, "%.1f");
                    Prop("Reach"); ch |= ImGui::SliderFloat("##mlr", &m.lightReach, 1, 40, "%.0f blocks");
                    Prop("Casts shadows"); ch |= ImGui::Checkbox("##mls", &m.lightShadows);
                    Prop("Shines from"); ch |= ImGui::DragFloat3("##mla", m.lightAt, 0.02f, -8, 8, "%.2f");
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("0, 0, 0 is the middle of the object. Blocks to its right, up, and to its front.");
                } else Hint("\"Glows\" only makes the model itself bright. Tick this and it lights up what is around it.");
                ImGui::PopID(); if (ch) { materials.put(key, m); SaveMaterials(); }
            }
            ImGui::BeginDisabled(!own); if (ImGui::SmallButton("Back to plain")) { materials.reset(key); SaveMaterials(); } ImGui::EndDisabled();
            Hint("For the whole model, everywhere it is used (imported FBX and built-in models; models built from blocks use their textures' materials). Bumps and coat come from its own picture's pixels, best on pixel-art models.");
            ImGui::TreePop();
        }
        ImGui::PopID();
    }

void App::BindMaterials() {
        if (materials.guess != settings.guessMaterials) { materials.guess = settings.guessMaterials; matsDirty = true; }
        if (matsDirty || !matSRV) {
            std::vector<float> t = materials.table(reg); size_t n = t.size() / 12; matsDirty = false;
            for (size_t i = 0; i < n; i++) if (i >= emitInfo.size() || !emitInfo[i].on) t[i * 12 + 6] = 0;   // (no emission map: nothing to glow)
            if (!matBuf || n != matCount) {
                if (matSRV) retired.push_back(matSRV);
                D3D11_BUFFER_DESC d{}; d.ByteWidth = (UINT)(n * 48); d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; d.StructureByteStride = 48;
                D3D11_SUBRESOURCE_DATA sd{ t.data(), 0, 0 }; matBuf.Reset(); HR(dev->CreateBuffer(&d, &sd, &matBuf));
                D3D11_SHADER_RESOURCE_VIEW_DESC v{}; v.Format = DXGI_FORMAT_UNKNOWN; v.ViewDimension = D3D11_SRV_DIMENSION_BUFFER; v.Buffer.FirstElement = 0; v.Buffer.NumElements = (UINT)n;
                matSRV.Reset(); HR(dev->CreateShaderResourceView(matBuf.Get(), &v, &matSRV)); matCount = n;
            } else ctx->UpdateSubresource(matBuf.Get(), 0, nullptr, t.data(), 0, 0);
        }
        ctx->PSSetShaderResources(10, 1, matSRV.GetAddressOf());
    }

void App::MaterialPanel(const std::string& name) {
        float ui = settings.uiScale;
        int layer = reg.textureIndex(name); if (layer <= 0) { ImGui::TextDisabled("Click a texture to set up its material."); return; }
        { ImVec2 p = ImGui::GetCursorScreenPos(); float s = 64 * ui; ImGui::Dummy(ImVec2(s, s)); TextureImage(layer, p, s, 0); }
        ImGui::SameLine(); ImGui::BeginGroup(); ImGui::Text("%s", name.c_str());
        bool own = materials.isSet(name); ImGui::TextDisabled(own ? "its own material" : "guessed from its name");
        ImGui::EndGroup();
        TexMaterial m = materials.of(name);
        if (MaterialSliders(m, name)) { materials.put(name, m); SaveMaterials(); }

        ImGui::BeginDisabled(!own); if (ImGui::Button("Back to the guess")) { materials.reset(name); SaveMaterials(); } ImGui::EndDisabled();
        ImGui::SameLine(); ImGui::TextDisabled("(changes show in the world right away)");
        if (!settings.materials || settings.bumps <= 0 || settings.coat <= 0) Hint("Some of it is switched off in Settings > Look (texture materials, bumpy textures, texture coat).");
        Hint("Glowing textures light themselves up; they do not light up blocks around them (use a lamp block or a light for that).");
    }

std::string App::EmitFileFor(const std::string& key) {   // key: a texture's name, or "model:<name>"; "" when it has none
        if (projectDir.empty()) return "";
        std::string base = key.rfind("model:", 0) == 0 ? key.substr(6) : key, dir = EmissionDir(); std::error_code ec;
        const std::string& own = materials.of(key).emitMap;
        if (!own.empty()) { std::string p = dir + "/" + own; return vfsIsFile(p) ? p : ""; }
        for (const char* suf : { "", "_e", "_emission", "_emissive", "_glow" }) for (const char* ext : { ".png", ".jpg", ".jpeg" }) {
            std::string p = dir + "/" + base + suf + ext; if (vfsIsFile(p)) return p;
        }
        return "";
    }

App::EmitInfo App::EmitAverage(const std::vector<uint8_t>& rgba) {   // the colour it glows in, on average (its dark pixels left out)
        EmitInfo e; double r = 0, g = 0, b = 0; int n = 0;
        for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
            double R = std::pow(rgba[i] / 255.0, 2.2), G = std::pow(rgba[i + 1] / 255.0, 2.2), B = std::pow(rgba[i + 2] / 255.0, 2.2);
            if (std::max(R, std::max(G, B)) < 0.02) continue; r += R; g += G; b += B; n++;
        }
        if (n) { e.on = true; e.col = { r / n, g / n, b / n }; }
        return e;
    }

ComPtr<ID3D11ShaderResourceView> App::MakeArray(const std::vector<std::vector<uint8_t>>& px, int S) {   // sRGB, its smaller copies averaged in linear light
        const int n = (int)px.size(); int mips = 1; while ((S >> mips) > 0) mips++;
        D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = (UINT)S; d.MipLevels = (UINT)mips; d.ArraySize = (UINT)std::max(1, n); d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        ComPtr<ID3D11Texture2D> t; HR(dev->CreateTexture2D(&d, nullptr, &t));
        static float toLin[256]; if (toLin[255] == 0) for (int k = 0; k < 256; k++) toLin[k] = std::pow(k / 255.f, 2.2f);
        for (int i = 0; i < n; i++) {
            std::vector<uint8_t> cur = px[i]; int sz = S;
            for (int m = 0; m < mips; m++) {
                ctx->UpdateSubresource(t.Get(), D3D11CalcSubresource(m, i, mips), nullptr, cur.data(), sz * 4, 0);
                if (sz == 1) break;
                int h = sz / 2; std::vector<uint8_t> nx((size_t)h * h * 4);
                for (int y = 0; y < h; y++) for (int x = 0; x < h; x++) for (int c = 0; c < 4; c++) {
                    float acc = 0; for (int k = 0; k < 4; k++) { uint8_t v = cur[((size_t)(y * 2 + (k >> 1)) * sz + x * 2 + (k & 1)) * 4 + c]; acc += c < 3 ? toLin[v] : v / 255.f; }
                    acc /= 4; nx[((size_t)y * h + x) * 4 + c] = (uint8_t)std::lround((c < 3 ? std::pow(acc, 1 / 2.2f) : acc) * 255);
                }
                cur.swap(nx); sz = h;
            }
        }
        ComPtr<ID3D11ShaderResourceView> srv; HR(dev->CreateShaderResourceView(t.Get(), nullptr, &srv)); return srv;
    }

std::vector<uint8_t> App::ScaleNearest(const std::vector<uint8_t>& src, int w, int h, int S) {   // (pixel art stays crisp)
        std::vector<uint8_t> o((size_t)S * S * 4);
        for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { int sx = x * w / S, sy = y * h / S; for (int c = 0; c < 4; c++) o[((size_t)y * S + x) * 4 + c] = src[((size_t)sy * w + sx) * 4 + c]; }
        return o;
    }

void App::UploadTextures() {
        ResetVoxels();   // (the reflection rays' palette points at texture layers)
        const int S = reg.layerSize(), n = (int)reg.textureCount();
        std::vector<std::vector<uint8_t>> px(n); for (int i = 0; i < n; i++) px[i] = reg.layer(i, S);
        layerAvg.assign(n, 0x808080);   // each texture's average colour (the cook view's map)
        for (int i = 0; i < n; i++) { double r = 0, g = 0, b = 0, w = 0; const auto& q = px[i];
            for (size_t k = 0; k + 3 < q.size(); k += 4) { double a = q[k + 3] / 255.0; r += q[k] * a; g += q[k + 1] * a; b += q[k + 2] * a; w += a; }
            if (w > 0) layerAvg[i] = ((uint32_t)(r / w) << 16) | ((uint32_t)(g / w) << 8) | (uint32_t)(b / w); }
        ComPtr<ID3D11ShaderResourceView> made = MakeArray(px, S);
        {   // the emission maps, layer by layer (black where a texture has none)
            std::vector<std::vector<uint8_t>> ex(n); emitInfo.assign(n, {});
            for (int i = 0; i < n; i++) {
                const TexImage& ti = reg.image(i); std::string f;
                if (i > 0 && ti.variant()) {   // a glowing face's copy: its own picture, or its texture's
                    std::error_code ec2; std::string own = ti.glow.mode == 3 && !ti.glow.map.empty() ? EmissionDir() + "/" + ti.glow.map : "";
                    f = ti.glow.mode == 3 ? (vfsIsFile(own) ? own : "") : EmitFileFor(ti.baseName);
                } else if (i > 0) f = EmitFileFor(ti.name);
                int w = 0, h = 0; std::vector<uint8_t> rgba;
                if (!f.empty() && readImage(f, w, h, rgba) && w > 0 && h > 0) { ex[i] = ScaleNearest(rgba, w, h, S); emitInfo[i] = EmitAverage(ex[i]); }
                else ex[i].assign((size_t)S * S * 4, 0);
            }
            if (emitArray) retired.push_back(emitArray);
            emitArray = MakeArray(ex, S);
        }
        if (texArray) retired.push_back(texArray);
        for (auto& i : icons) retired.push_back(i);
        texArray = made; matsDirty = true;
        icons.clear();
        for (int i = 0; i < n; i++) {
            D3D11_TEXTURE2D_DESC id{}; id.Width = id.Height = (UINT)S; id.MipLevels = 1; id.ArraySize = 1; id.Format = DXGI_FORMAT_R8G8B8A8_UNORM; id.SampleDesc.Count = 1; id.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA sdt{ px[i].data(), (UINT)S * 4, 0 }; ComPtr<ID3D11Texture2D> it; HR(dev->CreateTexture2D(&id, &sdt, &it));
            ComPtr<ID3D11ShaderResourceView> srv; HR(dev->CreateShaderResourceView(it.Get(), nullptr, &srv)); icons.push_back(srv);
        }
    }

void App::ApplyEmissionLights() {   // blocks built from a texture with an emission map light up what is around them (like a lamp; their own Glows setting first)
        for (BlockId id = 1; id < reg.count(); id++) {
            if (!reg.has(id)) continue; const BlockDef& d = reg.get(id); int best = 0; V3 col{ 0, 0, 0 };
            bool real = true;
            for (int f = 0; f < 6; f++) {
                int t = d.tex[f]; if (t <= 0 || t >= (int)emitInfo.size()) continue;
                const TexImage& ti = reg.image(t);
                if (ti.variant()) {   // a glowing face: its own "lights up around it", in the colour it glows
                    int L = std::clamp(ti.glow.lights, 0, 15); if (L <= best) continue;
                    EmitInfo e = ti.glow.mode == 3 ? emitInfo[t] : EmitAverage(ti.rgba); if (!e.on) continue;
                    V3 tc = Linear(ti.glow.color); best = L; col = { e.col.x * tc.x, e.col.y * tc.y, e.col.z * tc.z };
                    continue;
                }
                if (!emitInfo[t].on) continue;
                int L = std::clamp((int)std::lround(materials.of(ti.name).lights), 0, 15); if (L > best) { best = L; col = emitInfo[t].col; real = materials.of(ti.name).realLight; }
            }
            uint32_t c = 0;
            if (best) { double m = std::max(1e-6, std::max(col.x, std::max(col.y, col.z))); auto ch = [&](double v) { return (uint32_t)std::lround(std::pow(v / m, 1 / 2.2) * 255); }; c = ch(col.x) << 16 | ch(col.y) << 8 | ch(col.z); }
            if (d.autoLight != best || d.autoLightColor != c || d.autoReal != real) { BlockDef nd = d; nd.autoLight = best; nd.autoLightColor = c; nd.autoReal = real; reg.put(id, nd); }
        }
    }

void App::PollTextures(double dt) {   // repainted a PNG in your paint program? it shows up within a second
        if ((libPoll += dt) < 1.0) return;
        libPoll = 0;
        if (!library.texturesChanged()) return;
        int n = 0; ChangeBlocks([&] { n = library.reloadTextures(reg); });
        if (n) Toast(n == 1 ? "A texture was updated" : std::to_string(n) + " textures were updated");
    }

std::vector<std::string> App::PickImages() {   // Windows "open file" window, several files allowed
        std::vector<char> buf(1 << 16, 0);
        OPENFILENAMEA o{}; o.lStructSize = sizeof o; o.hwndOwner = hwnd; o.lpstrFilter = "PNG images (*.png)\0*.png\0"; o.lpstrFile = buf.data(); o.nMaxFile = (DWORD)buf.size();
        o.lpstrTitle = "Import images as textures"; o.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        std::vector<std::string> out; if (!GetOpenFileNameA(&o)) return out;
        std::string first = buf.data(); const char* p = buf.data() + first.size() + 1;
        if (!*p) { out.push_back(first); return out; }   // one file: the full path
        for (; *p; p += strlen(p) + 1) out.push_back(first + "\\" + p);   // several: folder, then names
        return out;
    }

void App::OnDrop(HDROP d) {
        UINT n = DragQueryFileA(d, 0xFFFFFFFF, nullptr, 0);
        POINT pt{ 0, 0 }; DragQueryPoint(d, &pt);
        if (screen == Screen::Game && !playMode && OverAssets(pt)) {   // dropped onto the Assets panel: imported into the folder shown there
            std::vector<std::string> paths; for (UINT i = 0; i < n; i++) { wchar_t w[MAX_PATH * 2]; if (DragQueryFileW(d, i, w, MAX_PATH * 2)) { int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr); std::string u(len > 0 ? len - 1 : 0, '\0'); if (len > 0) WideCharToMultiByte(CP_UTF8, 0, w, -1, u.data(), len, nullptr, nullptr); paths.push_back(u); } }
            DragFinish(d); SetForegroundWindow(hwnd);
            ImportInto(paths, !assetDir.empty() && assetDir[0] == '\t' ? "" : assetDir); return;
        }
        for (UINT i = 0; i < n; i++) { char path[MAX_PATH]; if (DragQueryFileA(d, i, path, MAX_PATH)) { if (isModelFile(path) && screen == Screen::Game) ImportModelFile(path); else importFiles.push_back(path); } }
        DragFinish(d); SetForegroundWindow(hwnd);
        if (importFiles.empty()) return;
        wantPopup = "Import images"; editorOpen = false;
        if (screen == Screen::Game) { paused = false; Capture(false); } else libraryOpen = true;   // (it also said the old item list was open: nobody draws that any more, and until Esc no key and no click did anything)
        SetForegroundWindow(hwnd);
    }

void App::Style() {
        ImGui::StyleColorsDark(); ImGuiStyle& s = ImGui::GetStyle();
        s.WindowRounding = 4; s.FrameRounding = 3; s.GrabRounding = 3; s.WindowPadding = ImVec2(14, 12); s.FramePadding = ImVec2(10, 6); s.ItemSpacing = ImVec2(8, 7);
        ImVec4* c = s.Colors;
        c[ImGuiCol_WindowBg] = ImVec4(0.08f, 0.08f, 0.09f, 0.94f); c[ImGuiCol_PopupBg] = ImVec4(0.09f, 0.09f, 0.10f, 0.97f);
        c[ImGuiCol_Button] = ImVec4(0.30f, 0.30f, 0.32f, 1); c[ImGuiCol_ButtonHovered] = ImVec4(0.38f, 0.45f, 0.62f, 1); c[ImGuiCol_ButtonActive] = ImVec4(0.30f, 0.40f, 0.60f, 1);
        c[ImGuiCol_FrameBg] = ImVec4(0.16f, 0.16f, 0.18f, 1); c[ImGuiCol_FrameBgHovered] = ImVec4(0.22f, 0.24f, 0.30f, 1);
        c[ImGuiCol_Header] = ImVec4(0.26f, 0.32f, 0.45f, 1); c[ImGuiCol_HeaderHovered] = ImVec4(0.32f, 0.40f, 0.58f, 1);
        c[ImGuiCol_SliderGrab] = ImVec4(0.55f, 0.65f, 0.85f, 1); c[ImGuiCol_CheckMark] = ImVec4(0.6f, 0.8f, 0.4f, 1);
    }

void App::RefreshWorlds() {
        worldList.clear(); std::string wd = WorldsDir();
        for (const VfsEntry& e : vfsList(wd)) if (e.dir && vfsIsFile(wd + "/" + e.name + "/world.txt")) worldList.push_back(e.name);
        std::sort(worldList.begin(), worldList.end());
    }

void App::CreateWorld(std::string name, int type) {
        std::string folder; for (char c : name) folder += (isalnum((unsigned char)c) || c == ' ' || c == '-' || c == '_') ? c : '_';
        if (folder.empty()) folder = "World";
        std::string base = folder; int n = 2; while (fs::exists(WorldsDir() + "/" + folder)) folder = base + " (" + std::to_string(n++) + ")";
        WorldInfo wi; wi.name = name;
        switch (type) {
        case 1: wi.layers = { { "stone", 6 } }; break;
        case 2: wi.layers = { { "stone", 3 }, { "sand", 3 } }; break;
        case 3: wi.genKind = Generator::Void; wi.layers.clear(); break;
        default: break;
        }
        wi.player.feet = { 0.5, 0, 0.5 }; wi.player.flying = true;
        const char* defaults[9] = { "grass", "dirt", "stone", "cobblestone", "planks", "log", "glass", "bricks", "lamp" };
        for (int i = 0; i < 9; i++) wi.hotbar[i] = defaults[i];
        std::string dir = WorldsDir() + "/" + folder; wi.save(dir);
        OpenWorld(folder);
        if (type == 3) { world->set(0, -1, 0, reg.find("stone")); }   // something to stand on in an empty world
    }

void App::OpenWorld(const std::string& folder) {
        LogI("Opening the world " + folder); SlowTimer slow{ this, "opening the world " + folder };
        if (world) CloseWorld();
        worldDir = WorldsDir() + "/" + folder;
        game.lastWorld = folder; game.save(gamePath); RefreshWorlds();
        info = WorldInfo{}; info.load(worldDir);
        if (!info.keepClock && !(travelling && settings.dayCycle)) settings.timeOfDay = info.startHour;   // (going from world to world while the sun moves: the day goes on) the world's own start time (not wherever the clock was left)
        world = std::make_unique<World>(reg); info.applyGenerator(world->gen, reg);
        world->store = std::make_unique<RegionStore>(worldDir + "/region");
        workers = std::make_unique<MeshWorkers>(reg); workers->start(Threads());
        player = info.player; history.clear(); gpu.clear(); meshWait.clear(); tidyUnloads = ~0ull; latestSeq.clear(); LodClear(); chunkMeshed.clear(); lampCache.clear(); lavaTops.clear();
        LoadWorldObjects(); selStage = 0;
        for (int i = 0; i < 9; i++) {   // "stone" or "stone@stairs"
            std::string e = info.hotbar[i], shape; size_t at = e.rfind('@'); if (at != std::string::npos) { shape = e.substr(at + 1); e = e.substr(0, at); }
            BlockId t = reg.find(e); hotbar[i] = t ? makeBlock(t, Shapes::get().find(shape)) : AIR;
        }
        hotSel = info.hotSel;
        envState.update(0, player.eye(), info.environment, info.zones, true); UpdateLook(0, true); opaqueCache.clear(); skyLut.clear(); skyMasks.clear(); skyVolValid = false; skyVolSig = 0; ResetVoxels();
        { int wi = findWeather(info.weather); weather = Weather{}; weather.set(wi < 0 ? 1 : wi, true); weather.autoChange = info.autoWeather;
          weather.wetness = weather.now.rain > 0.1f ? 1.f : 0.f; weather.puddles = weather.now.rain > 0.5f ? 0.6f : 0.f; weather.snowCover = weather.now.snow > 0.1f ? 1.f : 0.f; weather.seed((uint32_t)std::time(nullptr)); }
        screen = Screen::Game; paused = false; inventory = false; autosave = 0; if (!travelling) playMode = false; sel = Sel::World;
        Toast("Opened " + info.name + ". Click the viewport to fly and build, Esc frees the mouse, F5 plays");
    }

void App::SaveWorld() {
        g_where = "saving the world"; SlowTimer slow{ this, "saving the world" }; struct Said { std::chrono::steady_clock::time_point t = std::chrono::steady_clock::now(); ~Said() { char b[64]; snprintf(b, sizeof b, "World saved in %.0f ms", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count()); LogD(b); } } said;
        if (!world || gameOnly || titleWorldOn) return;   // (a built game: its worlds are read-only - progress goes into its saves)
        info.player = playMode ? editCam : player; info.hotSel = hotSel; info.weather = weather.type().key; info.autoWeather = weather.autoChange; for (int i = 0; i < 9; i++) info.hotbar[i] = !reg.has(hotbar[i]) ? "" : reg.get(hotbar[i]).name + (shapeOf(hotbar[i]) ? "@" + Shapes::get().info(shapeOf(hotbar[i])).key : "");
        info.save(worldDir);
        { std::vector<Broken> keep = broken; RestoreBroken(); world->saveAll(); for (const Broken& b : keep) world->set(b.x, b.y, b.z, AIR); broken = keep; }   // Play mode: broken blocks are not saved broken
        if (!playMode) { std::vector<std::array<int, 3>> gone; for (auto& kv : breakables.marks) if (world->get(kv.first[0], kv.first[1], kv.first[2]) == AIR && world->loaded(kv.first[0], kv.first[1], kv.first[2])) gone.push_back(kv.first); for (auto& g : gone) breakables.marks.erase(g); }
        { std::error_code e2; if (breakables.marks.empty()) fs::remove(fs::u8path(worldDir + "/breakable.txt"), e2); else saveBreakables(worldDir + "/breakable.txt", breakables); }
        { std::error_code e2; if (flickers.marks.empty()) fs::remove(fs::u8path(worldDir + "/flicker.txt"), e2); else saveFlickers(worldDir + "/flicker.txt", flickers); }
        { std::error_code e2; if (cables.cables.empty()) fs::remove(fs::u8path(worldDir + "/cables.txt"), e2); else saveCables(worldDir + "/cables.txt", cables); }
        saveObjects(worldDir + "/objects.txt", SavedObjects());
        std::error_code ec; if (!events.empty()) saveEvents(worldDir + "/events.txt", events); else fs::remove(worldDir + "/events.txt", ec);
    }

void App::CloseWorld() {   // the project stays open
        if (playMode && !travelling) StopPlay();
        SaveWorld(); workers.reset(); world.reset(); gpu.clear(); skyMasks.clear(); meshWait.clear(); tidyUnloads = ~0ull; latestSeq.clear(); LodClear(); chunkMeshed.clear(); lampCache.clear(); lavaTops.clear(); Capture(false);
    }

void App::RenameWorld(const std::string& from, const std::string& to) {
        bool wasOpen = from == CurrentWorld(); if (wasOpen) CloseWorld();
        std::string folder = Projects::uniqueFolder(WorldsDir(), to); std::error_code ec;
        fs::rename(WorldsDir() + "/" + from, WorldsDir() + "/" + folder, ec);
        if (ec) folder = from;
        else { WorldInfo wi; wi.load(WorldsDir() + "/" + folder); wi.name = to; wi.save(WorldsDir() + "/" + folder);
               if (game.startWorld == from) game.startWorld = folder; if (game.titleWorld == from) game.titleWorld = folder; if (game.lastWorld == from) game.lastWorld = folder; game.save(gamePath); }
        RefreshWorlds();
        if (wasOpen) OpenWorld(folder);
        Toast(ec ? "Could not rename the world (is a file in it open?)" : "Renamed to " + to);
    }

void App::DeleteWorld(const std::string& folder) {
        if (folder == CurrentWorld()) return;   // never the open one
        std::error_code ec; fs::remove_all(WorldsDir() + "/" + folder, ec);
        if (game.startWorld == folder) { game.startWorld.clear(); game.save(gamePath); }
        RefreshWorlds(); Toast("Deleted the world " + folder);
    }

// ---------------------------------------------------------------- never locked out: what could make every panel deaf, looked at each frame
std::string App::InputState() const {   // what has the mouse and the keys now (for hang.txt)
        const ImGuiContext& g = *ImGui::GetCurrentContext(); const ImGuiIO& io = g.IO; std::string s; auto add = [&](const char* n, const std::string& v) { s += "  " + std::string(n) + ": " + v + "\n"; }; auto win = [](const ImGuiWindow* w) { return w ? std::string(w->Name) + " at " + std::to_string((int)w->Pos.x) + "," + std::to_string((int)w->Pos.y) + " " + std::to_string((int)w->Size.x) + "x" + std::to_string((int)w->Size.y) + (w->WasActive ? "" : " NOT DRAWN") : std::string("-"); };
        add("question open", win(ImGui::GetTopMostPopupModal())); std::string p; for (const ImGuiPopupData& q : g.OpenPopupStack) p += "[" + win(q.Window) + "] "; add("menus open", p.empty() ? "-" : p); add("held by", win(g.ActiveIdWindow) + (g.ActiveId ? " (something is held)" : "")); add("under the mouse", win(g.HoveredWindow)); add("keys go to", win(g.NavWindow)); add("being moved", win(g.MovingWindow)); add("switching windows", win(g.NavWindowingTarget));
        char b[400]; snprintf(b, sizeof b, "in front %d, enabled %d, size %dx%d, mouse %.0f,%.0f buttons %d%d%d, dragging %d, wants mouse %d keys %d text %d, mouse off %d", GetForegroundWindow() == hwnd, IsWindowEnabled(hwnd) != 0, cw, ch, io.MousePos.x, io.MousePos.y, io.MouseDown[0], io.MouseDown[1], io.MouseDown[2], g.DragDropActive, io.WantCaptureMouse, io.WantCaptureKeyboard, io.WantTextInput, (io.ConfigFlags & ImGuiConfigFlags_NoMouse) != 0); add("window", b);
        snprintf(b, sizeof b, "screen %d, playing %d, caught %d, paused %d, menu %d, options %d, title %d, talking %d, scene %d, loading %d, benchmark %d, picture %dx%d, %.0f fps", (int)screen, playMode, captured, paused, menuOn, optOn, titleOn, talk.on, (int)(bossEnd.on || scene.on), loadingOn, bench.on, rw, rh, fps); add("engine", b); return s;
    }
void App::InputWatch() {   // (after the window's news is in, before the panels are built)
        if (!shotDir.empty()) return; ImGuiIO& io = ImGui::GetIO(); const bool front = GetForegroundWindow() == hwnd;
        if (captured && !front && !bench.replay) { if ((awayT += frameDt) > 0.25) { Capture(false); if (playMode) paused = true; awayT = 0; } } else awayT = 0;   // (the mouse still caught while another program is in front: let go)
        if (!captured && (io.ConfigFlags & ImGuiConfigFlags_NoMouse)) io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
        const bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0; const int vk[3] = { swapped ? VK_RBUTTON : VK_LBUTTON, swapped ? VK_LBUTTON : VK_RBUTTON, VK_MBUTTON };   // a button let go somewhere else: the panels still think it is held, and nothing else answers
        for (int i = 0; i < 3; i++) { if (io.MouseDown[i] && !(GetAsyncKeyState(vk[i]) & 0x8000)) { if ((stuckT[i] += frameDt) > 0.3) { io.AddMouseButtonEvent(i, false); if (GetCapture() == hwnd) ReleaseCapture(); stuckT[i] = 0; } } else stuckT[i] = 0; }
        const bool key = front && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(VK_F12) & 0x8000);   // Ctrl+Shift+F12: whatever holds everything up is let go, and what it was is written down
        if (key && !unstickPrev) { HangNote("he pressed Ctrl+Shift+F12\n" + InputState()); if (captured) Capture(false); if (ImGui::GetCurrentContext()->OpenPopupStack.Size) ImGui::ClosePopupToLevel(0, false); ImGui::ClearActiveID(); io.ClearInputKeys(); io.ClearInputMouse(); wantPopup = nullptr; captureNext = false; ReleaseCapture(); EnableWindow(hwnd, TRUE); if (playMode && !paused && !titleOn) paused = true; Toast("Let go of everything. What was stuck is in hang.txt"); }
        unstickPrev = key;
    }

void App::Capture(bool on) {
        if (captured == on) return; if (on && shotDir.empty() && !bench.replay && GetForegroundWindow() != hwnd) return;   // (another program is in front: never take the mouse from there)
        captured = on; ShowCursor(on ? FALSE : TRUE); if (on) inventory = shapeMenu = brushMenu = false;   // (a click into the picture beside an open Q menu: it is over. It stayed open behind the picture, and the engine waited for it: everything moved, nothing answered)
        ImGuiIO& io = ImGui::GetIO();
        if (on) {
            io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
            RECT r{ (LONG)vx, (LONG)vy, (LONG)(vx + rw), (LONG)(vy + rh) };   // the mouse stays inside the 3D picture
            POINT a{ 0, 0 }; ClientToScreen(hwnd, &a); RECT cr{ a.x + r.left, a.y + r.top, a.x + r.right, a.y + r.bottom }; ClipCursor(&cr);
            POINT c{ (r.left + r.right) / 2, (r.top + r.bottom) / 2 }; ClientToScreen(hwnd, &c); SetCursorPos(c.x, c.y);
            focusView = true;
            lPrev = rPrev = mPrev = true;   // the click that captured the mouse must not also break a block
        } else { io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse; ClipCursor(nullptr); }
        mouseDX = mouseDY = 0;
    }

bool App::Playing() const { return screen == Screen::Game && (captured || (bench.replay && bench.on)) && !paused && !inventory && !shapeMenu && !brushMenu; }

void App::PlayKeys() {   // the play keys that do something once per press (any key or mouse button: Options > Controls)
        bool now[(int)Act::COUNT]; bool fg = GetForegroundWindow() == hwnd || (bench.replay && bench.on);
        for (int i = 0; i < (int)Act::COUNT; i++) now[i] = fg && ActDown((Act)i);
        bool quiet = !playMode || bindCapture >= 0 || GetTickCount64() < keysQuiet || ImGui::GetIO().WantTextInput || screen != Screen::Game;
        auto pressed = [&](Act a) { return !quiet && now[(int)a] && !actPrev[(int)a]; };
        if (!paused && !mechOn) {
            if (talk.on) { if (pressed(Act::Use)) TalkUse(); }   // talking: Use goes on (or finishes the typing, or picks the answer)
            else if (SceneOn()) {}   // (a scene: his hands are not his)
            else if (pressed(Act::Use) && LiftUnderYou()) LiftGo();   // an elevator: off to the picked level
            else if (pressed(Act::Use) && !menuOn && heroResting) { if (heroRestHealed && heroRestT > 1) ShrineOpen(); }   // (kneeling: to another shrine)
            else if (pressed(Act::Use) && !menuOn && heroUse.kind) {}   // (his hands are on something)
            else if (pressed(Act::Use) && !menuOn && UseInReach() >= 0) UseGo(UseInReach());   // a chest, a lever, something on the ground
            else if (pressed(Act::Use) && !menuOn && HeroDoorInReach() >= 0) HeroOpenDoor(HeroDoorInReach());   // a door in front of him (before a shrine)
            else if (pressed(Act::Use) && !menuOn && NpcTalkInReach() >= 0) TalkStart(NpcTalkInReach());   // someone in front of him: talk
            else if (pressed(Act::Use) && !menuOn && playMode && heroClimbDown && !HeroNearCheckpoint()) ClimbDownGo();   // over the edge, onto the ladder or the wall below
            else if (pressed(Act::Use) && !menuOn && HeroNearCheckpoint()) HeroStartRest();   // a shrine: kneel and rest (healed, saved)
        }
        std::memcpy(actPrev, now, sizeof now);
    }

void App::PollBindCapture() {
        if (bindCapture < 0) return;
        for (int vk = 1; vk < 255; vk++) {
            if (vk == VK_ESCAPE || (vk >= 0x15 && vk <= 0x1A) || vk == 0xE5 || vk == VK_LWIN || vk == VK_RWIN || vk == VK_APPS || vk == VK_PACKET) continue;
            bool d = Down(vk); if (!d) { capSnap[vk] = false; continue; }
            if (capSnap[vk]) continue;   // held when it started: only once it has been let go
            settings.keys.set((Act)(bindCapture / 2), bindCapture % 2, vk); settings.save(settingsPath);   // (Shift / Ctrl / Alt: the plain ones come first, so either side works)
            bindCapture = -1; keysQuiet = GetTickCount64() + 300; return;
        }
    }

std::string App::KeyLabel(int vk) const {   // a key's name, the way this keyboard writes it
        const char* n = keyNameFallback(vk); if (*n) return n;
        char b[64] = {}; UINT sc = MapVirtualKeyA((UINT)vk, MAPVK_VK_TO_VSC);
        if (sc && GetKeyNameTextA((LONG)(sc << 16), b, sizeof b) > 0) return b;
        char h[16]; std::snprintf(h, sizeof h, "Key %d", vk); return h;
    }

void App::OnKey(WPARAM k, bool repeat) {
        if (titleOn) { TitleKey(k, repeat); return; }   // (the title screen has the keys)
        if (optOn) { OptionsKey(k, repeat); return; }   // (the Options menu, over the title or in the game menu)
        if (screen == Screen::Game && playMode && talk.on && !paused && !menuOn && TalkKey(k, repeat)) return;   // (talking: the box has the keys, but for stopping play)
        if (screen == Screen::Game && ShrineKey(k, repeat)) return;   // (the list of shrines)
        if (screen == Screen::Game && GameMenuKey(k, repeat)) return;   // (the game menu: Tab; the quick items 1 to 4)
        if (screen != Screen::Game) {
            if (k == VK_ESCAPE) { if (bindCapture >= 0) bindCapture = -1; else if (editorOpen) editorOpen = false; else if (showSettings) showSettings = false; else libraryOpen = false; }
            return;
        }
        bool typing = ImGui::GetIO().WantTextInput;
        if (k == VK_F8 && recOn && !repeat) { StopRecording(true); return; }   // F8: the replay being recorded ends (and is kept)
        if (recOn && playMode && !replayHeld && k != VK_ESCAPE) recRep.events.push_back({ (uint32_t)recRep.frames.size(), 0, (int32_t)k, (uint8_t)(repeat ? 1 : 0) });   // (recording: the press, before the next frame)
        if (gameOnly && (k == VK_F5 || k == VK_F6)) return;   // (a built game: no editor to go back to)
        if (k == VK_F5 && !repeat) { if (playMode) StopPlay(); else StartPlay(); return; }
        if (Frozen()) return;   // (loading, booting up: wait)
        if (k == VK_ESCAPE && bindCapture >= 0) { bindCapture = -1; keysQuiet = GetTickCount64() + 250; return; }   // setting a key: Esc says never mind
        if (k == VK_ESCAPE && bStage > 0 && !playMode) { bStage = 0; Toast("Shape cancelled"); return; }   // build modes: never mind this shape
        if (k == VK_ESCAPE) {
            if (shapeMenu) { shapeMenu = false; Capture(true); }
            else if (brushMenu) { brushMenu = false; Capture(true); }
            else if (inventory) { inventory = false; Capture(true); }
            else if (showSettings) showSettings = false;
            else if (playMode) { if (!ImGui::GetTopMostPopupModal()) { if (signId) signId = 0; else OpenGameMenu(kSystemTab, true); } }   // (the game menu, on its System tab; Esc there: back)
            else if (captured) Capture(false);            // editor: the mouse goes back to the panels
            else if (editorOpen && !EditorView()) editorOpen = false;
            return;
        }
        if (k == VK_F4 && !repeat && !(GetAsyncKeyState(VK_MENU) & 0x8000)) { showHitbox = !showHitbox; if (playMode) Toast(showHitbox ? "Hitbox shown (F4 hides it)" : "Hitbox hidden"); return; }
        if (k >= '1' && k <= '3' && mechOn && playMode && hg.deployed && mechBoot < 0 && !paused && !menuOn && !repeat) { if (const MechDef* d = hg.choice.def(mechBook)) { hg.choice.setLoad(*d, (int)k - '1'); HgSave(); MechQuiet(); mechDef = hg.choice.worn(*d); mech.load(mechDef, mechBook); Toast("Loadout " + std::to_string((int)k - '0')); } return; }   // (the three from the workshop, in the sandbox)
        if (k == VK_F2 && mechOn && playMode && !paused && !repeat) { mechCockpit = !mechCockpit; mechCamSet = false; return; }   // from behind <-> his cockpit
        if (BossHealthKey(k)) return;
        if (k == VK_F3) { showF3 = !showF3; return; }
        if (k == VK_F1) { hideHud = !hideHud; return; }
        if (playMode && !typing && !repeat && !paused && settings.keys.uses(Act::Use, (int)k)) return;   // (a play key: not a building key too)
        if (playMode && !typing && !repeat && !paused && !menuOn && k >= '1' && k <= '4') { UseQuickItem((int)(k - '1')); return; }   // the quick items, in play
        if (typing || playMode || gameOnly) return;       // playing: no building tools
        if (Down(VK_CONTROL) && k == 'Z') { if (history.undo(*world)) Toast("Undo"); return; }
        if (Down(VK_CONTROL) && k == 'Y') { if (history.redo(*world)) Toast("Redo"); return; }
        if (Down(VK_CONTROL) && k == 'S') { SaveWorld(); Toast("Saved"); return; }
        if (Down(VK_CONTROL) && k == 'C' && toolMode && toolSel == 1) { SelCopy(); return; }
        if (Down(VK_CONTROL) && k == 'V' && toolMode && toolSel == 1) { SelPaste(); return; }
        if (Down(VK_CONTROL) && k == 'D' && sel == Sel::Object) { DuplicateObject(selIndex); return; }
        if (k == 'E' && !paused && !repeat) { if (EditorView()) { Capture(false); focusAssets = true; } else { inventory = !inventory; editorOpen = false; shapeMenu = false; Capture(!inventory); } return; }
        if (k == 'T' && !repeat && !paused && !inventory) {   // block hotbar <-> tool hotbar
            toolMode = !toolMode; shapeMenu = brushMenu = false; EndStroke(); bmode = BuildMode::Normal; bStage = 0;   // (build modes: back to Normal)
            if (toolMode && EditorView()) sel = Sel::Tool; else if (sel == Sel::Tool) sel = Sel::World;
            Toast(toolMode ? "Tools (T: back to blocks, Q: brush options)" : "Blocks"); return;
        }
        if (k == 'Q' && !paused && !repeat && !inventory) {
            if (toolMode) { brushMenu = !brushMenu; shapeMenu = false; Capture(!brushMenu); }
            else { shapeMenu = !shapeMenu; shapeSearch.clear(); Capture(!shapeMenu); }
            return;
        }
        if (toolMode && (k == VK_OEM_PLUS || k == VK_ADD)) { int& rad = toolSel == 9 ? forest.radius : brush.radius; rad = std::min(32, rad + 1); return; }
        if (toolMode && (k == VK_OEM_MINUS || k == VK_SUBTRACT)) { int& rad = toolSel == 9 ? forest.radius : brush.radius; rad = std::max(0, rad - 1); return; }
        if (k == 'P' && toolMode && toolSel == 10 && !paused && !repeat && !inventory) { turnPivotNext = false; TurnToolPivot(); return; }   // (a contraption's pivot: with the mouse free too)
        if (!Playing() || repeat) return;
        if (k >= '1' && k <= '9') { if (toolMode) toolSel = (int)(k - '1'); else hotSel = (int)(k - '1'); }
        if (k == '0' && toolMode) toolSel = 9;   // (the forest)
        if (toolMode && toolSel == 10) { if (k == VK_RETURN) MakeContraption(); if (k == VK_DELETE && sel == Sel::Object) DeleteObject(selIndex); }   // (contraptions)
        if (toolMode && toolSel == 1) {   // selection box
            if (k == VK_DELETE) SelFill(AIR);
            if (k == 'F') SelFill(reg.has(typeOf(hotbar[hotSel])) ? hotbar[hotSel] : reg.find("stone"));
        }
        if (toolMode && toolSel == 2) {   // objects
            if (k == 'R' && !placing.empty()) placeYaw = std::fmod(placeYaw + (Down(VK_SHIFT) ? 15 : 90) + 540, 360) - 180;
            if (sel == Sel::Object && placing.empty()) {
                if (k == 'G') PickUpObject(selIndex);
                if (k == VK_DELETE) DeleteObject(selIndex);
                if (k == 'R') { objects[selIndex].yaw = std::fmod(objects[selIndex].yaw + (Down(VK_SHIFT) ? 15 : 90) + 540, 360) - 180; RebuildSolids(); }
            }
        }
        if (k == VK_SPACE) {
            double now = ImGui::GetTime();
            if (now - lastSpace < 0.3) { player.toggleFly(); Toast(player.flying ? "Flying" : "Walking"); lastSpace = -10; } else lastSpace = now;
        }
        if (k == 'R' && Down(VK_CONTROL) && !toolMode) {   // Ctrl+R: turn the overlay on the side of the block you point at (Shift: the other way)
            if (!hoverValid) Toast("Point at a block's side with an overlay");
            else {
                int f = hover.nx > 0 ? F_PX : hover.nx < 0 ? F_NX : hover.ny > 0 ? F_PY : hover.ny < 0 ? F_NY : hover.nz > 0 ? F_PZ : F_NZ;
                BlockId b = world->get(hover.x, hover.y, hover.z); bool any = false;
                if (b != AIR) for (int q = 0; q < 6; q++) any |= reg.get(b).overlayTex[q] > 0;
                if (!any) Toast("This block has no overlay (Blocks: edit it, Overlay under a texture)");
                else { int t = (world->overlayTurns(hover.x, hover.y, hover.z, f) + (Down(VK_SHIFT) ? 3 : 1)) & 3; world->setOverlayTurns(hover.x, hover.y, hover.z, f, t); Toast("Overlay turned " + std::to_string(t * 90) + " degrees"); }
            }
        }
        else if (k == 'R' && !toolMode) {   // turn the next block by hand (starts from the automatic rotation); Shift+R tips it over
            if (!manualRot) { manualRot = true; manRot = targetValid ? rotOf(targetValue) : 0; }
            int look = LookFace(); bool tip = Down(VK_SHIFT);
            manRot = Shapes::turn(manRot, !tip ? 1 : (look == F_PZ || look == F_NZ) ? 0 : 2);
        }
        if (k == 'G' && manualRot) { manualRot = false; Toast("Rotation: automatic"); }
    }

void App::OnWheel(int delta) {
        if (titleOn) return;
        if (recOn && playMode && !replayHeld) recRep.events.push_back({ (uint32_t)recRep.frames.size(), 1, (int32_t)delta, 0 });
        if (Playing() && playMode && !talk.on) { heroCamDist = std::clamp(heroCamDist * (delta > 0 ? 0.88f : 1.0f / 0.88f), 1.6f, 9.0f); return; }   // ZS-Engine: the wheel brings the camera closer or further
        if (Playing() && !playMode && toolMode) {
            int& rad = toolSel == 9 ? forest.radius : brush.radius;
            if (Down(VK_SHIFT)) rad = std::clamp(rad + (delta > 0 ? 1 : -1), 0, 32);
            else toolSel = (toolSel + (delta > 0 ? 10 : 1)) % 11;
            return;
        }
        if (Playing() && !playMode) hotSel = (hotSel + (delta > 0 ? 8 : 1)) % 9; }
