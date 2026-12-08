// app_lights.cpp : part of App (app.h)
#include "app.h"

void App::Upload(ID3D11Buffer* b, const void* data, size_t bytes) {
        if (!b || !bytes) return; D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { std::memcpy(m.pData, data, bytes); ctx->Unmap(b, 0); }
    }

ComPtr<ID3D11Buffer> App::MakeStructured(UINT count, UINT stride, ComPtr<ID3D11ShaderResourceView>& srv) {
        D3D11_BUFFER_DESC d{}; d.ByteWidth = count * stride; d.Usage = D3D11_USAGE_DYNAMIC; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; d.StructureByteStride = stride; ComPtr<ID3D11Buffer> b; HR(dev->CreateBuffer(&d, nullptr, &b));
        D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_UNKNOWN; sv.ViewDimension = D3D11_SRV_DIMENSION_BUFFER; sv.Buffer.FirstElement = 0; sv.Buffer.NumElements = count;
        HR(dev->CreateShaderResourceView(b.Get(), &sv, &srv)); return b;
    }

void App::MakeLightResources() {
        lightBuf = MakeStructured(MAXLIGHTS, sizeof(LightGpu), lightSRV); hudLightBuf = MakeStructured(HUDLIGHTS, sizeof(LightGpu), hudLightSRV);
        clusterBuf = MakeStructured(CLN, 8, clusterSRV); clusterIdxBuf = MakeStructured(CLN * 24, 4, clusterIdxSRV); clusterIdxCap = CLN * 24; lshVPBuf = MakeStructured(LSH_MAX * 6, 64, lshVPSRV);
        { D3D11_BUFFER_DESC d{}; d.ByteWidth = sizeof(ClusterCB); d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_CONSTANT_BUFFER; HR(dev->CreateBuffer(&d, nullptr, &cbCluster)); }
        auto depthArray = [&](UINT size, UINT n, ComPtr<ID3D11Texture2D>& tex, ComPtr<ID3D11DepthStencilView>* dsvs, ComPtr<ID3D11ShaderResourceView>& srv) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = size; d.MipLevels = 1; d.ArraySize = n; d.Format = DXGI_FORMAT_R32_TYPELESS; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture2D(&d, nullptr, &tex));
            for (UINT k = 0; k < n; k++) { D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY; dv.Texture2DArray.FirstArraySlice = k; dv.Texture2DArray.ArraySize = 1; HR(dev->CreateDepthStencilView(tex.Get(), &dv, &dsvs[k])); }
            D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_FLOAT;
            if (n > 1) { sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY; sv.Texture2DArray.MipLevels = 1; sv.Texture2DArray.ArraySize = n; }
            else { sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = 1; }
            HR(dev->CreateShaderResourceView(tex.Get(), &sv, &srv));
        };
        depthArray(1024, 1, occTex, &occDSV, occSRV);
        EnsureLightShadowMaps();
    }

void App::EnsureLightShadowMaps() {   // the lamps' shadow maps: as many and as sharp as the settings say (sharper ones step down if they would take too much memory)
        int n = std::clamp(settings.lightShadows, 0, LSH_MAX), res = settings.lightShadowRes <= 128 ? 128 : settings.lightShadowRes <= 256 ? 256 : settings.lightShadowRes <= 512 ? 512 : 1024;
        double budget = std::max(256.0 * 1024 * 1024, (double)vramBytes / 8);   // (an eighth of the card's memory: 1 GB on an 8 GB card)
        while (res > 128 && (double)std::max(n, 1) * 6 * res * res * 4 * 2 > budget) res /= 2;   // (the map and its baked blocks: too many sharp ones step down to fit)
        if (n == lshCount && res == lshRes && lshTex) return;
        if (lshSRV) retired.push_back(lshSRV);
        lshCount = n; lshRes = res; int slices = std::max(1, n) * 6;
        lshTex.Reset(); lshSRV.Reset(); lshDSV.assign(slices, nullptr); lshStatic.Reset(); lshStaticDSV.assign(slices, nullptr);
        D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = (UINT)res; d.MipLevels = 1; d.ArraySize = (UINT)slices; d.Format = DXGI_FORMAT_R32_TYPELESS; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        HR(dev->CreateTexture2D(&d, nullptr, &lshTex));
        { D3D11_TEXTURE2D_DESC sd2 = d; sd2.BindFlags = D3D11_BIND_DEPTH_STENCIL; HR(dev->CreateTexture2D(&sd2, nullptr, &lshStatic));
          for (int k = 0; k < slices; k++) { D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY; dv.Texture2DArray.FirstArraySlice = (UINT)k; dv.Texture2DArray.ArraySize = 1; HR(dev->CreateDepthStencilView(lshStatic.Get(), &dv, &lshStaticDSV[k])); } }
        for (int k = 0; k < slices; k++) { D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY; dv.Texture2DArray.FirstArraySlice = (UINT)k; dv.Texture2DArray.ArraySize = 1; HR(dev->CreateDepthStencilView(lshTex.Get(), &dv, &lshDSV[k])); }
        D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_FLOAT; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY; sv.Texture2DArray.MipLevels = 1; sv.Texture2DArray.ArraySize = (UINT)slices;
        HR(dev->CreateShaderResourceView(lshTex.Get(), &sv, &lshSRV));
        lshSlots.assign(std::max(n, 0), LshSlot{});   // (every map drawn again)
    }

std::vector<App::LampProxy> App::RealLampLights(I3 k0, I3 k1, bool mergeMany) {
        std::vector<LampProxy> out; if (!world) return out;
        std::vector<LampOne> reals;   // real lamp blocks; out: its shadow view sits in front of its open faces; eye: where that view is
        {
            for (int ky = k0.y; ky <= k1.y; ky++)
                for (int kz = k0.z; kz <= k1.z; kz++)
                    for (int kx = k0.x; kx <= k1.x; kx++) {
                        const Chunk* ch = world->chunk({ kx, ky, kz }); if (!ch || !ch->emitters) continue;
                        uint64_t sig = ch->version;   // (it and the chunks beside it: a lamp's open faces look into them)
                        { const int D6[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
                          for (auto& dd : D6) { const Chunk* nb = world->chunk({ kx + dd[0], ky + dd[1], kz + dd[2] }); sig = sig * 1000003u + (nb ? nb->version + 1 : 0); } }
                        LampChunk& e = lampCache[I3{ kx, ky, kz }];
                        if (!e.have || e.sig != sig) {   // (scanned again only when it or a neighbour changed: walking around costs nothing)
                            e.list.clear(); e.sig = sig; e.have = true;
                            for (int ly = 0; ly < CS; ly++) for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
                                BlockId b = ch->get(lx, ly, lz); if (b == AIR) continue;
                                const BlockDef& def = world->reg.get(b); if (!def.lightOf() || !def.isReal() || def.liquid) continue;
                                LampOne o; o.p = V3{ kx * (double)CS + lx + 0.5, ky * (double)CS + ly + 0.5, kz * (double)CS + lz + 0.5 }; def.lightLevels(o.lv); o.out = false;
                                o.x = kx * CS + lx; o.y = ky * CS + ly; o.z = kz * CS + lz; o.eye = o.p; o.type = typeOf(b);
                                if (std::max({ o.lv[0], o.lv[1], o.lv[2] }) <= 0) continue;
                                {   // the light comes out of its open faces: set into a wall or a ceiling, it sits just in front of it (not in the middle, where the blocks around would shade it)
                                    int wx = kx * CS + lx, wy = ky * CS + ly, wz = kz * CS + lz; V3 open{ 0, 0, 0 }; int n = 0;
                                    const int D6[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
                                    for (auto& dd : D6) {
                                        BlockId nb = world->get(wx + dd[0], wy + dd[1], wz + dd[2]);
                                        bool shut = nb != AIR && world->reg.get(nb).render == Render::Opaque && resolveShape(nb, world->reg.get(nb)) == Shapes::FULL;
                                        if (!shut) { open = open + V3{ (double)dd[0], (double)dd[1], (double)dd[2] }; n++; }
                                    }
                                    if (n == 0) continue;   // (buried: it lights nothing)
                                    V3 off{ std::clamp(open.x * 0.6, -0.6, 0.6), std::clamp(open.y * 0.6, -0.6, 0.6), std::clamp(open.z * 0.6, -0.6, 0.6) };
                                    if (n <= 3 && (std::fabs(off.x) >= 0.5 || std::fabs(off.y) >= 0.5 || std::fabs(off.z) >= 0.5)) { o.eye = o.p + off; o.out = true; }   // (only its shadow view moves: the light itself is its whole surface)   // (standing free: it stays in the middle, else it would shade the floor round itself)
                                }
                                e.list.push_back(o);
                            }
                        }
                        reals.insert(reals.end(), e.list.begin(), e.list.end());
                    }
            // the light comes from the lamps' surface (every side that isn't against a block): lamps of one colour next to each other become one
            // glowing box (up to 8 x 8 x 8) - one light, one shadow view, one shadow test, instead of one per block
            struct Box { int x0, y0, z0, x1, y1, z1; int lv[3]; int n; V3 eye; bool out; GlowAnimSettings anim; uint32_t seed; };
            std::vector<Box> boxes;
            {
                std::unordered_map<int64_t, int> at; auto key = [](int x, int y, int z) { return ((int64_t)(x & 0x1FFFFF) << 42) | ((int64_t)(y & 0x1FFFFF) << 21) | (int64_t)(z & 0x1FFFFF); };
                std::sort(reals.begin(), reals.end(), [](const LampOne& a, const LampOne& b) { return std::tie(a.y, a.z, a.x) < std::tie(b.y, b.z, b.x); });
                for (int i = 0; i < (int)reals.size(); i++) at[key(reals[i].x, reals[i].y, reals[i].z)] = i;
                std::vector<char> used(reals.size(), 0);
                for (int i = 0; i < (int)reals.size(); i++) {
                    if (used[i]) continue; const LampOne& c = reals[i];
                    const GlowAnimSettings cAnim = BlockGlowAnim(world->reg.get(c.type));   // (lamps that blink each at their own moment stay apart)
                    auto same = [&](int x, int y, int z) { auto it = at.find(key(x, y, z)); if (it == at.end() || used[it->second]) return false; const LampOne& o = reals[it->second]; if (cAnim.on() && cAnim.outOfStep) return false; if (BlockGlowAnim(world->reg.get(o.type)) != cAnim) return false; if (flickers.at(x, y, z) || flickers.at(c.x, c.y, c.z)) return false; return o.lv[0] == c.lv[0] && o.lv[1] == c.lv[1] && o.lv[2] == c.lv[2]; };
                    int x1 = c.x, z1 = c.z, y1 = c.y;
                    while (x1 + 1 - c.x < 8 && same(x1 + 1, c.y, c.z)) x1++;
                    for (;;) { if (z1 + 1 - c.z >= 8) break; bool ok = true; for (int x = c.x; x <= x1 && ok; x++) ok = same(x, c.y, z1 + 1); if (!ok) break; z1++; }
                    for (;;) { if (y1 + 1 - c.y >= 8) break; bool ok = true; for (int z = c.z; z <= z1 && ok; z++) for (int x = c.x; x <= x1 && ok; x++) ok = same(x, y1 + 1, z); if (!ok) break; y1++; }
                    Box bx{ c.x, c.y, c.z, x1, y1, z1, { c.lv[0], c.lv[1], c.lv[2] }, 0, c.eye, c.out, cAnim, glowSeedOf(c.x, c.y, c.z) };
                    for (int y = c.y; y <= y1; y++) for (int z = c.z; z <= z1; z++) for (int x = c.x; x <= x1; x++) { int k = at[key(x, y, z)]; used[k] = 1; bx.n++; }
                    boxes.push_back(bx);
                }
            }
            if (boxes.size() <= 160 || !mergeMany) {
                for (const Box& bx : boxes) {
                    V3 mn{ (double)bx.x0, (double)bx.y0, (double)bx.z0 }, mx{ bx.x1 + 1.0, bx.y1 + 1.0, bx.z1 + 1.0 }, c = (mn + mx) * 0.5, half = (mx - mn) * 0.5;
                    int m = std::max({ bx.lv[0], bx.lv[1], bx.lv[2] });
                    double big = std::max({ half.x, half.y, half.z });
                    LampProxy lp; lp.p = c; lp.range = m + 1.5 + std::sqrt((double)bx.n) * 0.5;
                    lp.col = V3{ bx.lv[0] / 15.0, bx.lv[1] / 15.0, bx.lv[2] / 15.0 } * (2.2 * (1 + 0.15 * std::log2((double)bx.n)));
                    lp.half = half + V3{ 0.06, 0.06, 0.06 };   // (its light starts just outside its faces)
                    bool one = bx.n == 1;
                    lp.eye = one ? bx.eye : c; lp.nearZ = one && bx.out ? 0.12f : (float)(big + 0.05);   // its shadow view: in front of a lamp set into a wall, else from its middle, starting just past it
                    lp.anim = bx.anim; lp.seed = bx.seed;
                    out.push_back(lp);
                }
            } else {   // very many (a lit wall far and wide): merged into fewer point lights, bigger cells until there are not too many
                for (int cell = 2; ; cell *= 2) {
                    std::map<std::tuple<int, int, int>, std::vector<const Box*>> g;
                    for (const Box& bx : boxes) g[{ (int)std::floor((bx.x0 + bx.x1 + 1) * 0.5 / cell), (int)std::floor((bx.y0 + bx.y1 + 1) * 0.5 / cell), (int)std::floor((bx.z0 + bx.z1 + 1) * 0.5 / cell) }].push_back(&bx);
                    if (g.size() > 160 && cell < 16) continue;
                    for (auto& kv : g) {
                        V3 p{ 0, 0, 0 }, col{ 0, 0, 0 }; int m = 0, n = 0;
                        for (const Box* bx : kv.second) { p = p + V3{ (bx->x0 + bx->x1 + 1) * 0.5, (bx->y0 + bx->y1 + 1) * 0.5, (bx->z0 + bx->z1 + 1) * 0.5 } * (double)bx->n; col = col + V3{ bx->lv[0] / 15.0, bx->lv[1] / 15.0, bx->lv[2] / 15.0 } * (double)bx->n; m = std::max(m, std::max({ bx->lv[0], bx->lv[1], bx->lv[2] })); n += bx->n; }
                        double k = 1.0 / n; LampProxy lp; lp.p = p * k; lp.range = m + 1.5 + cell * 0.5; lp.col = col * (k * std::sqrt((double)n) * 2.2); lp.nearZ = 0.9f; lp.eye = lp.p;
                        out.push_back(lp);
                    }
                    break;
                }
            }
        }
        return out;
    }

void App::UpdateLampProxies(double dt) {
        {   // real lamp blocks: their spreading light is only a soft fill (the chunks are built again when that changes)
            int want = LampBlocks() > 0 ? (int)std::lround((1 - std::clamp(settings.lampFill, 0.f, 1.f)) * 12) : 0;
            if (want != lampDropNow) { bool first = lampDropNow < 0; lampDropNow = want; setLampFillDrop(want); if (world && !first) { latestSeq.clear(); for (auto& kv : world->chunks) world->dirty.insert(kv.first); } }
        }
        if (info.smoothFaceted != smoothFaceted()) {   // smooth ground's look changed (or another world): every chunk built again
            setSmoothFaceted(info.smoothFaceted);
            if (world && reg.smoothUsed) { latestSeq.clear(); for (auto& kv : world->chunks) world->dirty.insert(kv.first); }
        }
        lampScanAge += dt; if (!world) { lampProxies.clear(); realLamps.clear(); return; }
        V3 d = camPos - lampScanAt; if (lampScanAge < 0.5 && d.x * d.x + d.y * d.y + d.z * d.z < 2.0) return;
        lampScanAge = 0; lampScanAt = camPos; lampProxies.clear(); realLamps.clear();
        bool real = LampBlocks() > 0;
        if (real) {
            const int RR = (int)std::clamp(settings.lampDistance, 16.f, 256.f); int cx = (int)std::floor(camPos.x), cy = (int)std::floor(camPos.y), cz = (int)std::floor(camPos.z);
            realLamps = RealLampLights({ floorDiv(cx - RR, CS), floorDiv(cy - RR, CS), floorDiv(cz - RR, CS) }, { floorDiv(cx + RR, CS), floorDiv(cy + RR, CS), floorDiv(cz + RR, CS) }, true);
        }
        lampProxies.clear();
        const int R = 18; int cx = (int)std::floor(camPos.x), cy = (int)std::floor(camPos.y), cz = (int)std::floor(camPos.z);
        struct Cell { V3 p{ 0, 0, 0 }; V3 col{ 0, 0, 0 }; int n = 0, lv = 0; }; std::map<std::tuple<int, int, int>, Cell> cells;
        for (int ky = (int)std::floor((cy - R) / (double)CS); ky <= (int)std::floor((cy + R) / (double)CS); ky++)
            for (int kz = (int)std::floor((cz - R) / (double)CS); kz <= (int)std::floor((cz + R) / (double)CS); kz++)
                for (int kx = (int)std::floor((cx - R) / (double)CS); kx <= (int)std::floor((cx + R) / (double)CS); kx++) {
                    if (!world->emittersNear({ kx, ky, kz })) continue;
                    for (int y = std::max(ky * CS, cy - R); y < std::min(ky * CS + CS, cy + R + 1); y++)
                        for (int z = std::max(kz * CS, cz - R); z < std::min(kz * CS + CS, cz + R + 1); z++)
                            for (int x = std::max(kx * CS, cx - R); x < std::min(kx * CS + CS, cx + R + 1); x++) {
                                BlockId b = world->get(x, y, z); if (b == AIR) continue;
                                const BlockDef& def = world->reg.get(b); if (!def.lightOf()) continue;
                                if (real && def.isReal() && !def.liquid) continue;   // (a real lamp lights objects itself)
                                int lv[3]; def.lightLevels(lv); int m = std::max(lv[0], std::max(lv[1], lv[2])); if (m <= 0) continue;
                                Cell& c = cells[{ (int)std::floor(x / 4.0), (int)std::floor(y / 4.0), (int)std::floor(z / 4.0) }];
                                c.p = c.p + V3{ x + 0.5, y + 0.5, z + 0.5 }; c.col = c.col + V3{ lv[0] / 15.0, lv[1] / 15.0, lv[2] / 15.0 }; c.n++; c.lv = std::max(c.lv, m);
                            }
                }
        for (auto& kv : cells) { const Cell& c = kv.second; double k = 1.0 / c.n; lampProxies.push_back({ c.p * k, c.lv + 1.5, c.col * (k * std::min(2.0, std::sqrt((double)c.n)) * 1.1) }); }
    }

void App::UpdateCamOpen(double dt) {   // how open the sky is around the camera (true darkness: fog and the distance go dark in caves)
        if (!world) return; int open = 0, tot = 0; int y0 = (int)std::floor(camPos.y) + 1;
        for (int dz = -3; dz <= 3; dz += 3) for (int dx = -3; dx <= 3; dx += 3) {
            tot++; int x = (int)std::floor(camPos.x) + dx, z = (int)std::floor(camPos.z) + dz; bool blocked = false;
            for (int y = y0; y < y0 + 72 && !blocked; y++) { BlockId b = world->get(x, y, z); if (b != AIR && world->reg.get(b).render == Render::Opaque) blocked = true; }
            if (!blocked) open++;
        }
        float t = tot ? open / (float)tot : 1; camOpen += (t - camOpen) * (float)(1 - std::exp(-dt * 2.5));
    }

uint16_t App::VoxIndex(BlockId b) {
        if (b == AIR) return 0; auto it = voxIdx.find(b); if (it != voxIdx.end()) return it->second;
        const BlockDef& d = reg.get(b); uint16_t idx = 0;
        if (d.render == Render::Opaque || d.render == Render::Cutout) if (d.shape == Shape::Cube && !d.liquid && voxPal.size() < 65535) {
            if (voxPal.empty()) voxPal.push_back(VoxGpuType{});
            VoxGpuType t{}; for (int f = 0; f < 6; f++) t.faces[f / 2] |= (uint32_t)(d.tex[f] & 0xFFFF) << (16 * (f & 1));
            t.info[0] = d.render == Render::Cutout ? 2 : resolveShape(b, d) != Shapes::FULL ? 3 : 1; t.info[1] = (uint32_t)d.lightOf();   // 3: slopes, slabs, stairs (shown as whole blocks, but never by the surface itself)
            t.info[3] = d.smooth ? 1u : 0u;   // smooth ground: its surface sits below its block's top (for reflection rays only - light rays still stop at it)
            if (d.lightOf() > 0) { int lv[3]; d.lightLevels(lv); t.info[2] = ((uint32_t)(lv[0] * 17) << 16) | ((uint32_t)(lv[1] * 17) << 8) | (uint32_t)(lv[2] * 17); }
            idx = (uint16_t)voxPal.size(); voxPal.push_back(t); voxPalDirty = true;
        }
        voxIdx[b] = idx; return idx;
    }

V3 App::LayerColor(int L) {   // a texture's average colour (linear), for blocks in models
        auto it = layerColor.find(L); if (it != layerColor.end()) return it->second;
        V3 c{ 0.5, 0.5, 0.5 };
        if (L > 0 && L < (int)reg.textureCount()) { const TexImage& im = reg.image(L); double r = 0, g = 0, b = 0; int n = 0;
            for (size_t i = 0; i + 3 < im.rgba.size(); i += 4) if (im.rgba[i + 3] > 127) { r += std::pow(im.rgba[i] / 255.0, 2.2); g += std::pow(im.rgba[i + 1] / 255.0, 2.2); b += std::pow(im.rgba[i + 2] / 255.0, 2.2); n++; }
            if (n) c = { r / n, g / n, b / n }; }
        return layerColor[L] = c;
    }

int App::BrickFor(const std::string& model) {   // its copy (made the first time it is needed); -1: none
        auto it = brickOf.find(model); if (it != brickOf.end()) { brickUsed[it->second] = animTime; return it->second; }
        if (!brickTex) {
            D3D11_TEXTURE3D_DESC d{}; d.Width = 256; d.Height = 256; d.Depth = 32; d.MipLevels = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture3D(&d, nullptr, &brickTex)); HR(dev->CreateShaderResourceView(brickTex.Get(), nullptr, &brickSRV));
        }
        int slot = -1;
        if ((int)brickModel.size() < 64) { slot = (int)brickModel.size(); brickModel.push_back(model); brickUsed.push_back(animTime); }
        else { slot = 0; for (int i = 1; i < 64; i++) if (brickUsed[i] < brickUsed[slot]) slot = i; brickOf.erase(brickModel[slot]); brickModel[slot] = model; brickUsed[slot] = animTime; }
        brickOf[model] = slot;
        const int N = 32; std::vector<double> acc((size_t)N * N * N * 4, 0.0);
        auto add = [&](double fx, double fy, double fz, V3 col) {   // fx..: 0..1 inside the model
            int x = std::clamp((int)(fx * N), 0, N - 1), y = std::clamp((int)(fy * N), 0, N - 1), z = std::clamp((int)(fz * N), 0, N - 1);
            double* a = &acc[(((size_t)z * N + y) * N + x) * 4]; a[0] += col.x; a[1] += col.y; a[2] += col.z; a[3] += 1;
        };
        if (const BlockModel* bm = models.find(model)) {
            for (int z = 0; z < N; z++) for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
                BlockId b = bm->at((int)((x + 0.5) / N * bm->sx), (int)((y + 0.5) / N * bm->sy), (int)((z + 0.5) / N * bm->sz)); if (b == AIR) continue;
                const BlockDef& d = reg.get(b); if (d.render == Render::Air || d.liquid || d.shape != Shape::Cube) continue;
                add((x + 0.5) / N, (y + 0.5) / N, (z + 0.5) / N, LayerColor(d.tex[F_PY]));
            }
        } else if (auto mi = meshModels.find(model); mi != meshModels.end()) {
            const MeshModel& mm = mi->second; double sx = std::max(1e-6, mm.sx), sy = std::max(1e-6, mm.sy), sz = std::max(1e-6, mm.sz);
            double cell = std::min({ sx, sy, sz }) / N; long budget = 3000000;
            auto texel = [&](float u, float v) { int tx = ((int)std::floor(u * mm.tw) % mm.tw + mm.tw) % mm.tw, ty = ((int)std::floor(v * mm.th) % mm.th + mm.th) % mm.th; size_t i = ((size_t)ty * mm.tw + tx) * 4;
                return i + 3 < mm.tex.size() ? V3{ std::pow(mm.tex[i] / 255.0, 2.2), std::pow(mm.tex[i + 1] / 255.0, 2.2), std::pow(mm.tex[i + 2] / 255.0, 2.2) } : V3{ 0.7, 0.7, 0.7 }; };
            for (size_t t = 0; t + 2 < mm.idx.size() && budget > 0; t += 3) {
                const MeshVert &A = mm.raw[mm.idx[t]], &B = mm.raw[mm.idx[t + 1]], &C = mm.raw[mm.idx[t + 2]];
                V3 a = mm.blockPos(A), b = mm.blockPos(B), c = mm.blockPos(C);
                double e = std::max({ length(b - a), length(c - a), length(c - b) }); int n = std::clamp((int)std::ceil(e / cell * 1.5), 1, 48);
                for (int i = 0; i <= n; i++) for (int j = 0; i + j <= n; j++) {
                    double u = (double)i / n, v = (double)j / n; V3 p = a + (b - a) * u + (c - a) * v;
                    float tu = (float)(A.uv[0] + (B.uv[0] - A.uv[0]) * u + (C.uv[0] - A.uv[0]) * v), tv = (float)(A.uv[1] + (B.uv[1] - A.uv[1]) * u + (C.uv[1] - A.uv[1]) * v);
                    add(p.x / sx, p.y / sy, p.z / sz, texel(tu, tv)); budget--;
                }
            }
        }
        std::vector<uint8_t> px((size_t)N * N * N * 4, 0);
        for (size_t i = 0; i < (size_t)N * N * N; i++) { double* a = &acc[i * 4]; if (a[3] <= 0) continue;
            for (int k = 0; k < 3; k++) px[i * 4 + k] = (uint8_t)std::clamp((int)std::lround(std::pow(a[k] / a[3], 1 / 2.2) * 255), 0, 255); px[i * 4 + 3] = 255; }
        D3D11_BOX box{ (UINT)(slot % 8 * N), (UINT)(slot / 8 * N), 0, (UINT)(slot % 8 * N + N), (UINT)(slot / 8 * N + N), (UINT)N };
        ctx->UpdateSubresource(brickTex.Get(), 0, &box, px.data(), N * 4, N * N * 4);
        return slot;
    }

bool App::VoxAxes(std::vector<ObjVoxGpu>& out, const std::string& model, V3 pos, V3 ax, V3 ay, V3 az) {
        if (out.size() >= 48) return false;
        WorldObject probe; probe.model = model; FrameRef m = ModelOf(probe); if (!m || m->sx <= 0 || m->sy <= 0 || m->sz <= 0) return false;
        double det = dot(ax, cross(ay, az)); if (std::fabs(det) < 1e-12) return false;
        int b = BrickFor(model); if (b < 0) return false;
        V3 r[3] = { cross(ay, az) * (1 / det), cross(az, ax) * (1 / det), cross(ax, ay) * (1 / det) }, d = camPos - pos;
        double size[3] = { m->sx, m->sy, m->sz }, piv[3] = { m->pivot.x, m->pivot.y, m->pivot.z };
        ObjVoxGpu g{}; float* rows[3] = { g.r0, g.r1, g.r2 };
        for (int i = 0; i < 3; i++) { rows[i][0] = (float)(r[i].x / size[i]); rows[i][1] = (float)(r[i].y / size[i]); rows[i][2] = (float)(r[i].z / size[i]); rows[i][3] = (float)((dot(r[i], d) + piv[i]) / size[i]); }
        g.info[0] = (float)b; out.push_back(g); return true;
    }

bool App::VoxObject(std::vector<ObjVoxGpu>& out, const WorldObject& o) {   // a placed object (turned by its yaw, stretched to its size)
        FrameRef m = ModelOf(o); if (!m || m->sx <= 0 || m->sy <= 0 || m->sz <= 0) return false;
        V3 k = objectStretch(o, *m), ax, ay, az; turnAxes(o.yaw, o.pitch, o.roll, ax, ay, az);
        return VoxAxes(out, o.model, o.pos, ax * k.x, ay * k.y, az * k.z);
    }

void App::UpdateObjectVoxels() {   // the nearest objects and things that move (enemies, the Morph Ball, missiles, drops) for this frame's reflection rays
        objVoxCount = 0; if (!voxReady || !world) return;
        if (!objVoxBuf) objVoxBuf = MakeStructured(48, sizeof(ObjVoxGpu), objVoxSRV);
        struct Near { double dist; int what; size_t i; };   // what: 0 object, 1 enemy, 2 the ball, 3 a missile, 4 a drop
        std::vector<Near> nearList;
        auto consider = [&](V3 p, int what, size_t i) { double dist = length(p - camPos); if (dist < 72) nearList.push_back({ dist, what, i }); };
        for (size_t i = 0; i < objects.size(); i++) {
            const WorldObject& o = objects[i];
            if (o.kind == ObjKind::Trigger || o.kind == ObjKind::Light || o.kind == ObjKind::Particles || o.kind == ObjKind::MapCamera || Gone(o) || IsBuiltin(o.model)) continue;
            if (o.kind == ObjKind::Pickup && playMode && inv.has(o.id)) continue;
            if (o.kind == ObjKind::Enemy) { if (playMode && EnemyDrawable(o)) consider(enemyRt[o.id].pos, 1, i); continue; }
            consider(o.pos, 0, i);
        }
        if (playMode && player.ball) consider(BallCentre(), 2, 0);
        for (size_t i = 0; i < shots.size(); i++) if (shots[i].mtype >= 0 && shots[i].age < 50 && shots[i].mtype < (int)weapons.missileTypes.size()) consider(shots[i].pos, 3, i);
        for (size_t i = 0; i < enemyDrops.size(); i++) consider(enemyDrops[i].pos, 4, i);
        std::sort(nearList.begin(), nearList.end(), [](const Near& a, const Near& b) { return a.dist < b.dist; });
        std::vector<ObjVoxGpu> out;
        for (const Near& n : nearList) {
            if (out.size() >= 48) break;
            if (n.what == 0) { const WorldObject& src = objects[n.i]; WorldObject o = src; o.pos = src.pos + PlatformOffsets(src)[0];
                WorldObject cat; bool chid; if (!cutRt.empty() && CutObjectActor(src, cat, chid)) { if (chid) continue; o = cat; }   // (moved by a cutscene: where it is now, not where it stands)
                VoxObject(out, o); }
            else if (n.what == 1) {   // an enemy where it is now, turned and leaning as drawn (its model at rest)
                const WorldObject& o = objects[n.i]; const EnemyState& st = enemyRt[o.id]; const EnemyType* t = enemies.find(st.type); if (!t) continue;
                double sc = EnemyFit(*t); V3 up = Norm(st.up), fw = st.fwd, rt = Norm(cross(up, fw)); fw = cross(rt, up);
                VoxAxes(out, t->model, st.pos, rt * sc, up * sc, fw * sc);
            }
            else if (n.what == 2) {   // the Morph Ball, rolling
                const std::string& model = game.player.ballModel.empty() ? std::string("@morph-ball") : game.player.ballModel;
                FrameRef m = ModelNamed(model); if (!m) continue;
                double sz = game.player.ballSize / std::max(0.05, std::max({ m->sx, m->sy, m->sz })); V3 pv = BallPivotIn(*m), ax = ballAx * sz, ay = ballAy * sz, az = ballAz * sz;
                VoxAxes(out, model, BallCentre() - (ax * pv.x + ay * pv.y + az * pv.z), ax, ay, az);
            }
            else if (n.what == 3) {   // a missile, flying
                const Shot& sh = shots[n.i]; const MissileType& mt = weapons.missileTypes[sh.mtype]; const std::string& model = mt.model.empty() ? std::string("@missile") : mt.model;
                FrameRef f = ModelNamed(model); if (!f) continue;
                double k = std::max(0.05f, mt.size) / std::max(0.05, f->sz); V3 d = sh.dir;
                V3 side = std::fabs(d.y) > 0.95 ? V3{ 1, 0, 0 } : Norm(cross({ 0, 1, 0 }, d)), up = cross(d, side);
                double a = sh.spin, ca = std::cos(a), sa = std::sin(a); V3 ax = (side * ca + up * sa) * k, ay = (up * ca - side * sa) * k, az = d * k;
                V3 centre = sh.pos - d * (mt.size * 0.5);
                VoxAxes(out, model, centre - ay * (f->sy * 0.5), ax, ay, az);
            }
            else {   // a drop (energy, missiles), bobbing and spinning
                const EnemyDropRt& d = enemyDrops[n.i]; const DropLook* lk = enemies.drop(d.what);
                WorldObject at; at.model = d.what == "Energy" ? "@health" : "@gem"; at.scale = 0.55;
                if (lk) { bool big = lk->bigFrom > 0 && d.amount >= lk->bigFrom && !lk->bigModel.empty(); if (big) { at.model = lk->bigModel; at.scale = lk->bigScale; } else { if (!lk->model.empty()) at.model = lk->model; at.scale = lk->scale; } }
                if (!ModelOf(at)) at.model = d.what == "Energy" ? "@health" : "@gem";
                at.pos = d.pos + V3{ 0, (lk ? lk->bob : 0.1) * std::sin(animTime * 3 + d.id), 0 }; at.yaw = animTime * (lk ? lk->spin : 120.f) + d.id * 37;
                VoxObject(out, at);
            }
        }
        if (!out.empty()) Upload(objVoxBuf.Get(), out.data(), out.size() * sizeof(ObjVoxGpu));
        objVoxCount = (int)out.size();
    }

void App::ResetVoxels() {
        brickOf.clear(); brickModel.clear(); brickUsed.clear(); layerColor.clear(); voxIdx.clear(); voxPal.clear(); voxPalDirty = true; for (auto& sl : voxSlots) sl = VoxSlot{}; voxReady = false; }

void App::UpdateVoxels() {
        bool want = settings.rayTracing && ((settings.reflections > 0 && settings.rtReflect) || settings.probes > 0 || LampBlocks() >= 2);   // (lamps without a shadow map step through it)
        if (!world || !want) { voxReady = false; return; }   // (reflection rays, light probes and lamp shadows step through it)
        if (!voxTex) {
            D3D11_TEXTURE3D_DESC d{}; d.Width = VCX * CS; d.Height = VCY * CS; d.Depth = VCZ * CS; d.MipLevels = 1; d.Format = DXGI_FORMAT_R16_UINT; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            std::vector<uint16_t> zero((size_t)d.Width * d.Height * d.Depth, 0); D3D11_SUBRESOURCE_DATA sd{ zero.data(), d.Width * 2, d.Width * d.Height * 2 };
            HR(dev->CreateTexture3D(&d, &sd, &voxTex)); HR(dev->CreateShaderResourceView(voxTex.Get(), nullptr, &voxSRV));
            voxSlots.assign(VCX * VCY * VCZ, VoxSlot{});
            D3D11_TEXTURE3D_DESC e = d; e.Width /= VOXG; e.Height /= VOXG; e.Depth /= VOXG; e.Format = DXGI_FORMAT_R8_UINT;
            std::vector<uint8_t> none((size_t)e.Width * e.Height * e.Depth, 0); D3D11_SUBRESOURCE_DATA se{ none.data(), e.Width, e.Width * e.Height };   // (0: not known to be empty - every slot is sent anyway)
            HR(dev->CreateTexture3D(&e, &se, &voxEmptyTex)); HR(dev->CreateShaderResourceView(voxEmptyTex.Get(), nullptr, &voxEmptySRV));
        }
        I3 cc = chunkOf(ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z)); voxC0 = { cc.x - VCX / 2, cc.y - VCY / 2, cc.z - VCZ / 2 };
        struct Stale { int slot; I3 k; int d; }; std::vector<Stale> stale;
        auto md = [](int a, int m) { return ((a % m) + m) % m; };
        for (int y = 0; y < VCY; y++) for (int z = 0; z < VCZ; z++) for (int x = 0; x < VCX; x++) {
            I3 k{ voxC0.x + x, voxC0.y + y, voxC0.z + z }; int slot = (md(k.y, VCY) * VCZ + md(k.z, VCZ)) * VCX + md(k.x, VCX);
            const Chunk* c = world->chunk(k); uint32_t ver = c ? c->version : 0xFFFFFFFEu;
            const VoxSlot& sl = voxSlots[slot]; if (!(sl.key == k) || sl.ver != ver) stale.push_back({ slot, k, std::abs(k.x - cc.x) + std::abs(k.y - cc.y) + std::abs(k.z - cc.z) });
        }
        std::sort(stale.begin(), stale.end(), [](const Stale& a, const Stale& b) { return a.d < b.d; });
        static std::vector<uint16_t> buf(CS * CS * CS);
        for (size_t n = 0; n < stale.size() && n < 24; n++) {
            const Stale& st = stale[n]; const Chunk* c = world->chunk(st.k);
            if (c && c->nonAir > 0) { for (int y = 0; y < CS; y++) for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) buf[(z * CS + y) * CS + x] = VoxIndex(c->b[(y * CS + z) * CS + x]); }
            else std::fill(buf.begin(), buf.end(), (uint16_t)0);
            int sx = md(st.k.x, VCX) * CS, sy = md(st.k.y, VCY) * CS, sz = md(st.k.z, VCZ) * CS;
            D3D11_BOX box{ (UINT)sx, (UINT)sy, (UINT)sz, (UINT)(sx + CS), (UINT)(sy + CS), (UINT)(sz + CS) };
            ctx->UpdateSubresource(voxTex.Get(), 0, &box, buf.data(), CS * 2, CS * CS * 2);
            {   // its empty-space cells
                constexpr int G = CS / VOXG; uint8_t emp[G * G * G];
                for (int gz = 0; gz < G; gz++) for (int gy = 0; gy < G; gy++) for (int gx = 0; gx < G; gx++) {
                    bool any = false;
                    for (int z = gz * VOXG; z < gz * VOXG + VOXG && !any; z++) for (int y = gy * VOXG; y < gy * VOXG + VOXG && !any; y++) for (int x = gx * VOXG; x < gx * VOXG + VOXG; x++)
                        if (buf[(z * CS + y) * CS + x]) { any = true; break; }
                    emp[(gz * G + gy) * G + gx] = any ? 0 : 1;
                }
                D3D11_BOX eb{ (UINT)(sx / VOXG), (UINT)(sy / VOXG), (UINT)(sz / VOXG), (UINT)(sx / VOXG + G), (UINT)(sy / VOXG + G), (UINT)(sz / VOXG + G) };
                ctx->UpdateSubresource(voxEmptyTex.Get(), 0, &eb, emp, G, G * G);
            }
            voxSlots[st.slot].key = st.k; voxSlots[st.slot].ver = c ? c->version : 0xFFFFFFFEu;
        }
        if (voxPalDirty && !voxPal.empty()) {
            if (voxPal.size() > voxPalCap) { voxPalCap = std::max<size_t>(voxPal.size() * 2, 256); voxPalBuf = MakeStructured((UINT)voxPalCap, sizeof(VoxGpuType), voxPalSRV); }
            Upload(voxPalBuf.Get(), voxPal.data(), voxPal.size() * sizeof(VoxGpuType)); voxPalDirty = false;
        }
        voxReady = !voxPal.empty() && voxPalSRV;
    }

MirrorPlane App::FloorMirror() {
        floorAge += ImGui::GetIO().DeltaTime; V3 dm = camPos - floorAt;
        if (floorAge < 0.25 && dm.x * dm.x + dm.y * dm.y + dm.z * dm.z < 1) return floorPlane.valid && camPos.y > floorPlane.coord + 0.05 ? floorPlane : MirrorPlane{};
        floorAge = 0; floorAt = camPos; floorPlane = MirrorPlane{};
        std::unordered_map<BlockId, float> shineOf; std::map<int, float> score;   // height (sixteenths) -> how much shiny floor there is
        V3 fw = player.forward(); bool wet = weather.wetness > 0.3f && envState.now.atmosphere > 0.5f;
        int cx = ifloor(camPos.x), cy = ifloor(camPos.y), cz = ifloor(camPos.z), R = 32;
        for (int z = cz - R; z <= cz + R; z += 2) for (int x = cx - R; x <= cx + R; x += 2) {   // (every other column: a quarter of the work, the same answer)
            double dx = x + 0.5 - camPos.x, dz = z + 0.5 - camPos.z, hd = std::sqrt(dx * dx + dz * dz); if (hd > R) continue;
            if (hd > 3 && (dx * fw.x + dz * fw.z) / hd < -0.2) continue;   // behind you
            BlockId above = world->get(x, cy + 1, z);
            for (int y = cy; y >= cy - 12; y--) {
                BlockId b = world->get(x, y, z); if (b == AIR) { above = b; continue; }
                const BlockDef& d = reg.get(b); float top = 1, s = 0;
                if (d.liquid == 1) { top = liquidLevel(b) / 16.f * 0.92f; s = 1; }
                else if (d.render == Render::Opaque || d.render == Render::Cutout) {
                    auto it = shineOf.find(b);
                    if (it == shineOf.end()) { int L = d.tex[F_PY]; float sh = std::max(d.shine, d.mirror ? 1.f : 0.f); if (L > 0 && L < (int)reg.textureCount()) sh = std::max(sh, materials.of(reg.image(L).name).shine); it = shineOf.emplace(b, sh).first; }
                    s = it->second >= 0.4f ? it->second : wet ? 0.5f : 0.f;
                    if (resolveShape(b, d) != Shapes::FULL) s = 0;   // (slabs, stairs: not a floor)
                    if (s > 0 && d.smooth) {   // smooth ground is only flat where its neighbours are as high (else its top is a slope, not at y + 1: no mirror)
                        for (int k = 0; k < 4 && s > 0; k++) { int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
                            BlockId nb = world->get(nx, y, nz), na = world->get(nx, y + 1, nz);
                            if (nb == AIR || nb == UNKNOWN || reg.get(nb).render != Render::Opaque || (na != AIR && na != UNKNOWN && reg.get(na).render == Render::Opaque)) s = 0; }
                    }
                }
                if (s > 0 && (above == AIR || reg.get(above).render != Render::Opaque)) score[(int)std::lround((y + top) * 16)] += s / (1 + hd / 10);
                break;   // only the topmost thing in this column below you
            }
        }
        float best = 0; int bestH = 0; for (auto& kv : score) if (kv.second > best) { best = kv.second; bestH = kv.first; }
        if (best < 4) return MirrorPlane{};
        double h = bestH / 16.0; if (camPos.y < h + 0.05) return MirrorPlane{};
        floorPlane.valid = true; floorPlane.axis = 1; floorPlane.sign = 1; floorPlane.coord = h; floorPlane.center = { camPos.x, h, camPos.z }; floorPlane.dist = camPos.y - h;
        return floorPlane;
    }

bool App::BlocksSky(BlockId b) {
        if (b == AIR) return false; auto it = opaqueCache.find(b); if (it != opaqueCache.end()) return it->second != 0;
        const BlockDef& d = world->reg.get(b); bool s = d.render == Render::Opaque && resolveShape(b, d) == Shapes::FULL;
        opaqueCache[b] = s ? 1 : 0; return s;
    }

I3 App::SkyVolOriginFor(V3 c) const {
        auto snap = [](double v, int half) { return (int)std::floor((v - half) / 8.0) * 8; };
        return { snap(c.x, SVX / 2), snap(c.y, SVY / 2), snap(c.z, SVZ / 2) };
    }

uint64_t App::SkyVolSignature(I3 o) const {   // changes when any chunk in (or above) the volume changes, loads or unloads
        uint64_t h = 1469598103934665603ull;
        for (const Box3& b : world->sightBlockers) {   // shut doors (opening one lets the light in)
            const double v[6] = { b.lo.x, b.lo.y, b.lo.z, b.hi.x, b.hi.y, b.hi.z };
            for (double x : v) h = (h ^ (uint64_t)(int64_t)std::llround(x * 64)) * 1099511628211ull;
        }
        for (int cy = (int)std::floor(o.y / (double)CS); cy <= (int)std::floor((o.y + SVY + 63) / (double)CS); cy++)
            for (int cz = (int)std::floor(o.z / (double)CS); cz <= (int)std::floor((o.z + SVZ - 1) / (double)CS); cz++)
                for (int cx = (int)std::floor(o.x / (double)CS); cx <= (int)std::floor((o.x + SVX - 1) / (double)CS); cx++) {
                    const Chunk* c = world->chunk({ cx, cy, cz }); uint64_t v = c ? 0x9E3779B97F4A7C15ull ^ (uint64_t)c->version : 7;
                    h = (h ^ v) * 1099511628211ull;
                }
        return h;
    }

void App::UpdateSkyVolume() {
        if (!world || !info.trueDark) { skyVolValid = false; return; }
        if (!skyVolTex) {
            D3D11_TEXTURE3D_DESC d{}; d.Width = SVX; d.Height = SVY; d.Depth = SVZ; d.MipLevels = 1; d.Format = DXGI_FORMAT_R8_UNORM; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture3D(&d, nullptr, &skyVolTex)); HR(dev->CreateShaderResourceView(skyVolTex.Get(), nullptr, &skyVolSRV));
            D3D11_SAMPLER_DESC sd{}; sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sd.MaxLOD = D3D11_FLOAT32_MAX; HR(dev->CreateSamplerState(&sd, &sampSkyVol));
        }
        if (skyVolBusy) {   // a finished job: upload it
            if (skyVolFuture.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
            std::shared_ptr<SkyVolJob> j = skyVolFuture.get(); skyVolBusy = false;
            if (j) { ctx->UpdateSubresource(skyVolTex.Get(), 0, nullptr, j->out.data(), SVX, SVX * SVY); skyVolOrigin = j->origin; skyVolValid = true; }
            return;
        }
        if (++skyVolTick < 6 && skyVolValid) return; skyVolTick = 0;
        I3 want = SkyVolOriginFor(camPos);
        bool moved = !skyVolValid || std::abs(want.x - skyVolOrigin.x) >= 16 || std::abs(want.y - skyVolOrigin.y) >= 12 || std::abs(want.z - skyVolOrigin.z) >= 16;
        I3 o = moved ? want : skyVolOrigin; uint64_t sig = SkyVolSignature(o);
        if (!moved && sig == skyVolSig) return;
        skyVolSig = sig;
        auto job = std::make_shared<SkyVolJob>(); job->origin = o; job->solid.assign((size_t)SVX * SVY * SVZ, 0); job->topOpen.assign((size_t)SVX * SVZ, 1);
        if (skyLut.size() != world->reg.count()) { skyLut.resize(world->reg.count()); for (size_t i = 0; i < skyLut.size(); i++) skyLut[i] = BlocksSky((BlockId)i) ? 1 : 0; }
        for (int cy = (int)std::floor(o.y / (double)CS); cy <= (int)std::floor((o.y + SVY + 63) / (double)CS); cy++)   // each chunk's mask (kept: only changed ones are made again) - the blocks themselves are gone through in the worker
            for (int cz = (int)std::floor(o.z / (double)CS); cz <= (int)std::floor((o.z + SVZ - 1) / (double)CS); cz++)
                for (int cx = (int)std::floor(o.x / (double)CS); cx <= (int)std::floor((o.x + SVX - 1) / (double)CS); cx++) {
                    const Chunk* c = world->chunk({ cx, cy, cz }); if (!c || c->nonAir == 0) continue;
                    SkyMask& sm = skyMasks[{ cx, cy, cz }];
                    if (sm.ch != c || sm.ver != c->version + 1) {
                        sm.ch = c; sm.ver = c->version + 1; sm.m.fill(0);
                        for (int i = 0; i < CS3; i++) { BlockId b = c->b[i]; if (b != AIR && b < skyLut.size() && skyLut[b]) sm.m[i >> 6] |= 1ull << (i & 63); }
                    }
                    job->masks.push_back({ { cx, cy, cz }, sm.m });
                }
        for (const Box3& b : world->sightBlockers) {   // shut doors: every cell they reach into keeps the sky out
            const double g = 0.02;
            int x0 = std::max(0, ifloor(b.lo.x + g) - o.x), x1 = std::min(SVX - 1, ifloor(b.hi.x - g) - o.x);
            int y0 = std::max(0, ifloor(b.lo.y + g) - o.y), y1 = std::min(SVY + 63, ifloor(b.hi.y - g) - o.y);
            int z0 = std::max(0, ifloor(b.lo.z + g) - o.z), z1 = std::min(SVZ - 1, ifloor(b.hi.z - g) - o.z);
            for (int z = z0; z <= z1; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
                if (y < SVY) job->solid[((size_t)z * SVY + y) * SVX + x] = 1; else job->topOpen[(size_t)z * SVX + x] = 0;
            }
        }
        skyVolBusy = true;
        skyVolFuture = std::async(std::launch::async, [job]() {
            { const I3 o = job->origin;   // the chunks' blocks (the shut doors are in already)
              for (auto& cm : job->masks) { int cx = cm.first.x, cy = cm.first.y, cz = cm.first.z;
                for (int ly = 0; ly < CS; ly++) { int y = cy * CS + ly - o.y; if (y < 0 || y >= SVY + 64) continue;
                    for (int lz = 0; lz < CS; lz++) { int z = cz * CS + lz - o.z; if (z < 0 || z >= SVZ) continue;
                        for (int lx = 0; lx < CS; lx++) { int x = cx * CS + lx - o.x; if (x < 0 || x >= SVX) continue;
                            int i = (ly * CS + lz) * CS + lx; if (!(cm.second[i >> 6] >> (i & 63) & 1)) continue;
                            if (y < SVY) job->solid[((size_t)z * SVY + y) * SVX + x] = 1; else job->topOpen[(size_t)z * SVX + x] = 0;
                        } } } }
              job->masks.clear(); job->masks.shrink_to_fit(); }
            const int N = SVX * SVY * SVZ; job->out.assign(N, 0); std::vector<uint8_t> L(N, 0); std::vector<int> q[16];
            auto at = [](int x, int y, int z) { return (z * SVY + y) * SVX + x; };
            for (int z = 0; z < SVZ; z++) for (int x = 0; x < SVX; x++) {   // straight down from the open sky: full light
                if (!job->topOpen[z * SVX + x]) continue;
                for (int y = SVY - 1; y >= 0 && !job->solid[at(x, y, z)]; y--) { L[at(x, y, z)] = 15; q[15].push_back(at(x, y, z)); }
            }
            for (int lv = 15; lv > 1; lv--)   // then it spreads, one darker each block (down too: under an overhang)
                for (size_t k = 0; k < q[lv].size(); k++) {
                    int i = q[lv][k]; if (L[i] != lv) continue; int x = i % SVX, y = (i / SVX) % SVY, z = i / (SVX * SVY);
                    const int d[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
                    for (auto& dd : d) {
                        int nx = x + dd[0], ny = y + dd[1], nz = z + dd[2]; if (nx < 0 || ny < 0 || nz < 0 || nx >= SVX || ny >= SVY || nz >= SVZ) continue;
                        int j = at(nx, ny, nz); if (job->solid[j] || L[j] >= lv - 1) continue; L[j] = (uint8_t)(lv - 1); q[lv - 1].push_back(j);
                    }
                }
            for (int i = 0; i < N; i++) job->out[i] = (uint8_t)(L[i] * 17);
            return job;
        });
    }

void App::SpawnFx(const ParticleSettings& s, V3 at, V3 dir, uint32_t tint) {
        ParticleSettings p = s; p.dir = dir; if (tint) { p.color1 = tint; }
        if (fx.size() > 64) fx.erase(fx.begin());
        fx.emplace_back(p, (uint32_t)(GetTickCount() + fx.size() * 7919)); fx.back().burstNow(p.burst, at, 0);
    }

void App::UpdateParticles(double dt) {
        // emitters placed in the world (they run in the editor too, so you see what you make)
        std::set<uint32_t> seen;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Particles) continue;
            seen.insert(o.id);
            auto it = emitters.find(o.id); if (it == emitters.end()) it = emitters.emplace(o.id, ParticleEmitter(o.particles, o.id * 2654435761u)).first;
            it->second.s = o.particles;   // edits show at once
            it->second.pitch = o.pitch; it->second.roll = o.roll; it->second.update(dt, EmitterOrigin(o), o.yaw, world.get(), !SwitchedOff(o));
        }
        for (auto it = emitters.begin(); it != emitters.end();) { if (!seen.count(it->first)) it = emitters.erase(it); else ++it; }
        for (ParticleEmitter& e : fx) e.update(dt, { 0, 0, 0 }, 0, world.get(), false);
        fx.erase(std::remove_if(fx.begin(), fx.end(), [](const ParticleEmitter& e) { return e.ps.empty(); }), fx.end());
        for (Shot& s : shots) { V3 from = s.mtype >= 0 ? s.pos - s.dir * (double)s.size : s.pos; s.spin += (float)dt * 5; s.trail.update(dt, from, 0, nullptr, s.age < 50); }   // beam tails (missiles: from the back)
    }

void App::CollectLights() {
        struct L { V3 p; double range; V3 col; int type; V3 dir; double cosCone; V3 half; bool objOnly; bool shadow; double dist; bool lamp = false; float nearZ = 0.05f; V3 eye{ 0, 0, 0 }; bool hasEye = false; };   // type 3: a glowing box (half), its shadow view at eye   // lamp: a real lamp block
        std::vector<L> all;
        auto dist = [&](V3 p) { V3 d = p - camPos; return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); };
        auto simple = [&](V3 p, double range, V3 col) { all.push_back({ p, range, col, 0, { 0, -1, 0 }, -1, { 0, 0, 0 }, false, false, dist(p) }); };
        for (const WorldObject& o : objects) {
            if (SwitchedOff(o)) continue;
            if (o.kind == ObjKind::Light) {
                const LightSettings& s = o.light; double k = s.intensity * (s.matchGlow && !o.model.empty() && o.model[0] != '@' ? ObjGlow(o) : glowAt(s.anim, GlowTime(), o.id));   // (its animation, or its model's glow)
                V3 c = ColorOf(s.color); c = { std::pow(c.x, 2.2) * k, std::pow(c.y, 2.2) * k, std::pow(c.z, 2.2) * k };
                V3 dx, dy, d; turnAxes(o.yaw, o.pitch - s.tilt, o.roll, dx, dy, d);   // (where it points: its own tilt on top of the object's turn)
                V3 p{ o.pos.x, o.pos.y + 0.3, o.pos.z };
                int type = s.type == LightType::Spot ? 1 : s.type == LightType::Strip ? 2 : 0;
                V3 half = type == 2 ? d * (double)(s.length * 0.5f) : V3{ 0, 0, 0 };
                if (type == 2) c = c * std::max(1.0, std::sqrt((double)s.length) * 0.8);   // a long tube gives more light
                all.push_back({ p, std::max(0.5f, s.range), c, type, d, std::cos(s.cone * 3.14159265358979 / 180), half, false, s.shadows, dist(p) });
            } else if (o.kind != ObjKind::Enemy && !o.model.empty() && o.model[0] != '@' && !Hid(o.id)) {   // a model with an emission map: a light at its middle
                const ModelEmit& me = ModelEmitOf(o.model); if (!me.on) continue;
                TexMaterial m = materials.of(ModelMatKey(o.model)); if (m.lights <= 0 || m.emit <= 0) continue;
                FrameRef f = ModelOf(o); if (!f) continue; Box3 b = objectBounds(o, *f); V3 p = (b.lo + b.hi) * 0.5;
                float ga = ObjGlow(o); if (ga <= 0.001f) continue;   // (its glow animation: the light goes with it)
                simple(p, std::max(1.0f, m.lights), me.col * (double)(m.emit * 1.2f * ga));
            } else if (o.kind == ObjKind::Particles && o.particles.light) {
                const ParticleSettings& s = o.particles; double k = s.lightIntensity * flickerAt(Flicker::Candle, animTime * 1.3, o.id);
                V3 c0 = ColorOf(s.color0), c1 = ColorOf(s.color1); V3 c{ std::pow((c0.x + c1.x) / 2, 2.2) * k, std::pow((c0.y + c1.y) / 2, 2.2) * k, std::pow((c0.z + c1.z) / 2, 2.2) * k };
                V3 p = EmitterOrigin(o); p.y += 0.4;
                simple(p, std::max(0.5f, s.lightRange), c);
            }
        }
        for (const Shot& s : shots) if (s.age < 50) simple(s.pos, s.missile ? 6.0 : 4.5, s.color * 0.6);
        for (const ParticleEmitter& e : cutFx) if (e.s.light && e.emittingNow && !e.ps.empty()) {   // a cutscene's effects that glow (re-entry fire lights the ship)
            V3 c0 = ColorOf(e.s.color0), c1 = ColorOf(e.s.color1); double k = e.s.lightIntensity;
            simple(e.lastOrigin, std::max(0.5f, e.s.lightRange), V3{ std::pow((c0.x + c1.x) / 2, 2.2) * k, std::pow((c0.y + c1.y) / 2, 2.2) * k, std::pow((c0.z + c1.z) / 2, 2.2) * k });
        }
        for (const Bomb& b : bombsOut) simple(b.pos, 2.5, V3{ 1.6, 1.0, 0.3 } * (0.6 + 0.4 * std::sin(animTime * 18)));
        for (const Flash& fl : flashes) simple(fl.pos, fl.range, fl.col * (1 - fl.t / 0.35));
        for (const ImpactSphere& sp : spheres) { double a = sp.alphaNow(); if (a > 0.02) simple(sp.pos, 1.5 + sp.radiusNow() * 2.5, Linear(sp.color) * (3.5 * a)); }
        if (playMode && weapState.charging && weapState.charge > 0) if (const Beam* b = CurrentBeam()) simple(chargeAt, 2.0 + 2.5 * weapState.charge, Linear(b->color) * (0.6 + 1.6 * weapState.charge));
        for (const EnemyDropRt& d : enemyDrops) if (const DropLook* lk = enemies.drop(d.what)) if (lk->light > 0) {   // glowing drops
            V3 c = ColorOf(lk->lightColor); simple(d.pos, lk->light, V3{ std::pow(c.x, 2.2), std::pow(c.y, 2.2), std::pow(c.z, 2.2) } * (double)lk->lightPower);
        }
        for (const LampProxy& lp : lampProxies) all.push_back({ lp.p, lp.range, lp.col, 0, { 0, -1, 0 }, -1, { 0, 0, 0 }, true, false, dist(lp.p) });
        {   // real lamp blocks, fading out toward their distance (no popping as you walk away)
            double D = std::clamp((double)settings.lampDistance, 16.0, 256.0);
            for (const LampProxy& lp : realLamps) { double dd = dist(lp.p), f = 1 - std::clamp((dd - D * 0.75) / (D * 0.25), 0.0, 1.0); if (f <= 0) continue;
                if (cookLitOn && dd - lp.range > CookLampFar() && CookInArea(lp.p)) continue;   // (the cooked world: its light only reaches where the baked light has taken over)
                if (!loadingOn) {   // (loading: every lamp on, so each one's shadow gets baked - the flicker starts after)
                    if (lp.anim.on()) f *= glowAt(lp.anim, GlowTime(), lp.seed);   // (blinking, pulsing lamp blocks: their light with them)
                    if (!flickers.marks.empty() && lp.half.x <= 0.6 && lp.half.y <= 0.6 && lp.half.z <= 0.6) f *= FlickNow(ifloor(lp.p.x), ifloor(lp.p.y), ifloor(lp.p.z));   // (a marked lamp: flickering - never merged with others, so a single block)
                }   // (dark for a moment: it stays in the list, unlit - so it keeps its baked shadow and never bakes it again when it comes back on)
                bool box = lp.half.x > 0; all.push_back({ lp.p, lp.range, lp.col * (f * f * (3 - 2 * f)), box ? 3 : 0, { 0, -1, 0 }, -1, lp.half, false, LampBlocks() >= 2, dd, true, lp.nearZ, lp.eye, box }); }
        }
        std::sort(all.begin(), all.end(), [](const L& a, const L& b) { return a.dist - a.range < b.dist - b.range; });
        frameLights.clear(); casters.clear();
        EnsureLightShadowMaps(); int wantShadows = lshCount;
        // ---- which lights have shadow maps: the most important in reach (light objects first, then the nearest lamp blocks); one that has a
        // map keeps it (and its slot) while it stays in reach, with a little holding on, so shadows don't come and go as you walk
        std::vector<int> slotOf(all.size(), -1); std::vector<float> keepOf(all.size(), 1.f);
        auto keyOf = [&](const L& l) {   // a light's identity for its map: where it is, how far it reaches, which way it points (a change: drawn again)
            auto q = [](double v) { return (uint64_t)(int64_t)std::llround(v * 4) & 0xFFFFF; };
            uint64_t k = (q(l.p.x) | q(l.p.y) << 20 | q(l.p.z) << 40) ^ ((uint64_t)l.type << 61) ^ 1;
            k ^= (uint64_t)std::llround(l.range * 8) * 0x9E3779B97F4A7C15ull; if (l.type == 1) k ^= (uint64_t)std::llround((l.dir.x * 7 + l.dir.y * 131 + l.dir.z * 1031 + l.cosCone * 9973) * 100) * 0xC2B2AE3D27D4EB4Full;
            return k ? k : 1; };
        if (meshesChanged.size() >= 512) for (LshSlot& sl : lshSlots) sl.valid = false;   // (a whole new world around you: every map again)
        if (wantShadows > 0) {
            double D = std::clamp((double)settings.lightShadowDist, 8.0, 256.0);
            std::unordered_map<uint64_t, int> had; for (int sI = 0; sI < (int)lshSlots.size(); sI++) if (lshSlots[sI].key) had[lshSlots[sI].key] = sI;
            struct Cand { size_t i; uint64_t key; double prio; };
            std::vector<Cand> cand;
            for (size_t i = 0; i < all.size(); i++) {
                const L& l = all[i]; if (!l.shadow) continue; uint64_t k = keyOf(l); bool has = had.count(k) > 0;
                if (l.dist > D * (has ? 1.1 : 1.0) || l.dist - l.range > 200) continue;
                cand.push_back({ i, k, (l.lamp ? 0.0 : -100000.0) + l.dist - (has ? 6.0 : 0.0) });   // (having one: a little ahead, so two lamps at the same distance don't swap)
            }
            std::sort(cand.begin(), cand.end(), [](const Cand& a, const Cand& b) { return a.prio < b.prio; });
            if ((int)cand.size() > wantShadows) cand.resize(wantShadows);
            std::vector<uint64_t> keys; for (const Cand& c : cand) keys.push_back(c.key);
            if ((int)lshSlots.size() > wantShadows) lshSlots.resize(wantShadows);
            std::vector<int> got = assignLampSlots(lshSlots, keys, uiClock);   // (uiClock: it runs while loading too - the game's clock stands still then)
            for (size_t k = 0; k < cand.size(); k++) slotOf[cand[k].i] = got[k];
            for (const Cand& c : cand) { double f = 1 - std::clamp((all[c.i].dist - D * 0.8) / (D * 0.2), 0.0, 1.0); keepOf[c.i] = (float)(f * f * (3 - 2 * f)); }
        }
        // what moves (its lamps' maps are drawn again each frame): enemies, the Morph Ball, missiles, doors on the move, platforms, debris, drops
        TrackEditorChanges();   // (the editor: what changed since the frame before)
        lshMovers.clear();
        if (playMode) {
            for (auto& kv : enemyRt) if (kv.second.alive()) { const EnemyType* t = enemies.find(kv.second.type); lshMovers.push_back({ kv.second.pos, t ? std::max(1.0, (double)t->size) : 2.0 }); }
            if (player.ball) lshMovers.push_back({ BallCentre(), 1.0 });
            if (bodyReady && (length(player.vel) > 0.05 || !player.onGround || animTime - bodyMorphOut < 0.5)) lshMovers.push_back({ player.feet + V3{ 0, 0.9, 0 }, 1.3 });   // (her body moving: the lamps' shadows of her follow)
            for (const Shot& sh : shots) if (sh.mtype >= 0 && sh.age < 50) lshMovers.push_back({ sh.pos, 1.0 });
            for (const Debris& d : debris) lshMovers.push_back({ d.pos, 1.0 });
            for (const EnemyDropRt& d : enemyDrops) lshMovers.push_back({ d.pos, 0.6 });
            for (auto& kv : physRt) if (!kv.second.b.asleep) lshMovers.push_back({ kv.second.b.pos, length(kv.second.b.half) });   // (tumbling objects)
            for (auto& kv : cableSim) if (!kv.second.asleep) { Box3 b = kv.second.bounds(); lshMovers.push_back({ (b.lo + b.hi) * 0.5, length(b.hi - b.lo) * 0.5 + 0.5 }); }   // (swaying cables)
            for (const WorldObject& o : objects) {
                if (o.kind == ObjKind::Platform) { V3 at = o.pos + PlatformOffsets(o)[0]; auto it = platShadowAt.find(o.id); bool moved = it == platShadowAt.end() || length(it->second - at) > 1e-4; platShadowAt[o.id] = at; if (moved) lshMovers.push_back({ at, 4.0 }); }   // (only while it actually moves - a resting elevator used to redraw its lamps every frame)
                else if (o.kind == ObjKind::Door) { auto it = doorRt.find(o.id); if (it != doorRt.end() && it->second.state != DoorRuntime::Open && it->second.state != DoorRuntime::Closed) lshMovers.push_back({ o.pos, 4.0 }); }
            }
        }
        int faceBudget = loadingOn ? 96 : 48;   // shadow map sides drawn a frame at most (the nearest first); the rest wait a frame or two
        if (!loadingOn && lshMsPerFace > 0) faceBudget = std::clamp((int)(1.6 / lshMsPerFace), 12, 48);   // (about 1.6 ms of the processor's time a frame: a slower machine draws fewer a frame)
        // which maps get drawn this frame: never-baked first, then changed blocks, then moving copies (lamps beside a platform or an enemy used to
        // take the whole budget every frame - the rest never got baked, and loading waited for them until it gave up)
        std::vector<LshNeed> needs; std::vector<size_t> needOf; std::vector<int> planOf(all.size(), -1);
        for (size_t li = 0; li < all.size() && li < (size_t)MAXLIGHTS; li++) {
            int sI = slotOf[li]; if (sI < 0) continue; const L& l = all[li]; double hl = std::sqrt(l.half.x * l.half.x + l.half.y * l.half.y + l.half.z * l.half.z);
            if (l.dist - l.range - hl > 200) continue;
            LshSlot& slot = lshSlots[sI]; double reach = l.range + hl; LshNeed n; n.faces = l.type == 1 ? 1 : 6; n.baked = slot.valid && slot.staticOk;
            for (const V3& mc : meshesChanged) if (!n.changed) { V3 d = mc - l.p; n.changed = d.x * d.x + d.y * d.y + d.z * d.z < (reach + CS) * (reach + CS); }
            if (!playMode) for (const auto& ch : edChanged) { V3 d = ch.first - l.p; if (d.x * d.x + d.y * d.y + d.z * d.z < (reach + ch.second) * (reach + ch.second)) { slot.staticOk = false; n.baked = false; break; } }   // (the editor: an object changed near it - baked again)
            if (info.lightStyle == LightStyle::Prime) { n.moving = false; planOf[li] = (int)needs.size(); needs.push_back(n); continue; }   // PRIME: lamp shadows baked once, from the blocks - never a moving copy
            for (const auto& mv : lshMovers) if (!n.moving) { V3 d = mv.first - l.p; n.moving = d.x * d.x + d.y * d.y + d.z * d.z < (reach + mv.second) * (reach + mv.second); }
            n.lastLook = !n.moving && slot.hadMover;   // (what moved near it is gone - the ball unmorphed, a crate broke, an enemy died: once more without it)
            planOf[li] = (int)needs.size(); needs.push_back(n);
        }
        std::vector<LshPlan> plan = planLampShadows(needs, faceBudget, loadingOn);
        for (const L& l : all) {
            if ((int)frameLights.size() >= MAXLIGHTS) break; double hl = std::sqrt(l.half.x * l.half.x + l.half.y * l.half.y + l.half.z * l.half.z);
            if (l.dist - l.range - hl > 200) continue;
            V3 r = l.p - camPos; LightGpu g{};
            g.pos[0] = (float)r.x; g.pos[1] = (float)r.y; g.pos[2] = (float)r.z; g.pos[3] = (float)l.range;
            g.col[0] = (float)l.col.x; g.col[1] = (float)l.col.y; g.col[2] = (float)l.col.z; g.col[3] = (float)(l.type + (l.objOnly ? 8 : 0) + (l.lamp && l.shadow ? 16 : 0) + (l.lamp && cookLitOn ? 32 : 0));   // 32: the cooked world's lamp (its baked light takes over far away)   // 16: its shadow through the blocks
            g.dir[0] = (float)l.dir.x; g.dir[1] = (float)l.dir.y; g.dir[2] = (float)l.dir.z; g.dir[3] = (float)l.cosCone;
            g.ext[0] = (float)l.half.x; g.ext[1] = (float)l.half.y; g.ext[2] = (float)l.half.z; g.ext[3] = -1;
            V3 eyeR = (l.hasEye ? l.eye : l.p) - camPos;
            if (l.type == 3) { g.dir[0] = (float)eyeR.x; g.dir[1] = (float)eyeR.y; g.dir[2] = (float)eyeR.z; }   // (a glowing box: dir is where its shadow view is)
            size_t li = (size_t)(&l - all.data());
            if (int sI = slotOf[li]; sI >= 0) {   // a shadow map: kept, or drawn (again) this frame if new or something near it moved or changed
                // its blocks are baked once (again only when blocks near it change); what moves near it is added on a copy of that - cheap
                LshSlot& slot = lshSlots[sI]; double reach = l.range + hl; int pi = planOf[li];
                bool render = pi >= 0 && plan[pi].render, redo = pi >= 0 && plan[pi].bake;
                if (render) { slot.valid = true; if (redo) slot.staticOk = true; slot.hadMover = needs[pi].moving; }
                if (slot.valid) { g.ext[3] = (float)sI + 0.05f + 0.9f * keepOf[li]; ShadowCaster sc{ l.type == 3 ? eyeR : r, reach, l.type, l.dir, l.cosCone, sI, l.lamp ? l.nearZ : 0.05f, render }; sc.redoStatic = render && redo; casters.push_back(sc); }
            }
            frameLights.push_back(g);
        }
        frameLightCount = (int)frameLights.size(); meshesChanged.clear(); meshesAdded.clear(); meshesEdited.clear();
    }

void App::SetClusterMode(bool clustered, int start, int count) {
        ClusterCB c{ { clustered ? 1.f : 0.f, (float)CLX, (float)CLY, (float)CLZ }, { (float)start, (float)count, CL_NEAR, std::log(CL_FAR / CL_NEAR) } };
        ctx->UpdateSubresource(cbCluster.Get(), 0, nullptr, &c, 0, 0); ctx->PSSetConstantBuffers(11, 1, cbCluster.GetAddressOf());
    }

void App::BindLightBuffers(bool hud) {
        ID3D11ShaderResourceView* v[3] = { hud ? hudLightSRV.Get() : lightSRV.Get(), clusterSRV.Get(), clusterIdxSRV.Get() }; ctx->PSSetShaderResources(19, 3, v);
        ID3D11ShaderResourceView* m = lshVPSRV.Get(); ctx->PSSetShaderResources(23, 1, &m);
    }

void App::PrepareLights(const FrameCB& fc) {
        CollectLights();
        static std::vector<uint32_t> cnt, lists, flat; static std::vector<uint32_t> ranges;
        cnt.assign(CLN, 0); lists.resize((size_t)CLN * CLMAX);
        const float th = fc.proj[0], asp = fc.proj[1], lz = std::log(CL_FAR / CL_NEAR);
        auto slice = [&](float z) { return std::clamp((int)(std::log(std::max(z, CL_NEAR) / CL_NEAR) / lz * CLZ), 0, CLZ - 1); };
        for (int i = 0; i < (int)frameLights.size(); i++) {
            const LightGpu& g = frameLights[i];
            float hl = std::sqrt(g.ext[0] * g.ext[0] + g.ext[1] * g.ext[1] + g.ext[2] * g.ext[2]), r = g.pos[3] + hl;
            float vx = g.pos[0] * fc.camR[0] + g.pos[1] * fc.camR[1] + g.pos[2] * fc.camR[2];
            float vy = g.pos[0] * fc.camU[0] + g.pos[1] * fc.camU[1] + g.pos[2] * fc.camU[2];
            float vz = g.pos[0] * fc.camF[0] + g.pos[1] * fc.camF[1] + g.pos[2] * fc.camF[2];
            if (vz + r <= 0) continue;
            int s0 = slice(vz - r), s1 = slice(vz + r);
            // slice by slice: only the part of the light's sphere inside that slice's depths, and the screen cells that part covers
            // (the whole sphere's box in every slice put each light in many cells it never reaches - every pixel there looped over it for nothing)
            for (int z = s0; z <= s1; z++) {
                float za = z == 0 ? -1e30f : CL_NEAR * std::exp(lz * z / CLZ), zb = z == CLZ - 1 ? 1e30f : CL_NEAR * std::exp(lz * (z + 1) / CLZ);
                float zmin = std::max(za, vz - r), zmax = std::min(zb, vz + r); if (zmin > zmax) continue;
                float dz = vz < zmin ? zmin - vz : vz > zmax ? vz - zmax : 0.f, rr = std::sqrt(std::max(r * r - dz * dz, 0.f));   // (its widest there)
                int x0 = 0, x1 = CLX - 1, y0 = 0, y1 = CLY - 1;
                if (zmin > 0.05f) {
                    auto lo = [&](float a) { return a < 0 ? a / zmin : a / zmax; }; auto hi = [&](float a) { return a > 0 ? a / zmin : a / zmax; };
                    float nx0 = lo(vx - rr) / (th * asp), nx1 = hi(vx + rr) / (th * asp), ny0 = lo(vy - rr) / th, ny1 = hi(vy + rr) / th;
                    if (nx1 < -1 || nx0 > 1 || ny1 < -1 || ny0 > 1) continue;
                    x0 = std::clamp((int)std::floor((nx0 * 0.5f + 0.5f) * CLX), 0, CLX - 1); x1 = std::clamp((int)std::floor((nx1 * 0.5f + 0.5f) * CLX), 0, CLX - 1);
                    y0 = std::clamp((int)std::floor((-ny1 * 0.5f + 0.5f) * CLY), 0, CLY - 1); y1 = std::clamp((int)std::floor((-ny0 * 0.5f + 0.5f) * CLY), 0, CLY - 1);
                }
                for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
                    int c = (z * CLY + y) * CLX + x; if (cnt[c] < (uint32_t)CLMAX) lists[(size_t)c * CLMAX + cnt[c]++] = (uint32_t)i;
                }
            }
        }
        ranges.assign((size_t)CLN * 2, 0); flat.clear();
        for (int c = 0; c < CLN; c++) {
            uint32_t n = cnt[c];   // (all of them: the list grows below if it must - a full list used to drop the far boxes' lights)
            ranges[c * 2] = (uint32_t)flat.size(); ranges[c * 2 + 1] = n;
            flat.insert(flat.end(), lists.begin() + (size_t)c * CLMAX, lists.begin() + (size_t)c * CLMAX + n);
        }
        Upload(lightBuf.Get(), frameLights.data(), frameLights.size() * sizeof(LightGpu));
        if (flat.size() > clusterIdxCap) { clusterIdxCap = flat.size() * 3 / 2; clusterIdxSRV.Reset(); clusterIdxBuf = MakeStructured((UINT)clusterIdxCap, 4, clusterIdxSRV); }
        Upload(clusterBuf.Get(), ranges.data(), ranges.size() * 4); Upload(clusterIdxBuf.Get(), flat.data(), flat.size() * 4);
        for (const ShadowCaster& sc : casters) {   // each shadow-casting light: a cube (spotlights: one view along the cone)
            int faces = sc.type == 1 ? 1 : 6; XMVECTOR eye = XMVectorSet((float)sc.rel.x, (float)sc.rel.y, (float)sc.rel.z, 1);
            for (int f = 0; f < faces; f++) {
                XMVECTOR dir, up; float fov = 2 * std::atan(1.03f);
                if (sc.type == 1) { dir = XMVectorSet((float)sc.dir.x, (float)sc.dir.y, (float)sc.dir.z, 0); up = std::fabs(sc.dir.y) > 0.95 ? XMVectorSet(1, 0, 0, 0) : XMVectorSet(0, 1, 0, 0);
                                    fov = std::min(3.0f, 2 * (float)std::acos(std::clamp(sc.cosCone, -1.0, 1.0)) + 0.2f); }
                else {
                    static const float D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
                    dir = XMVectorSet(D[f][0], D[f][1], D[f][2], 0); up = f == 2 ? XMVectorSet(0, 0, -1, 0) : f == 3 ? XMVectorSet(0, 0, 1, 0) : XMVectorSet(0, 1, 0, 0);
                }
                XMMATRIX m = XMMatrixLookToLH(eye, dir, up) * XMMatrixPerspectiveFovLH(fov, 1, sc.nearZ, (float)std::max(1.0, sc.range));
                XMStoreFloat4x4(&lshVP[sc.slot * 6 + f], m);
            }
        }
        if (!casters.empty()) Upload(lshVPBuf.Get(), lshVP, sizeof(XMFLOAT4X4) * std::max(1, lshCount) * 6);
        BindLightBuffers(false); SetClusterMode(true, 0, std::min(frameLightCount, 32));
    }

void App::DrawParticles() {
        std::vector<PVtx> add, soft; std::vector<std::pair<double, size_t>> order;
        auto push = [&](const ParticleEmitter& e) {
            const ParticleSettings& s = e.s;
            for (const Particle& p : e.ps) {
                ParticleLook l = lookOf(e, p); if (l.a <= 0.003f || l.size <= 0.001f) continue;
                V3 r = l.pos - camPos; float k = s.additive ? s.glow * l.a : 1;
                float col[4] = { l.r * k, l.g * k, l.b * k, s.additive ? 1.f : l.a };
                float streak = (s.shape == PShape::Spark ? 1.f : 0.f) + (s.additive ? 0.f : 2.f);
                std::vector<PVtx>& out = s.additive ? add : soft;
                if (!s.additive) order.push_back({ -(r.x * r.x + r.y * r.y + r.z * r.z), out.size() });
                static const float c[6][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, -1 }, { 1, 1 }, { -1, 1 } };
                for (auto& cc : c) out.push_back({ { (float)r.x, (float)r.y, (float)r.z }, { cc[0], cc[1] }, { col[0], col[1], col[2], col[3] }, { l.size, l.rot, (float)s.shape, streak }, { (float)l.vel.x, (float)l.vel.y, (float)l.vel.z } });
            }
        };
        for (auto& kv : emitters) push(kv.second);
        for (auto& e : fx) push(e);
        for (auto& e : cutFx) push(e);   // a cutscene's effects (re-entry fire, landing dust)
        if (playMode) push(chargeFx);   // the charge gathering at the muzzle
        for (auto& b : bombsOut) push(b.fx);
        if (playMode && (game.player.trailStyle != 1)) push(ballTrailFx);   // the morph ball's tail
        if (playMode && game.player.trailStyle != 0 && ballRibbon.size() >= 2) {   // ... or its ribbon of light: a strip facing you, fading away behind
            const PlayerRules& R = game.player; V3 lc = Linear(R.trailColor);
            auto strip = [&](double width, float lifeK, double offset, float bright, int facing, int offFacing) {
                size_t n = ballRibbon.size(); double life = std::max(0.05f, R.trailLife) * lifeK;
                std::vector<V3> sides(n), offs(n); std::vector<float> f(n);
                for (size_t i = 0; i < n; i++) {
                    V3 a = ballRibbon[i > 0 ? i - 1 : 0].pos, b = ballRibbon[i + 1 < n ? i + 1 : n - 1].pos;
                    sides[i] = RibbonSide(facing, b - a, ballRibbon[i].pos - camPos, i ? sides[i - 1] : V3{ 0, 1, 0 }); f[i] = (float)std::min(1.0, ballRibbon[i].age / life);
                    offs[i] = offset != 0 ? RibbonSide(offFacing, b - a, ballRibbon[i].pos - camPos, i ? offs[i - 1] : V3{ 0, 1, 0 }) : V3{ 0, 0, 0 };
                }
                for (size_t i = 0; i + 1 < n; i++) {
                    if (f[i] >= 1 && f[i + 1] >= 1) continue;
                    V3 c[4]; float al[2], ys[2] = { f[i], f[i + 1] };
                    for (int k = 0; k < 2; k++) {
                        size_t j = i + k; double w = width * (1 - R.ribbonTaper * f[j]) * 0.5; V3 m = ballRibbon[j].pos - camPos + offs[j] * (offset * (1 - R.ribbonTaper * f[j]));
                        c[k * 2] = m - sides[j] * w; c[k * 2 + 1] = m + sides[j] * w; al[k] = (float)std::pow(1.0 - f[j], 1.6) * bright * R.ribbonGlow;
                    }
                    auto vtx = [&](int q) { int k = q / 2; float col[4] = { (float)lc.x * al[k], (float)lc.y * al[k], (float)lc.z * al[k], 1 };
                        return PVtx{ { (float)c[q].x, (float)c[q].y, (float)c[q].z }, { (q & 1) ? 1.f : -1.f, ys[k] }, { col[0], col[1], col[2], col[3] }, { 0, 0, 20, 4 }, { 0, 0, 0 } }; };
                    add.push_back(vtx(0)); add.push_back(vtx(1)); add.push_back(vtx(3)); add.push_back(vtx(0)); add.push_back(vtx(3)); add.push_back(vtx(2));
                }
            };
            int fc = std::clamp(R.ribbonFacing, 0, 3);
            if (fc == 3) { strip(std::max(0.02f, R.ribbonWidth), 1, 0, 0.6f, 1, 1); strip(std::max(0.02f, R.ribbonWidth), 1, 0, 0.6f, 2, 2); }   // a cross: each half as bright
            else strip(std::max(0.02f, R.ribbonWidth), 1, 0, 1, fc, fc);
            if (R.ribbonStreaks) {   // thin lines at the band's edges (a cross: top and bottom), turned to the camera so they never vanish edge-on
                int of = fc == 3 ? 1 : fc; double t = std::max(0.015, R.ribbonWidth * 0.06), e = R.ribbonWidth * 0.42;
                strip(t, 1.5f, e, 1.4f, 0, of); strip(t, 1.5f, -e, 1.4f, 0, of);
            }
        }
        for (auto& s : shots) push(s.trail);
        for (auto& kv : emitters) {   // electric arcs: jagged bolts from the emitter to where it points, new ones many times a second (a bright core in a glow)
            const ParticleEmitter& e = kv.second; const ParticleSettings& S = e.s; if (!S.arc || !e.emittingNow) continue;
            double cy = std::cos(e.lastYaw * 3.14159265 / 180), sy = std::sin(e.lastYaw * 3.14159265 / 180);
            V3 a = e.lastOrigin, b = a + V3{ S.arcTo.x * cy + S.arcTo.z * sy, S.arcTo.y, -S.arcTo.x * sy + S.arcTo.z * cy }, ab = b - a;
            double L = std::sqrt(ab.x * ab.x + ab.y * ab.y + ab.z * ab.z); if (L < 0.05) continue;
            V3 dn = ab * (1 / L), s1 = Norm(cross(dn, std::fabs(dn.y) < 0.9 ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 })), s2 = cross(dn, s1);
            uint32_t frame = (uint32_t)(animTime * 18) * 2654435761u ^ (uint32_t)(kv.first * 40503u);
            auto rnd = [&](uint32_t k) { uint32_t h = frame ^ (k * 0x9E3779B9u); h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; return (h & 0xFFFF) / 65535.0 * 2 - 1; };
            auto ch = [](uint32_t c, int sh) { return std::pow(((c >> sh) & 255) / 255.0, 2.2); };
            V3 col{ ch(S.color0, 16), ch(S.color0, 8), ch(S.color0, 0) }; double bright = S.glow * (0.7 + 0.3 * rnd(999));
            for (int bolt = 0; bolt < std::clamp(S.arcBolts, 1, 6); bolt++) {
                const int n = 18; std::vector<V3> pts(n + 1);
                for (int i = 0; i <= n; i++) {
                    double u = (double)i / n, env = std::sin(u * 3.14159265), j = S.arcJag * L * 0.22 * env;
                    pts[i] = a + ab * u + s1 * (rnd(bolt * 97 + i) * j) + s2 * (rnd(bolt * 131 + i + 50) * j);
                }
                auto strip = [&](double width, double k) {
                    V3 prevSide{ 0, 1, 0 }; std::vector<V3> sides(n + 1);
                    for (int i = 0; i <= n; i++) { V3 d = pts[std::min(i + 1, n)] - pts[std::max(i - 1, 0)]; sides[i] = RibbonSide(0, d, pts[i] - camPos, prevSide); prevSide = sides[i]; }
                    for (int i = 0; i < n; i++) {
                        V3 cq[4] = { pts[i] - camPos - sides[i] * (width * 0.5), pts[i] - camPos + sides[i] * (width * 0.5), pts[i + 1] - camPos - sides[i + 1] * (width * 0.5), pts[i + 1] - camPos + sides[i + 1] * (width * 0.5) };
                        auto vtx = [&](int q) { return PVtx{ { (float)cq[q].x, (float)cq[q].y, (float)cq[q].z }, { (q & 1) ? 1.f : -1.f, 0.f }, { (float)(col.x * k), (float)(col.y * k), (float)(col.z * k), 1 }, { 0, 0, 20, 4 }, { 0, 0, 0 } }; };
                        add.push_back(vtx(0)); add.push_back(vtx(1)); add.push_back(vtx(3)); add.push_back(vtx(0)); add.push_back(vtx(3)); add.push_back(vtx(2));
                    }
                };
                strip(0.22, bright * 0.25);   // the glow
                strip(0.05, bright * 1.2);    // the core
            }
        }
        if (playMode && grap.state != 0) {   // the Grapple Beam: a glowing, crackling chain from the muzzle to its tip (a bright core in a soft glow)
            V3 a = GrappleFrom(), b = grap.tip, ab = b - a; double L = std::sqrt(ab.x * ab.x + ab.y * ab.y + ab.z * ab.z);
            if (L > 0.05) {
                int n = std::clamp((int)(L * 3), 6, 90); V3 dn = ab * (1 / L);
                V3 s1 = Norm(cross(dn, std::fabs(dn.y) < 0.9 ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 })), s2 = cross(dn, s1);
                double slack = grap.state == 2 && grap.what == 1 ? 0.0 : 0.05;
                std::vector<V3> pts(n + 1);
                for (int i = 0; i <= n; i++) {
                    double u = (double)i / n, env = std::sin(u * 3.14159265);   // (still at both ends)
                    double w1 = std::sin(u * 21 + animTime * 31) * 0.045 + std::sin(u * 47 - animTime * 53) * 0.02, w2 = std::cos(u * 17 - animTime * 27) * 0.04;
                    pts[i] = a + ab * u + (s1 * w1 + s2 * w2) * (env * (1 + slack * 10));
                }
                auto strip = [&](double width, V3 col) {
                    V3 prevSide{ 0, 1, 0 };
                    std::vector<V3> sides(n + 1);
                    for (int i = 0; i <= n; i++) { V3 d = pts[std::min(i + 1, n)] - pts[std::max(i - 1, 0)]; sides[i] = RibbonSide(0, d, pts[i] - camPos, prevSide); prevSide = sides[i]; }
                    for (int i = 0; i < n; i++) {
                        V3 cq[4] = { pts[i] - camPos - sides[i] * (width * 0.5), pts[i] - camPos + sides[i] * (width * 0.5), pts[i + 1] - camPos - sides[i + 1] * (width * 0.5), pts[i + 1] - camPos + sides[i + 1] * (width * 0.5) };
                        float flick = (float)(0.8 + 0.2 * std::sin(i * 2.3 + animTime * 40));
                        auto vtx = [&](int q) { return PVtx{ { (float)cq[q].x, (float)cq[q].y, (float)cq[q].z }, { (q & 1) ? 1.f : -1.f, 0.f }, { (float)col.x * flick, (float)col.y * flick, (float)col.z * flick, 1 }, { 0, 0, 20, 4 }, { 0, 0, 0 } }; };
                        add.push_back(vtx(0)); add.push_back(vtx(1)); add.push_back(vtx(3)); add.push_back(vtx(0)); add.push_back(vtx(3)); add.push_back(vtx(2));
                    }
                };
                strip(0.26, V3{ 0.12, 0.45, 0.6 });   // the glow
                strip(0.07, V3{ 1.2, 2.4, 2.8 });     // the core
            }
        }
        particleCount = (int)((add.size() + soft.size()) / 6);
        if (add.empty() && soft.empty()) return;
        if (!order.empty()) {   // soft ones: far ones first
            std::sort(order.begin(), order.end());
            std::vector<PVtx> sorted; sorted.reserve(soft.size());
            for (auto& o : order) sorted.insert(sorted.end(), soft.begin() + o.second, soft.begin() + o.second + 6);
            soft.swap(sorted);
        }
        UINT need = (UINT)(add.size() + soft.size());
        if (need > vbParticlesCap) {
            vbParticlesCap = std::max<UINT>(need, vbParticlesCap * 2); vbParticlesCap = std::max<UINT>(vbParticlesCap, 6 * 1024);
            D3D11_BUFFER_DESC d{}; d.ByteWidth = vbParticlesCap * sizeof(PVtx); d.Usage = D3D11_USAGE_DYNAMIC; d.BindFlags = D3D11_BIND_VERTEX_BUFFER; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            vbParticles.Reset(); HR(dev->CreateBuffer(&d, nullptr, &vbParticles));
        }
        D3D11_MAPPED_SUBRESOURCE ms; if (FAILED(ctx->Map(vbParticles.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return;
        memcpy(ms.pData, add.data(), add.size() * sizeof(PVtx)); memcpy((PVtx*)ms.pData + add.size(), soft.data(), soft.size() * sizeof(PVtx));
        ctx->Unmap(vbParticles.Get(), 0);
        // soft edges where particles meet the world: they read a copy of the depth
        ID3D11RenderTargetView* rt = nullptr; ID3D11DepthStencilView* ds = nullptr; ctx->OMGetRenderTargets(1, &rt, &ds);
        bool onCopy = ds && ds == depthCopyDSV.Get();   // water in the picture: drawn against the copy (the world without the water) - it can't be the target and be read at once,
        if (onCopy) ctx->OMSetRenderTargets(1, &rt, depthCopyRODSV.Get());   // so read-only (before: the read came back empty and every particle vanished near water or lava)
        else { ctx->OMSetRenderTargets(1, &rt, nullptr); ctx->CopyResource(depthCopy.Get(), depthTex.Get()); ctx->OMSetRenderTargets(1, &rt, ds); }
        ctx->PSSetShaderResources(2, 1, depthCopySRV.GetAddressOf()); ctx->PSSetShaderResources(3, 1, noiseSRV.GetAddressOf()); ctx->PSSetSamplers(2, 1, sampLinear.GetAddressOf());
        UINT stride = sizeof(PVtx), off = 0; ctx->IASetVertexBuffers(0, 1, vbParticles.GetAddressOf(), &stride, &off); ctx->IASetInputLayout(layoutParticle.Get());
        ctx->VSSetShader(vsParticle.Get(), nullptr, 0); ctx->PSSetShader(psParticle.Get(), nullptr, 0);
        ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->RSSetState(rsNoCull.Get());
        if (!add.empty()) { ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF); ctx->Draw((UINT)add.size(), 0); }
        if (!soft.empty()) { ctx->OMSetBlendState(bsAlpha.Get(), nullptr, 0xFFFFFFFF); ctx->Draw((UINT)soft.size(), (UINT)add.size()); }
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
        ID3D11ShaderResourceView* none2[1] = {}; ctx->PSSetShaderResources(2, 1, none2);
        if (onCopy) ctx->OMSetRenderTargets(1, &rt, ds);
        ctx->IASetInputLayout(layout.Get());
        if (rt) rt->Release(); if (ds) ds->Release();
    }

void App::LightInspector(WorldObject& o) {
        LightSettings& L = o.light; ImGui::SeparatorText("Light");
        int t = (int)L.type; const char* tn[] = { "Point (shines all around)", "Spot (a cone)", "Strip (a glowing tube, neon)" }; Prop("Kind of light"); ImGui::Combo("##lt", &t, tn, 3); L.type = (LightType)t;
        float c[3] = { ((L.color >> 16) & 255) / 255.f, ((L.color >> 8) & 255) / 255.f, (L.color & 255) / 255.f };
        Prop("Colour"); if (ImGui::ColorEdit3("##lc", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel)) L.color = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255);
        Prop("Brightness"); ImGui::SliderFloat("##li", &L.intensity, 0.1f, 10, "%.1f");
        Prop("Reach"); ImGui::SliderFloat("##lr", &L.range, 1, 40, "%.0f blocks");
        if (L.type == LightType::Strip) { Prop("Length"); ImGui::SliderFloat("##llen", &L.length, 0.5f, 32, "%.1f blocks"); Prop("Tilt"); ImGui::SliderFloat("##ltilt", &L.tilt, -90, 90, "%.0f deg"); Hint("It lies along where the object faces (Turn); tilt 90 stands it upright."); }
        Prop("Casts shadows"); ImGui::Checkbox("##lsh", &L.shadows);
        if (L.shadows) Hint("The nearest few lights that cast shadows really do (Options > Graphics: Shadows from lamps).");
        if (L.type == LightType::Spot) { Prop("Cone"); ImGui::SliderFloat("##lcone", &L.cone, 5, 80, "%.0f deg"); Prop("Looks down"); ImGui::SliderFloat("##ltilt", &L.tilt, -90, 90, "%.0f deg"); Hint("It points where the object faces (Turn), tilted down by this."); }
        ImGui::SeparatorText("Over time");
        if (!o.model.empty() && o.model[0] != '@') {
            Prop("Match the glow"); ImGui::Checkbox("##lmg", &L.matchGlow);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Its light follows its model's glow animation: the bulb and the light flicker together.");
        }
        if (!L.matchGlow || o.model.empty()) GlowAnimUI("lga", L.anim);
        Hint("Lights shine on blocks, objects and the HUD's 3D parts (hundreds at once). The bulb is only seen in the editor.");
    }

void App::ParticleInspector(WorldObject& o) {
        ParticleSettings& P = o.particles; ImGui::SeparatorText("Particles");
        Prop("Start from");
        if (ImGui::BeginCombo("##preset", "a preset ...")) { for (auto& n : particlePresets()) if (ImGui::Selectable(n.c_str())) { P = particlePreset(n); emitters.erase(o.id); } ImGui::EndCombo(); }
        auto colour = [&](const char* label, uint32_t& v) { float c[3] = { ((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f };
            Prop(label); ImGui::PushID(label); if (ImGui::ColorEdit3("##c", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel)) v = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); ImGui::PopID(); };
        if (ImGui::CollapsingHeader("Making them", ImGuiTreeNodeFlags_DefaultOpen)) {
            Prop("Per second"); ImGui::SliderFloat("##rate", &P.rate, 0, 500, "%.0f", ImGuiSliderFlags_Logarithmic);
            Prop("Burst of"); ImGui::SliderInt("##burst", &P.burst, 0, 300);
            if (P.burst > 0) { Prop("Burst every"); ImGui::SliderFloat("##be", &P.burstEvery, 0, 10, P.burstEvery <= 0 ? "once" : "%.1f s"); }
            int a = (int)P.area; const char* an[] = { areaName(PArea::Point), areaName(PArea::Sphere), areaName(PArea::Box), areaName(PArea::Disc) };
            Prop("Out of"); ImGui::Combo("##area", &a, an, 4); P.area = (PArea)a;
            if (P.area != PArea::Point) { Prop("Its size"); ImGui::InputScalarN("##asz", ImGuiDataType_Double, &P.areaSize.x, 3, nullptr, nullptr, "%.2f"); }
            Prop("Life"); ImGui::SliderFloat("##life", &P.life, 0.05f, 10, "%.2f s"); Prop("Life varies"); ImGui::SliderFloat("##lifev", &P.lifeVar, 0, 5, "+- %.2f s");
            Prop("Most at once"); ImGui::SliderInt("##max", &P.maxParticles, 10, 10000);
        }
        if (ImGui::CollapsingHeader("Moving", ImGuiTreeNodeFlags_DefaultOpen)) {
            Prop("Direction"); ImGui::InputScalarN("##dir", ImGuiDataType_Double, &P.dir.x, 3, nullptr, nullptr, "%.2f");
            Prop("Spread"); ImGui::SliderFloat("##spread", &P.spread, 0, 180, "%.0f deg");
            Prop("Speed"); ImGui::SliderFloat("##speed", &P.speed, 0, 30, "%.1f blocks/s"); Prop("Speed varies"); ImGui::SliderFloat("##speedv", &P.speedVar, 0, 15, "+- %.1f");
            Prop("Gravity"); ImGui::SliderFloat("##grav", &P.gravity, -30, 10, "%.1f"); Prop("Air drag"); ImGui::SliderFloat("##drag", &P.drag, 0, 5, "%.2f");
            Prop("Sucked in"); ImGui::SliderFloat("##pull", &P.pull, 0, 30, P.pull <= 0 ? "no" : "%.1f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("They appear on the outside of the area (a sphere) and fly into the middle, like energy gathering.");
            Prop("Spin"); ImGui::SliderFloat("##spin", &P.spin, 0, 3, "%.2f turns/s");
            Prop("Hit blocks"); ImGui::Checkbox("##col", &P.collide); if (P.collide) { ImGui::SameLine(); ImGui::Checkbox("bounce", &P.bounce); }
            Prop("Sway"); ImGui::SliderFloat("##wob", &P.wobble, 0, 1, P.wobble <= 0 ? "no" : "%.2f blocks"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("They sway side to side as they go, each its own way (bubbles, wisps, steam).");
            Prop("Only in water"); { bool w = P.stayIn == 1; if (ImGui::Checkbox("##stayin", &w)) P.stayIn = w ? 1 : 0; } if (ImGui::IsItemHovered()) ImGui::SetTooltip("Bubbles: they pop when they reach the surface (or anywhere out of the water).");
        }
        if (ImGui::CollapsingHeader("Electric arc")) {
            Prop("Arcs"); ImGui::Checkbox("##arc", &P.arc); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Jagged bolts from here to a point, new ones many times a second (in the start colour, as bright as Brightness).");
            if (P.arc) {
                Prop("To"); ImGui::InputScalarN("##arcto", ImGuiDataType_Double, &P.arcTo.x, 3, nullptr, nullptr, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Blocks from the emitter (x y z); it turns with the object.");
                Prop("Bolts"); ImGui::SliderInt("##arcn", &P.arcBolts, 1, 6); Prop("Jagged"); ImGui::SliderFloat("##arcj", &P.arcJag, 0, 1, "%.2f");
            }
        }
        if (ImGui::CollapsingHeader("Visor")) {
            Prop("Fogs the visor"); ImGui::SliderFloat("##fogv", &P.fogsVisor, 0, 1, P.fogsVisor <= 0 ? "no" : "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Walking into them (Play mode) fogs the visor up; it clears from the edges after (steam).");
        }
        if (ImGui::CollapsingHeader("Look", ImGuiTreeNodeFlags_DefaultOpen)) {
            int sh = (int)P.shape; const char* sn[(int)PShape::COUNT]; for (int k = 0; k < (int)PShape::COUNT; k++) sn[k] = shapeName((PShape)k);
            Prop("Shape"); ImGui::Combo("##shape", &sh, sn, (int)PShape::COUNT); P.shape = (PShape)sh;
            if (P.shape == PShape::Mist) Hint("Soft mist; with the sun behind you, a rainbow shows in it (best: not glowing).");
            if (P.shape == PShape::Mote) Hint("Tiny specks only seen where light falls on them: sunbeams, lamps (best: not glowing, a box of air to float in).");
            Prop("Glowing"); ImGui::Checkbox("##add", &P.additive); if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: they glow and add light (sparks, fire).\nOff: soft and see-through (smoke, steam).");
            Prop("Size at start"); ImGui::SliderFloat("##s0", &P.size0, 0, 4, "%.2f"); Prop("Size at end"); ImGui::SliderFloat("##s1", &P.size1, 0, 4, "%.2f");
            colour("Colour at start", P.color0); colour("Colour at end", P.color1);
            Prop("See-through start"); ImGui::SliderFloat("##a0", &P.alpha0, 0, 1, "%.2f"); Prop("See-through end"); ImGui::SliderFloat("##a1", &P.alpha1, 0, 1, "%.2f");
            if (P.additive) { Prop("Brightness"); ImGui::SliderFloat("##glow", &P.glow, 0.1f, 10, "%.1f"); }
        }
        if (ImGui::CollapsingHeader("Light")) {
            Prop("Lights things up"); ImGui::Checkbox("##pl", &P.light);
            if (P.light) { Prop("Reach"); ImGui::SliderFloat("##plr", &P.lightRange, 1, 20, "%.0f blocks"); Prop("Brightness"); ImGui::SliderFloat("##pli", &P.lightIntensity, 0.1f, 6, "%.1f"); }
        }
        if (ImGui::Button("Restart it")) emitters.erase(o.id);
        Hint("%d particles on screen in all.", particleCount);
    }

void App::TrackEditorChanges() {   // the editor, once a frame: what changed among the objects (their old and new places go to edChanged)
        edChanged.clear();
        if (playMode) { edObjSig.clear(); return; }
        std::unordered_map<uint32_t, std::pair<uint64_t, V3>> now; now.reserve(objects.size());
        for (const WorldObject& o : objects) {
            uint64_t h = 1469598103934665603ull; auto mix = [&](const void* p, size_t n) { const unsigned char* b = (const unsigned char*)p; for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; } };
            mix(&o.pos, sizeof o.pos); mix(&o.yaw, sizeof o.yaw); mix(&o.pitch, sizeof o.pitch); mix(&o.roll, sizeof o.roll); mix(&o.scale, sizeof o.scale); mix(&o.kind, sizeof o.kind);
            mix(o.model.data(), o.model.size());
            now[o.id] = { h, o.pos };
            auto it = edObjSig.find(o.id);
            if (it == edObjSig.end() || it->second.first != h) {
                double r = 2.5 + 2.0 * std::max(1.0, (double)o.scale);
                edChanged.push_back({ o.pos, r }); if (it != edObjSig.end()) edChanged.push_back({ it->second.second, r });   // (where it is, and where it was)
            }
        }
        for (const auto& kv : edObjSig) if (!now.count(kv.first)) edChanged.push_back({ kv.second.second, 4.5 });   // (removed)
        if (edObjSig.empty() && !now.empty()) edChanged.clear();   // (the first frame: nothing "changed" - everything is simply there)
        edObjSig = std::move(now);
        if (!edChanged.empty()) for (bool& o : cascStaticOk) o = false;   // (the sun's far maps keep what stands still: drawn again)
    }
