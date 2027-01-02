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
        NumberBuffer(sizeof(ClusterCB), cbCluster, clusterNumSRV);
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
                    {   // its free sides: looked at again only when the chunks round it changed
                        const I3 a{ bx.x0, bx.y0, bx.z0 }, b{ bx.x1, bx.y1, bx.z1 }, c0 = chunkOf(a.x - 3, a.y - 3, a.z - 3), c1 = chunkOf(b.x + 3, b.y + 3, b.z + 3); uint64_t sig = 7;
                        for (int y = c0.y; y <= c1.y; y++) for (int z = c0.z; z <= c1.z; z++) for (int x = c0.x; x <= c1.x; x++) { const Chunk* q = world->chunk({ x, y, z }); sig = sig * 1000003u + (q ? q->version + 1 : 0); }
                        if (lampClear.size() > 4096) lampClear.clear(); LampClear& e = lampClear[a];
                        if (e.sig != sig || e.hi.x != b.x || e.hi.y != b.y || e.hi.z != b.z) { e.sig = sig; e.hi = b; e.bits = lampClearSides(a, b, [&](int x, int y, int z) { const BlockId v = world->get(x, y, z); return v != AIR; });
                            e.front = lampView(a, b, [&](int x, int y, int z) { const BlockId v = world->get(x, y, z); if (v == AIR) return false; const BlockDef& bd = world->reg.get(v); return bd.render == Render::Opaque && resolveShape(v, bd) == Shapes::FULL; }, e.eye); }
                        lp.clear = e.bits; if (!one && e.front) { lp.eye = e.eye; lp.nearZ = 0.5f; }   // (not nearer: far away the map would get too coarse; what stands closer is looked for block by block)
                    }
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
            if (t.info[0] == 3) { const ShapeCells sc = shapeCells(Shapes::get().variant(resolveShape(b, d), rotOf(b))); for (int k = 0; k < 16; k++) t.form[k] = sc.w[k]; }   // (light rays go by their real form)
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

int App::BrickFor(const std::string& model) {   // its copy; -1: none yet (the first time it is needed it is begun, BrickStep goes on with it: a new model seen in a mirror a few frames late, not a hitch)
        auto it = brickOf.find(model); if (it != brickOf.end()) { brickUsed[it->second] = animTime; return it->second; }
        if (const BlockModel* bm = models.find(model)) {   // (a model of blocks: quick, all at once)
            constexpr int N = ModelBrick::N; ModelBrick k; k.begin(nullptr);
            for (int z = 0; z < N; z++) for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
                BlockId b = bm->at((int)((x + 0.5) / N * bm->sx), (int)((y + 0.5) / N * bm->sy), (int)((z + 0.5) / N * bm->sz)); if (b == AIR) continue;
                const BlockDef& d = reg.get(b); if (d.render == Render::Air || d.liquid || d.shape != Shape::Cube) continue;
                k.add((x + 0.5) / N, (y + 0.5) / N, (z + 0.5) / N, LayerColor(d.tex[F_PY]));
            }
            return BrickPut(model, k);
        }
        auto mi = meshModels.find(model); if (mi == meshModels.end()) { ModelBrick k; k.begin(nullptr); return BrickPut(model, k); }
        if (noFades || loadingOn) { ModelBrick k; k.begin(&mi->second); k.step(mi->second, 1e9); return BrickPut(model, k); }   // (pictures, and behind the loading screen: now)
        if (brickJobFor.empty()) { brickJobFor = model; brickJob.begin(&mi->second); } return -1;
    }
void App::BrickStep(double ms) {   // the copy being made: a little more of it
        if (brickJobFor.empty()) return; auto mi = meshModels.find(brickJobFor); if (mi == meshModels.end() || brickOf.count(brickJobFor)) { brickJobFor.clear(); return; }
        if (brickJob.tris != mi->second.idx.size() / 3) brickJob.begin(&mi->second);   // (loaded anew meanwhile: from the start)
        if (!brickJob.step(mi->second, ms)) return; const std::string m = brickJobFor; brickJobFor.clear(); BrickPut(m, brickJob);
    }
int App::BrickPut(const std::string& model, const ModelBrick& k) {   // done: into the picture the rays look at
        if (!brickTex) {
            D3D11_TEXTURE3D_DESC d{}; d.Width = 256; d.Height = 256; d.Depth = 32; d.MipLevels = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture3D(&d, nullptr, &brickTex)); HR(dev->CreateShaderResourceView(brickTex.Get(), nullptr, &brickSRV));
        }
        int slot = -1;
        if ((int)brickModel.size() < 64) { slot = (int)brickModel.size(); brickModel.push_back(model); brickUsed.push_back(animTime); }
        else { slot = 0; for (int i = 1; i < 64; i++) if (brickUsed[i] < brickUsed[slot]) slot = i; brickOf.erase(brickModel[slot]); brickModel[slot] = model; brickUsed[slot] = animTime; }
        brickOf[model] = slot; const std::vector<uint8_t> px = k.pixels(); constexpr int N = ModelBrick::N;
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
        BrickStep(0.4);
        struct Near { double dist; int what; size_t i; };   // what: 0 object
        std::vector<Near> nearList;
        auto consider = [&](V3 p, int what, size_t i) { double dist = length(p - camPos); if (dist < 72) nearList.push_back({ dist, what, i }); };
        for (size_t i = 0; i < objects.size(); i++) {
            const WorldObject& o = objects[i];
            if (isZoneKind(o.kind) || o.kind == ObjKind::Light || o.kind == ObjKind::Particles || Gone(o) || IsBuiltin(o.model)) continue;
            if (o.kind == ObjKind::Pickup && playMode && inv.has(o.id)) continue;
            consider(o.pos, 0, i);
        }
        std::sort(nearList.begin(), nearList.end(), [](const Near& a, const Near& b) { return a.dist < b.dist; });
        std::vector<ObjVoxGpu> out;
        for (const Near& n : nearList) {
            if (out.size() >= 48) break;
            if (n.what == 0) { const WorldObject& src = objects[n.i]; WorldObject o = PlacedNow(src);
                VoxObject(out, o); }
        }
        if (!out.empty()) Upload(objVoxBuf.Get(), out.data(), out.size() * sizeof(ObjVoxGpu));
        objVoxCount = (int)out.size();
    }

void App::ResetVoxels() {
        brickOf.clear(); brickJobFor.clear(); brickModel.clear(); brickUsed.clear(); layerColor.clear(); voxIdx.clear(); voxPal.clear(); voxPalDirty = true; for (auto& sl : voxSlots) sl = VoxSlot{}; voxReady = false; }

void App::UpdateVoxels() {
        bool want = wallLights || (settings.rayTracing && ((settings.reflections > 0 && settings.rtReflect) || settings.probes > 0 || LampBlocks() >= 2));   // (lamps without a shadow map step through it)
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
        std::unordered_map<BlockId, float> shineOf; std::map<int, float> score; std::set<int> solidAt;   // height (sixteenths) -> how much shiny floor there is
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
                else if (!settings.reflectWater && (d.render == Render::Opaque || d.render == Render::Cutout)) {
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
                if (s > 0 && (above == AIR || reg.get(above).render != Render::Opaque)) { const int at = (int)std::lround((y + top) * 16); score[at] += s / (1 + hd / 10); if (d.liquid != 1) solidAt.insert(at); }
                break;   // only the topmost thing in this column below you
            }
        }
        float best = 0; int bestH = 0; for (auto& kv : score) if (kv.second > best) { best = kv.second; bestH = kv.first; }
        if (best < 4) return MirrorPlane{};
        double h = bestH / 16.0; if (camPos.y < h + 0.05) return MirrorPlane{};
        floorWater = true; for (int k = bestH - 3; k <= bestH + 3; k++) if (solidAt.count(k)) floorWater = false;   // (a lake and nothing else as high that shines)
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
        if (fx.size() > 110) fx.erase(fx.begin());
        fx.emplace_back(p, (uint32_t)(GetTickCount() + fx.size() * 7919)); fx.back().burstNow(p.burst, at, 0);
    }

void App::UpdateParticles(double dt) {
        // emitters placed in the world (they run in the editor too, so you see what you make)
        std::set<uint32_t> seen;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Particles && o.kind != ObjKind::Beacon) continue;
            seen.insert(o.id);
            auto it = emitters.find(o.id); if (it == emitters.end()) it = emitters.emplace(o.id, ParticleEmitter(o.particles, o.id * 2654435761u)).first;
            it->second.s = o.particles;   // edits show at once
            it->second.pitch = o.pitch; it->second.roll = o.roll; it->second.update(dt, o.kind == ObjKind::Beacon ? LightAt(o) - V3{ 0, 0.35, 0 } : EmitterOrigin(o), o.yaw, world.get(), !SwitchedOff(o));
        }
        for (auto it = emitters.begin(); it != emitters.end();) { if (!seen.count(it->first)) it = emitters.erase(it); else ++it; }
        for (ParticleEmitter& e : fx) e.update(dt, { 0, 0, 0 }, 0, world.get(), false);
        fx.erase(std::remove_if(fx.begin(), fx.end(), [](const ParticleEmitter& e) { return e.ps.empty(); }), fx.end());
   // beam tails (missiles: from the back)
    }

V3 App::LightAt(const WorldObject& o) const {   // where an object's light sits
        if (o.kind == ObjKind::Light) return { o.pos.x, o.pos.y + 0.3, o.pos.z };
        WorldObject at = const_cast<App*>(this)->PlacedNow(o);
        FrameRef f = ModelOf(o); return f ? lightSpot(at, *f) : at.pos + V3{ 0, 0.5, 0 };
    }
bool App::AroundLight(const WorldObject& o) const {   // (drawing a light's shadow map) the thing the light belongs to or sits in - a torch, a brazier, a lantern - doesn't shade it
        if (!lightShadowOwner) return false; if (o.id == lightShadowOwner) return true;
        V3 d = o.pos - lightShadowAt; if (d.x * d.x + d.y * d.y + d.z * d.z > 9) return false;
        FrameRef f = ModelOf(o); if (!f) return false; Box3 b = objectBounds(o, *f); const double g = 0.05; V3 p = lightShadowAt, s = b.hi - b.lo;
        return std::max(s.x, std::max(s.y, s.z)) <= 3 && p.x > b.lo.x - g && p.x < b.hi.x + g && p.y > b.lo.y - g && p.y < b.hi.y + g && p.z > b.lo.z - g && p.z < b.hi.z + g;
    }

void App::CollectLights() {
        struct L { V3 p; double range; V3 col; int type; V3 dir; double cosCone; V3 half; bool objOnly; bool shadow; double dist; bool lamp = false; float nearZ = 0.05f; V3 eye{ 0, 0, 0 }; bool hasEye = false; uint32_t owner = 0; bool own = false; int clear = 0; };   // owner: the object it belongs to (it throws no shadow in its own light); own: a Light object (first in line for a shadow map)   // type 3: a glowing box (half), its shadow view at eye   // lamp: a real lamp block
        std::vector<L> all;
        auto dist = [&](V3 p) { V3 d = p - camPos; return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); };
        auto simple = [&](V3 p, double range, V3 col) { all.push_back({ p, range, col, 0, { 0, -1, 0 }, -1, { 0, 0, 0 }, false, false, dist(p) }); };
        // walls stop every light: one that stays where it is gets a shadow map like the lamps', the rest are checked block by block (the shader)
        auto keep = [&](const WorldObject& o, V3 facing, bool map) { L& l = all.back(); V3 p = openSpot(*world, l.p, facing); if (l.type != 2) { l.p = p; l.dist = dist(p); } l.owner = o.id; l.shadow = map; };
        auto still = [&](const WorldObject& o) { if (!playMode) return true; if (o.kind == ObjKind::Platform) return false; auto it = physRt.find(o.id); return o.phys.mode != 1 || it == physRt.end() || it->second.b.asleep; };
        for (const MechGlow& g : mechFlash) simple(g.at, g.range, g.tint * (double)g.k);   // (a mech's guns)
        std::unordered_map<std::string, const TexMaterial*> litModels;   // the models that give light (their material says so)
        for (auto& kv : materials.set) if (kv.second.givesLight && kv.first.rfind("model:", 0) == 0) litModels[kv.first.substr(6)] = &kv.second;
        for (const WorldObject& o : objects) {
            if (SwitchedOff(o)) continue;
            const bool lit = o.lit && o.kind != ObjKind::Light && o.kind != ObjKind::Particles && !isZoneKind(o.kind) && o.kind != ObjKind::Ambient && !(o.kind == ObjKind::Pickup && playMode && inv.has(o.id));
            if (o.kind == ObjKind::Light || lit) {
                const LightSettings& s = o.light; double k = s.intensity * (s.matchGlow && !o.model.empty() && o.model[0] != '@' ? ObjGlow(o) : glowAt(s.anim, GlowTime(), o.id) * TitleLampOf(o.id));   // (its animation, or its model's glow)
                V3 c = ColorOf(s.color); c = { std::pow(c.x, 2.2) * k, std::pow(c.y, 2.2) * k, std::pow(c.z, 2.2) * k };
                V3 dx, dy, d; turnAxes(o.yaw, o.pitch - s.tilt, o.roll, dx, dy, d);   // (where it points: its own tilt on top of the object's turn)
                V3 p = LightAt(o);
                int type = s.type == LightType::Spot ? 1 : s.type == LightType::Strip ? 2 : 0;
                V3 half = type == 2 ? d * (double)(s.length * 0.5f) : V3{ 0, 0, 0 };
                if (type == 2) c = c * std::max(1.0, std::sqrt((double)s.length) * 0.8);   // a long tube gives more light
                all.push_back({ p, std::max(0.5f, s.range), c, type, d, std::cos(s.cone * 3.14159265358979 / 180), half, false, s.shadows, dist(p) });
                keep(o, lit ? V3{ std::sin(o.yaw * 3.14159265358979 / 180), 0, std::cos(o.yaw * 3.14159265358979 / 180) } : V3{ 0, 0, 0 }, s.shadows && still(o)); all.back().own = o.kind == ObjKind::Light;
            } else if (auto lm = litModels.empty() ? litModels.end() : litModels.find(o.model); lm != litModels.end()) {   // every object of this model gives light
                if (Hid(o.id) || o.kind == ObjKind::Particles || isZoneKind(o.kind) || o.kind == ObjKind::Ambient || (o.kind == ObjKind::Pickup && playMode && inv.has(o.id))) continue;
                const TexMaterial& m = *lm->second; double k = m.lightPower * ObjGlow(o); if (k <= 0.001) continue;   // (its glow animation: the light goes with it)
                V3 c = ColorOf(m.lightColor); WorldObject at = o; at.litAt = { m.lightAt[0], m.lightAt[1], m.lightAt[2] };
                simple(LightAt(at), std::max(0.5f, m.lightReach), V3{ std::pow(c.x, 2.2), std::pow(c.y, 2.2), std::pow(c.z, 2.2) } * k);
                keep(o, { std::sin(o.yaw * 3.14159265358979 / 180), 0, std::cos(o.yaw * 3.14159265358979 / 180) }, m.lightShadows && still(o));
            } else if (!o.model.empty() && o.model[0] != '@' && !Hid(o.id)) {   // a model with an emission map: a light at its middle
                const ModelEmit& me = ModelEmitOf(o.model); if (!me.on) continue;
                TexMaterial m = materials.of(ModelMatKey(o.model)); if (m.lights <= 0 || m.emit <= 0) continue;
                FrameRef f = ModelOf(o); if (!f) continue; Box3 b = objectBounds(o, *f); V3 p = (b.lo + b.hi) * 0.5;
                float ga = ObjGlow(o); if (ga <= 0.001f) continue;   // (its glow animation: the light goes with it)
                simple(p, std::max(1.0f, m.lights), me.col * (double)(m.emit * 1.2f * ga));
                keep(o, { std::sin(o.yaw * 3.14159265358979 / 180), 0, std::cos(o.yaw * 3.14159265358979 / 180) }, still(o));
            } else if (o.kind == ObjKind::Particles && o.particles.light) {
                const ParticleSettings& s = o.particles; double k = s.lightIntensity * flickerAt(Flicker::Candle, animTime * 1.3, o.id);
                V3 c0 = ColorOf(s.color0), c1 = ColorOf(s.color1); V3 c{ std::pow((c0.x + c1.x) / 2, 2.2) * k, std::pow((c0.y + c1.y) / 2, 2.2) * k, std::pow((c0.z + c1.z) / 2, 2.2) * k };
                V3 p = EmitterOrigin(o); p.y += 0.4;
                simple(p, std::max(0.5f, s.lightRange), c); keep(o, { 0, 1, 0 }, true);
            }
        }
        for (const Flash& fl : flashes) simple(fl.pos, fl.range, fl.col * (1 - fl.t / 0.35));
        if (playMode && lightLeft > 0) {   // the Lantern spell: a small sun at his hand (fading out over its last two seconds)
            double f = std::min(1.0, lightLeft / 2.0); V3 lc{ ((lightTint >> 16) & 255) / 255.0, ((lightTint >> 8) & 255) / 255.0, (lightTint & 255) / 255.0 };
            simple(player.feet + V3{ 0, playRules.height * 0.85, 0 }, 10, lc * (2.6 * f));
        }
        if (playMode && bossEnd.on) { auto e = enemyRt.find(bossEnd.id); for (const WorldObject& o : objects) if (o.id == bossEnd.id && e != enemyRt.end()) if (const EnemyDef* d = enemyBook.find(o.enemy.type)) { const float f = -BossFire(e->second, *d), b = f > 1 ? std::max(0.f, 2 - f) : f; if (b > 0.02f) simple(e->second.pos + V3{ 0, 1.1, 0 }, 11, V3{ 1.0, 0.42, 0.12 } * (5.0 * b)); }   // (a boss burning up)
        }
        if (const float g = playMode ? ShrineLight() : 0.f; g > 0.005f) { const uint32_t k = shrineGlowColor; simple(shrineGlowAt + V3{ 0, 0.3, 0 }, 20, V3{ std::pow(((k >> 16) & 255) / 255.0, 2.2), std::pow(((k >> 8) & 255) / 255.0, 2.2), std::pow((k & 255) / 255.0, 2.2) } * (45.0 * g)); }   // (a shrine's burst of light)
        if (playMode && deathGlow > 0.01f) simple(deathGlowAt, 6, V3{ 1.0, 0.72, 0.30 } * (2.6 * deathGlow));   // (the hero's killer carries the light now)
        if (playMode) for (const auto& kv : lumenLights) if (const float b = kv.second.bright(); b > 0.01f) { auto e = enemyRt.find(kv.first); if (e != enemyRt.end()) simple(kv.second.middle(e->second.pos + V3{ 0, 0.5, 0 }) + V3{ 0, 0.25, 0 }, 7, V3{ 1.0, 0.80, 0.46 } * (3.0 * std::sqrt(b))); }   // (a fallen enemy turning into light: it wanders to the hero with the motes)
        { V3 la; if (deathDark) {} else if (playMode && heroLanternOn && game.lantern.light > 0.01f) { const V3 c = ColorOf(game.lantern.color); const double k = game.lantern.light * (1.1 + 1.6 * heroDarkIn) * flickerAt(Flicker::Candle, animTime * 0.7, 5); simple(heroLanternMid, 5.5, V3{ std::pow(c.x, 2.2), std::pow(c.y, 2.2), std::pow(c.z, 2.2) } * k); } else if (DarkLantern(la)) simple(la, 4.5, V3{ 1.0, 0.72, 0.32 } * (2.4 * heroDarkIn)); }   // Wren's lantern in a dark zone: warm gold
        for (const LampProxy& lp : lampProxies) all.push_back({ lp.p, lp.range, lp.col, 0, { 0, -1, 0 }, -1, { 0, 0, 0 }, true, false, dist(lp.p) });
        {   // real lamp blocks, fading out toward their distance (no popping as you walk away)
            double D = std::clamp((double)settings.lampDistance, 16.0, 256.0);
            for (const LampProxy& lp : realLamps) { double dd = dist(lp.p), f = 1 - std::clamp((dd - D * 0.75) / (D * 0.25), 0.0, 1.0); if (f <= 0) continue;
                if (cookLitOn && dd - lp.range > CookLampFar() && CookInArea(lp.p)) continue;   // (the cooked world: its light only reaches where the baked light has taken over)
                if (!loadingOn) {   // (loading: every lamp on, so each one's shadow gets baked - the flicker starts after)
                    if (lp.anim.on()) f *= glowAt(lp.anim, GlowTime(), lp.seed);   // (blinking, pulsing lamp blocks: their light with them)
                    if (!flickers.marks.empty() && lp.half.x <= 0.6 && lp.half.y <= 0.6 && lp.half.z <= 0.6) f *= FlickNow(ifloor(lp.p.x), ifloor(lp.p.y), ifloor(lp.p.z));   // (a marked lamp: flickering - never merged with others, so a single block)
                }   // (dark for a moment: it stays in the list, unlit - so it keeps its baked shadow and never bakes it again when it comes back on)
                bool box = lp.half.x > 0; all.push_back({ lp.p, lp.range, lp.col * (f * f * (3 - 2 * f)), box ? 3 : 0, { 0, -1, 0 }, -1, lp.half, false, LampBlocks() >= 2, dd, true, lp.nearZ, lp.eye, box }); all.back().clear = box ? lp.clear : 0; }
        }
        if (playMode && bladeLit > 0.01f) simple(bladeAt, 9, V3{ 1.0, 0.40, 0.10 } * (3.2 * bladeLit * flickerAt(Flicker::Candle, animTime * 1.6, 3)));   // (the fire along a boss's blade)
        if (sceneLit.on) for (L& l : all) if (l.owner || l.lamp || l.objOnly) { float red = 0; const double k = SceneTorch(l.p, &red), m = std::max({ l.col.x, l.col.y, l.col.z }); l.col = (l.col + (V3{ m, m * 0.055, m * 0.03 } - l.col) * (double)red) * k; }   // (a boss's scene: the room's lights out, then red)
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
                cand.push_back({ i, k, (l.own ? -100000.0 : 0.0) + l.dist - (has ? 6.0 : 0.0) });   // (having one: a little ahead, so two lamps at the same distance don't swap)
            }
            std::sort(cand.begin(), cand.end(), [](const Cand& a, const Cand& b) { return a.prio < b.prio; });
            if ((int)cand.size() > wantShadows) cand.resize(wantShadows);
            std::vector<uint64_t> keys; for (const Cand& c : cand) keys.push_back(c.key);
            if ((int)lshSlots.size() > wantShadows) lshSlots.resize(wantShadows);
            std::vector<int> got = assignLampSlots(lshSlots, keys, uiClock);   // (uiClock: it runs while loading too - the game's clock stands still then)
            for (size_t k = 0; k < cand.size(); k++) slotOf[cand[k].i] = got[k];
            for (const Cand& c : cand) { double f = 1 - std::clamp((all[c.i].dist - D * 0.8) / (D * 0.2), 0.0, 1.0); keepOf[c.i] = (float)(f * f * (3 - 2 * f)); }
        }
        // what moves (its lamps' maps are drawn again each frame): the hero, doors on the move, platforms, debris, tumbling objects, cables
        TrackEditorChanges();   // (the editor: what changed since the frame before)
        lshMovers.clear(); if (titleWorldOn && titleKeeperOk) lshMovers.push_back({ titleKeeperAt.pos + V3{ 0, 0.8, 0 }, 1.3 });   // (the title's keeper breathes)
        if (playMode) {
            if (!paused) {   // whoever breathes: standing still they move too (only a step used to count: their shadows froze the moment he stopped, and an enemy's or an NPC's never followed at all)
                if (mechOn && mechPic.ok) lshMovers.push_back({ mech.feet + V3{ 0, 4.5 * mechDef.scale / 4, 0 }, 5.5 * mechDef.scale / 4 });
                for (const auto& kv : foeMechs) if (kv.second.pic.ok && length(kv.second.m.feet - camPos) < 160) { const double k = MechBig(kv.second.def, kv.second.rig); lshMovers.push_back({ kv.second.m.feet + V3{ 0, 4.5 * k, 0 }, 5.5 * k }); }
                if (bodyReady) lshMovers.push_back({ player.feet + V3{ 0, 0.9, 0 }, 1.3 });
                auto body = [&](V3 at, double tall) { if (length(at - camPos) < 48) lshMovers.push_back({ at + V3{ 0, tall * 0.5, 0 }, tall * 0.75 }); };   // (farther off nobody sees it)
                for (const auto& kv : enemyRt) { const EnemyRt& r = kv.second; if (r.posed && !r.gone && !r.run.hidden && !(r.run.dead && r.run.t > 5)) body(r.pos, std::max(1.0, r.tall)); }
                for (const NpcRt& r : npcRt) if (r.placed && r.posed) body(r.pos + r.off, std::max(1.0, r.tall));
                for (const WorldObject& o : objects) if (o.kind == ObjKind::Dummy) if (auto it = dummyRt.find(o.id); it != dummyRt.end() && it->second.posed) body(it->second.moved ? it->second.pos : o.pos, 1.8);
            }
            for (const Debris& d : debris) lshMovers.push_back({ d.pos, 1.0 });
            for (auto& kv : physRt) if (!kv.second.b.asleep) lshMovers.push_back({ kv.second.b.pos, length(kv.second.b.half) });   // (tumbling objects)
            for (auto& kv : cableSim) if (!kv.second.asleep) { Box3 b = kv.second.bounds(); lshMovers.push_back({ (b.lo + b.hi) * 0.5, length(b.hi - b.lo) * 0.5 + 0.5 }); }   // (swaying cables)
            for (const WorldObject& o : objects) {
                if (o.kind == ObjKind::Platform) { V3 at = o.pos + PlatformOffsets(o)[0]; auto it = platShadowAt.find(o.id); bool moved = it == platShadowAt.end() || length(it->second - at) > 1e-4; platShadowAt[o.id] = at; if (moved) lshMovers.push_back({ at, 4.0 }); }   // (only while it actually moves - a resting elevator used to redraw its lamps every frame)
                else if (o.kind == ObjKind::Contraption) { auto it = turnRun.find(o.id); FrameRef f = ModelOf(o); if (it != turnRun.end() && f) { auto w = turnShadowAt.emplace(o.id, 0.0).first; if (std::fabs(w->second - it->second.a) > 1e-3) lshMovers.push_back({ turnPivot(o, *f), std::sqrt(f->sx * f->sx + f->sy * f->sy + f->sz * f->sz) * o.scale }); w->second = it->second.a; } }
                else if (o.kind == ObjKind::Chest || o.kind == ObjKind::Lever || o.kind == ObjKind::Button || o.kind == ObjKind::Plate) { auto it = useAnim.find(o.id); if (it != useAnim.end()) { float& l = useShadowAt[o.id]; if (l != it->second) lshMovers.push_back({ o.pos, 1.8 }); l = it->second; } }   // (a lid, a handle on its way)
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
            n.waited = slot.waited; n.lastLook = !n.moving && slot.hadMover; if (n.moving && n.baked && !n.changed && slot.valid && mechOn && l.type != 1) { const int every = l.dist > 70 ? 5 : l.dist > 30 ? 3 : 2; if ((frameNo + (uint32_t)sI) % every) n.moving = n.lastLook = false; }   // (mechs reach far into the light of many lamps: these take turns)   // (what moved near it is gone - the ball unmorphed, a crate broke, an enemy died: once more without it)
            planOf[li] = (int)needs.size(); needs.push_back(n);
        }
        std::vector<LshPlan> plan = planLampShadows(needs, faceBudget, loadingOn);
        for (const L& l : all) {
            if ((int)frameLights.size() >= MAXLIGHTS) break; double hl = std::sqrt(l.half.x * l.half.x + l.half.y * l.half.y + l.half.z * l.half.z);
            if (l.dist - l.range - hl > 200) continue;
            V3 r = l.p - camPos; LightGpu g{};
            g.pos[0] = (float)r.x; g.pos[1] = (float)r.y; g.pos[2] = (float)r.z; g.pos[3] = (float)l.range;
            g.col[0] = (float)l.col.x; g.col[1] = (float)l.col.y; g.col[2] = (float)l.col.z; g.col[3] = (float)(l.type + (l.objOnly ? 8 : 0) + ((l.lamp ? l.shadow : !l.objOnly) ? 16 : 0) + (l.lamp && cookLitOn ? 32 : 0) + l.clear * 64);   // 32: the cooked world's lamp (its baked light takes over far away)   // 16: its shadow through the blocks
            g.dir[0] = (float)l.dir.x; g.dir[1] = (float)l.dir.y; g.dir[2] = (float)l.dir.z; g.dir[3] = (float)l.cosCone;
            g.ext[0] = (float)l.half.x; g.ext[1] = (float)l.half.y; g.ext[2] = (float)l.half.z; g.ext[3] = -1;
            V3 eyeR = (l.hasEye ? l.eye : l.p) - camPos;
            if (l.type == 3) { g.dir[0] = (float)eyeR.x; g.dir[1] = (float)eyeR.y; g.dir[2] = (float)eyeR.z; }   // (a glowing box: dir is where its shadow view is)
            size_t li = (size_t)(&l - all.data());
            if (int sI = slotOf[li]; sI >= 0) {   // a shadow map: kept, or drawn (again) this frame if new or something near it moved or changed
                // its blocks are baked once (again only when blocks near it change); what moves near it is added on a copy of that - cheap
                LshSlot& slot = lshSlots[sI]; double reach = l.range + hl; int pi = planOf[li];
                bool render = pi >= 0 && plan[pi].render, redo = pi >= 0 && plan[pi].bake;
                if (pi >= 0) slot.waited = !render && (needs[pi].moving || needs[pi].lastLook) ? slot.waited + 1 : 0;
                if (render) { slot.valid = true; if (redo) slot.staticOk = true; slot.hadMover = needs[pi].moving; }
                if (slot.valid) { g.ext[3] = (float)sI + 0.05f + 0.9f * keepOf[li]; ShadowCaster sc{ l.type == 3 ? eyeR : r, reach, l.type, l.dir, l.cosCone, sI, l.lamp ? l.nearZ : 0.05f, render }; sc.redoStatic = render && redo; sc.owner = l.owner; sc.at = l.p; casters.push_back(sc); }
            }
            frameLights.push_back(g);
        }
        wallLights = false; for (const L& l : all) if (!l.lamp && !l.objOnly) { wallLights = true; break; }
        frameLightCount = (int)frameLights.size(); meshesChanged.clear(); meshesAdded.clear(); meshesEdited.clear();
    }

void App::SetClusterMode(bool clustered, int start, int count) {
        ClusterCB c{ { clustered ? 1.f : 0.f, (float)CLX, (float)CLY, (float)CLZ }, { (float)start, (float)count, CL_NEAR, std::log(CL_FAR / CL_NEAR) } };
        ctx->UpdateSubresource(cbCluster.Get(), 0, nullptr, &c, 0, 0); ctx->PSSetShaderResources(124, 1, clusterNumSRV.GetAddressOf());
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
        static std::vector<PVtx> add, soft, sorted; static std::vector<std::pair<double, size_t>> order; add.clear(); soft.clear(); order.clear();   // (kept: thousands of corners a frame)
        auto push = [&](const ParticleEmitter& e, float dim = 1, float red = 0) {
            const ParticleSettings& s = e.s;
            for (const Particle& p : e.ps) {
                ParticleLook l = lookOf(e, p); l.a *= dim; if (red > 0) { const float mx = std::max({ l.r, l.g, l.b }); l.r += (mx - l.r) * red; l.g += (mx * 0.07f - l.g) * red; l.b += (mx * 0.035f - l.b) * red; } if (l.a <= 0.003f || l.size <= 0.001f) continue;
                V3 r = l.pos - camPos; if (dot(r, camFwdNow) < -(double)l.size * 2) continue;   // (behind the camera)
                float k = s.additive ? s.glow * l.a : 1;
                float col[4] = { l.r * k, l.g * k, l.b * k, s.additive ? 1.f : l.a };
                float streak = (s.shape == PShape::Spark ? 1.f : 0.f) + (s.additive ? 0.f : 2.f);
                std::vector<PVtx>& out = s.additive ? add : soft;
                if (!s.additive) order.push_back({ -(r.x * r.x + r.y * r.y + r.z * r.z), out.size() });
                static const float c[6][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, -1 }, { 1, 1 }, { -1, 1 } };
                for (auto& cc : c) out.push_back({ { (float)r.x, (float)r.y, (float)r.z }, { cc[0], cc[1] }, { col[0], col[1], col[2], col[3] }, { l.size, l.rot, (float)s.shape, streak }, { (float)l.vel.x, (float)l.vel.y, (float)l.vel.z } });
            }
        };
        for (auto& kv : emitters) { float red = 0; const float k = SceneTorch(kv.second.lastOrigin, &red); push(kv.second, k, red); }
        for (auto& e : fx) push(e);
        for (auto& kv : npcFlames) push(kv.second);
        if (playMode) {
            if (shrineGlowT >= 0 && shrineGlowT < 1.8f) {   // a shrine's burst: a ball of light, a pillar up into the sky, a ring running out over the ground
                const float t = shrineGlowT, in = std::min(1.f, t / 0.08f), fall = std::pow(1 - t / 1.8f, 2.5f), run = 1 - std::pow(1 - std::min(1.f, t / 1.1f), 3.f); const uint32_t kc = shrineGlowColor;
                auto ch = [&](int sh) { return (float)std::pow(((kc >> sh) & 255) / 255.0, 2.2); }; const float c3[3] = { ch(16), ch(8), ch(0) };
                static const float c[6][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, -1 }, { 1, 1 }, { -1, 1 } };
                auto quad = [&](V3 mid, V3 a, V3 b, float bright, float white, PShape shape) {   // a, b: half its sides
                    for (auto& cc : c) { const V3 r = mid + a * cc[0] + b * cc[1] - camPos; add.push_back({ { (float)r.x, (float)r.y, (float)r.z }, { cc[0], cc[1] }, { (c3[0] + (1 - c3[0]) * white) * bright, (c3[1] + (1 - c3[1]) * white) * bright, (c3[2] + (1 - c3[2]) * white) * bright, 1 }, { 1, 0, (float)shape, 4 }, { 0, 0, 0 } }); } };
                V3 to = camPos - shrineGlowAt; const double far_ = std::max(0.5, length(to)); to = to * (1 / far_); const V3 up{ 0, 1, 0 }; V3 right = cross(up, to); right = length(right) > 1e-3 ? Norm(right) : V3{ 1, 0, 0 }; const V3 top = cross(to, right);
                const V3 front = shrineGlowAt + to * std::min(1.4, far_ * 0.4);   // (before the shrine itself, or it would hide its own light)
                const double ball = 1.6 + 2.6 * run; quad(front, right * ball, top * ball, 7 * in * fall, 0.5f, PShape::Dot);
                quad(front + V3{ 0, 4.2, 0 }, right * (0.9 * (1 - 0.6 * run)), up * 5.5, 5 * in * fall, 0.35f, PShape::Spark);
                const double wide = 0.6 + 7.5 * run; quad(V3{ shrineGlowAt.x, shrineGlowFloor + 0.22, shrineGlowAt.z }, V3{ wide, 0, 0 }, V3{ 0, 0, wide }, 6 * in * fall, 0.2f, PShape::Ring);
            }
            push(lumenFx);
            for (const Particle& p : lumenFx.ps) {   // (each one: a small bright square in its glow, white first, then gold)
                const V3 r = p.pos - camPos; if (dot(r, camFwdNow) < -1) continue; const float g = std::clamp(p.age * 1.25f, 0.f, 1.f), z = 0.034f * p.size; order.push_back({ -dot(r, r), soft.size() });
                static const float c[6][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, -1 }, { 1, 1 }, { -1, 1 } };
                for (auto& cc : c) soft.push_back({ { (float)r.x, (float)r.y, (float)r.z }, { cc[0], cc[1] }, { 1.9f, 1.8f - 0.75f * g, 1.6f - 1.4f * g, 1.f }, { z, 0, 22, 2 }, { 0, 0, 0 } });
            }
        }
        if (playMode) for (auto& kv : enemyEyesFx) push(kv.second);
        if (playMode) push(bladeFire);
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
        if (playMode && swingTrail.size() > 1) {   // the sword's swing: a smooth curve behind the blade, brightest at the tip and where the blade is now
            const std::vector<SwingPt> s = smoothSwing(swingTrail, 8);
            for (size_t i = 1; i < s.size(); i++) {
                const SwingPt& p = s[i - 1], & q = s[i]; if (p.cut != q.cut) continue; const V3 mid = (p.a + p.b + q.a + q.b) * 0.25 - camPos; order.push_back({ -dot(mid, mid), soft.size() });
                auto vtx = [&](const SwingPt& w, bool tip) { const V3 r = (tip ? w.b : w.a) - camPos; return PVtx{ { (float)r.x, (float)r.y, (float)r.z }, { tip ? 1.f : 0.f, std::clamp(w.age / 0.16f, 0.f, 1.f) }, { 0.86f, 0.9f, 1.f, 0.6f }, { 0, 0, 21, 6 }, { 0, 0, 0 } }; };
                soft.push_back(vtx(p, false)); soft.push_back(vtx(p, true)); soft.push_back(vtx(q, true)); soft.push_back(vtx(p, false)); soft.push_back(vtx(q, true)); soft.push_back(vtx(q, false));
            }
        }
        if (playMode && mechOn) for (const MechTracer& t : mechTracers) {   // a mech's shots, flying: light in the world, so walls, hills and his own cabin hide them
            if (t.beam > 0) {   // a laser: all of it at once, fading
                const float a = std::max(0.f, 1 - t.t / t.beam), r = ((t.color >> 16) & 255) / 255.f, g = ((t.color >> 8) & 255) / 255.f, bl = (t.color & 255) / 255.f; const V3 p0 = t.from - camPos, p1 = t.from + t.dir * t.len - camPos, side = RibbonSide(0, t.dir, (p0 + p1) * 0.5, V3{ 0, 1, 0 });
                auto strip = [&](double w, float kr, float kg, float kb) { const int N = 6; for (int i = 0; i < N; i++) { const V3 q0 = p0 + (p1 - p0) * (i / (double)N), q1 = p0 + (p1 - p0) * ((i + 1) / (double)N); auto vtx = [&](V3 p, int q) { const double wide = std::max(w, length(p) * w * 0.012); p = p + side * (wide * 0.5 * (q ? 1 : -1)); return PVtx{ { (float)p.x, (float)p.y, (float)p.z }, { q ? 1.f : -1.f, 0.f }, { kr * a, kg * a, kb * a, 1 }, { 0, 0, 20, 4 }, { 0, 0, 0 } }; }; add.push_back(vtx(q0, 0)); add.push_back(vtx(q0, 1)); add.push_back(vtx(q1, 1)); add.push_back(vtx(q0, 0)); add.push_back(vtx(q1, 1)); add.push_back(vtx(q1, 0)); } };
                strip(0.9, r * 1.6f, g * 1.6f, bl * 1.6f); strip(0.3, r * 7 + 0.6f, g * 7 + 0.6f, bl * 7 + 0.6f); strip(0.1, 9, 9, 9); continue; }
            const double from = std::max(0.0, t.t * 260.0 - 7), to = std::min(t.len, t.t * 260.0); if (to <= from) continue; const V3 p0 = t.from + t.dir * from - camPos, p1 = t.from + t.dir * to - camPos; const V3 side = RibbonSide(0, t.dir, (p0 + p1) * 0.5, V3{ 0, 1, 0 });
            auto strip = [&](double w, float r, float g, float b) {
                auto vtx = [&](V3 p, double at, int q) { const double wide = std::max(w, length(p) * w * 0.012); p = p + side * (wide * 0.5 * (q ? 1 : -1)); return PVtx{ { (float)p.x, (float)p.y, (float)p.z }, { q ? 1.f : -1.f, 0.f }, { r * (float)at, g * (float)at, b * (float)at, 1 }, { 0, 0, 20, 4 }, { 0, 0, 0 } }; };   // (far away never thinner than a pixel or so; fading toward its tail)
                add.push_back(vtx(p0, 0.25, 0)); add.push_back(vtx(p0, 0.25, 1)); add.push_back(vtx(p1, 1, 1)); add.push_back(vtx(p0, 0.25, 0)); add.push_back(vtx(p1, 1, 1)); add.push_back(vtx(p1, 1, 0)); };
            const double k = t.heavy ? 2.2 : 1; strip(0.42 * k, 1.6f, 0.55f, 0.12f); strip(0.12 * k, 7.f, 4.6f, 2.f);
        }
        if (playMode && mechOn) for (const MechShell& s : mechShells) {   // (shells: shorter and thicker, glowing at the front)
            const double tail = std::min(s.gone, 5.0); const V3 p0 = s.at - s.dir * tail - camPos, p1 = s.at - camPos, side = RibbonSide(0, s.dir, (p0 + p1) * 0.5, V3{ 0, 1, 0 });
            auto strip = [&](double w, float r, float g, float b) { auto vtx = [&](V3 p, double at, int q) { const double wide = std::max(w, length(p) * w * 0.012); p = p + side * (wide * 0.5 * (q ? 1 : -1)); return PVtx{ { (float)p.x, (float)p.y, (float)p.z }, { q ? 1.f : -1.f, 0.f }, { r * (float)at, g * (float)at, b * (float)at, 1 }, { 0, 0, 20, 4 }, { 0, 0, 0 } }; };
                add.push_back(vtx(p0, 0.1, 0)); add.push_back(vtx(p0, 0.1, 1)); add.push_back(vtx(p1, 1, 1)); add.push_back(vtx(p0, 0.1, 0)); add.push_back(vtx(p1, 1, 1)); add.push_back(vtx(p1, 1, 0)); };
            strip(1.3, 1.8f, 0.6f, 0.14f); strip(0.45, 8.f, 5.f, 2.2f);
        }
        particleCount = (int)((add.size() + soft.size()) / 6);
        if (add.empty() && soft.empty()) return;
        if (!order.empty()) {   // soft ones: far ones first
            std::sort(order.begin(), order.end());
            sorted.clear(); sorted.reserve(soft.size());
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

void App::GivesLightInspector(WorldObject& o) {   // any object can be a light source: a torch, a lantern, a window
        if (o.kind == ObjKind::Light || o.kind == ObjKind::Particles || isZoneKind(o.kind) || o.kind == ObjKind::Ambient || o.kind == ObjKind::Spot) return;
        Prop("Gives light"); if (ImGui::Checkbox("##lit", &o.lit) && o.lit) o.light.shadows = true;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("This object is a light source: it lights the blocks, objects and people around it.");
        if (!o.lit) { if (materials.of(ModelMatKey(o.model)).givesLight) Hint("Its model already gives light (Material, \"Gives light\"). Tick this for a light of its own instead."); return; }
        LightInspector(o);
        Prop("Where it shines from"); ImGui::PushID("litat"); ImGui::InputScalarN("##v", ImGuiDataType_Double, &o.litAt.x, 3, nullptr, nullptr, "%.2f"); ImGui::PopID();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("0, 0, 0 is the middle of the object. Blocks to its right, up, and to its front (a torch: a little up, to its flame).");
        if (!o.model.empty() && ImGui::SmallButton("The same for every one of this model")) {
            int n = 0; for (WorldObject& q : objects) if (q.id != o.id && q.model == o.model && q.kind == o.kind) { q.lit = true; q.light = o.light; q.litAt = o.litAt; n++; }
            Toast(n ? std::to_string(n) + " more light up the same way" : std::string("It is the only one in this world"));
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Every object in this world with the model \"%s\" gets this light.", o.model.c_str());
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
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Objects and people throw shadows in its light, and thin walls, fences and stairs stop it too.\nWithout it only whole blocks do. The nearest few such lights really do (Options > Graphics: Shadows from lamps).");
        if (L.type == LightType::Spot) { Prop("Cone"); ImGui::SliderFloat("##lcone", &L.cone, 5, 80, "%.0f deg"); Prop("Looks down"); ImGui::SliderFloat("##ltilt", &L.tilt, -90, 90, "%.0f deg"); Hint("It points where the object faces (Turn), tilted down by this."); }
        ImGui::SeparatorText("Over time");
        if (!o.model.empty() && o.model[0] != '@') {
            Prop("Match the glow"); ImGui::Checkbox("##lmg", &L.matchGlow);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Its light follows its model's glow animation: the bulb and the light flicker together.");
        }
        if (!L.matchGlow || o.model.empty()) GlowAnimUI("lga", L.anim);
        Hint(o.kind == ObjKind::Light ? "Lights shine on blocks, objects and the HUD's 3D parts (hundreds at once), and walls stop them. The bulb is only seen in the editor." : "Walls stop it, and it is off while an event switches the object off.");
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

V3 App::RibbonSide(int facing, V3 d, V3 view, V3 prev) {
        auto nrm = [&](V3 v) { double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return l > 1e-9 ? v * (1 / l) : prev; };
        double dl = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); if (dl < 1e-9) return prev; d = d * (1 / dl);
        if (facing == 1) { V3 up{ 0, 1, 0 }; return nrm(up - d * d.y); }
        if (facing == 2) return nrm(cross({ 0, 1, 0 }, d));
        return nrm(cross(view, d));
    }
