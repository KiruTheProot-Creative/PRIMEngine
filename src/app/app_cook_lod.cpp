// app_menus.cpp : part of App (app.h)
#include "app.h"










void App::StyledText(ImDrawList* dl, ImFont* font, float size, ImVec2 at, ImU32 col, const char* b, const char* e, const TextLook& lk) {
        float bw = std::max(0.f, lk.weight) * size * 0.045f, ow = std::max(0.f, lk.outline) * size * 0.14f;
        float alpha = ((col >> IM_COL32_A_SHIFT) & 255) / 255.f; if (alpha <= 0.002f) return;
        auto stampAlpha = [&](int n) { return n <= 1 ? alpha : 1.f - std::pow(1.f - std::min(alpha, 0.999f), 1.f / std::max(1.f, n * 0.35f)); };   // many stamps add up to about one
        if (ow > 0.2f) {   // the outline: rings out to the letters' thickness + the outline's width
            float R = bw + ow; int rings = std::max(1, (int)std::ceil(R / 1.25f)), dirs = std::clamp((int)(R * 4), 8, 32);
            ImU32 oc = (lk.outlineColor & 0xFF) << 16 | (lk.outlineColor & 0xFF00) | (lk.outlineColor >> 16 & 0xFF); float oa = stampAlpha(rings * dirs / 4);
            ImU32 c = oc | ((ImU32)std::clamp((int)(oa * 255), 0, 255) << IM_COL32_A_SHIFT);
            for (int r = 1; r <= rings; r++) { float rad = R * r / rings; for (int d = 0; d < dirs; d++) { float an = 6.2831853f * (d + 0.5f * (r & 1)) / dirs; dl->AddText(font, size, ImVec2(at.x + std::cos(an) * rad, at.y + std::sin(an) * rad), c, b, e); } }
        }
        if (bw > 0.15f) {   // thicker: the letter a little around itself
            int dirs = std::clamp((int)(bw * 6), 8, 24); float sa = stampAlpha(dirs / 2 + 1); ImU32 c = (col & ~IM_COL32_A_MASK) | ((ImU32)std::clamp((int)(sa * 255), 0, 255) << IM_COL32_A_SHIFT);
            for (float rad : { bw, bw * 0.5f }) for (int d = 0; d < dirs; d++) { float an = 6.2831853f * d / dirs; dl->AddText(font, size, ImVec2(at.x + std::cos(an) * rad, at.y + std::sin(an) * rad), c, b, e); }
            dl->AddText(font, size, at, c, b, e);
        } else dl->AddText(font, size, at, col, b, e);
    }

void App::TextInStyled(ImDrawList* dl, ImFont* font, const std::string& s, float size, ImVec2 a, ImVec2 b, int align, ImU32 col, const TextLook& lk) {
        if (lk.weight <= 0 && lk.outline <= 0) { TextIn(dl, font, s, size, a, b, align, col); return; }
        ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, s.c_str());
        float x = align == 0 ? a.x : align == 2 ? b.x - ts.x : (a.x + b.x - ts.x) * 0.5f; StyledText(dl, font, size, ImVec2(x, (a.y + b.y - ts.y) * 0.5f), col, s.c_str(), s.c_str() + s.size(), lk);
    }

void App::TextIn(ImDrawList* dl, ImFont* font, const std::string& s, float size, ImVec2 a, ImVec2 b, int align, ImU32 col) {
        ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, s.c_str());
        float x = align == 0 ? a.x : align == 2 ? b.x - ts.x : (a.x + b.x - ts.x) * 0.5f; dl->AddText(font, size, ImVec2(x, (a.y + b.y - ts.y) * 0.5f), col, s.c_str());
    }















ID3D11ShaderResourceView* App::PictureAt(const std::string& file, double t, bool loop, int* w, int* h) {
        if (file.empty()) return nullptr;
        PicTex& p = pics[file];
        if (p.tex.empty() && p.failed && uiClock - p.failedAt > 3) p.failed = false;   // (missing: looked for again every few seconds - a picture put in the folder later shows up)
        if (p.tex.empty() && !p.failed) {
            std::string err; media::init();
            if (!media::loadPicture(PicturesDir() + "/" + file, p.f, err)) { if (!p.told) Toast(err); p.told = true; p.failed = true; p.failedAt = uiClock; return nullptr; }
            for (auto& fr : p.f.rgba) {
                D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)p.f.w; d.Height = (UINT)p.f.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                D3D11_SUBRESOURCE_DATA sd{ fr.data(), (UINT)p.f.w * 4, 0 }; ComPtr<ID3D11Texture2D> tx; ComPtr<ID3D11ShaderResourceView> sv;
                if (FAILED(dev->CreateTexture2D(&d, &sd, &tx)) || FAILED(dev->CreateShaderResourceView(tx.Get(), nullptr, &sv))) break;
                p.tex.push_back(sv);
            }
            p.f.rgba.clear(); p.f.rgba.shrink_to_fit();   // (on the graphics card now)
            if (p.tex.empty()) { p.failed = true; return nullptr; }
        }
        if (p.tex.empty()) return nullptr;
        if (w) *w = p.f.w; if (h) *h = p.f.h;
        return p.tex[std::clamp(p.f.at(t, loop), 0, (int)p.tex.size() - 1)].Get();
    }

ID3D11ShaderResourceView* App::VideoAt(const std::string& file, double t, bool loop, int* w, int* h) {
        if (file.empty()) return nullptr;
        auto& up = vids[file]; if (!up) up = std::make_unique<VidTex>(); VidTex& v = *up;
        if (v.failed) return nullptr;
        if (v.srv && t < v.lastT - 0.25) { v.v.close(); v.tex.Reset(); v.srv.Reset(); }   // shown again from the start
        if (!v.srv) {
            std::string err; if (!v.v.open(PicturesDir() + "/" + file, err)) { v.failed = true; Toast(err); return nullptr; }
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)v.v.w; d.Height = (UINT)v.v.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
            d.Usage = D3D11_USAGE_DYNAMIC; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            if (FAILED(dev->CreateTexture2D(&d, nullptr, &v.tex)) || FAILED(dev->CreateShaderResourceView(v.tex.Get(), nullptr, &v.srv))) { v.failed = true; return nullptr; }
            v.v.frameAt(0, loop);
        } else v.v.frameAt(t, loop);
        v.lastT = t;
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(v.tex.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            for (int y = 0; y < v.v.h; y++) std::memcpy((uint8_t*)m.pData + (size_t)y * m.RowPitch, &v.v.rgba[(size_t)y * v.v.w * 4], (size_t)v.v.w * 4);
            ctx->Unmap(v.tex.Get(), 0);
        }
        *w = v.v.w; *h = v.v.h; return v.srv.Get();
    }




void App::FitRect(int iw, int ih, int W, int H, int fit, float* r) {
        r[0] = 0; r[1] = 0; r[2] = 1; r[3] = 1; if (fit == 2 || iw <= 0 || ih <= 0) return;
        float sa = (float)W / H, ia = (float)iw / ih; float sx = 1, sy = 1;
        if ((fit == 0) == (ia > sa)) sx = ia / sa; else sy = sa / ia;
        r[0] = 0.5f - sx * 0.5f; r[2] = 0.5f + sx * 0.5f; r[1] = 0.5f - sy * 0.5f; r[3] = 0.5f + sy * 0.5f;
    }







uint32_t App::BlockMapColor(BlockId v) const {
        const BlockDef& d = reg.get(v); int l = d.tex[2]; uint32_t c = l >= 0 && l < (int)layerAvg.size() ? layerAvg[l] : 0x808080;
        if (d.liquid == 1) c = 0x3A6EB0; else if (d.liquid == 2) c = 0xE0601C;
        return c;
    }

void App::BuildCookMap() {   // the map picture: every block column from above (or one height, with the rooms found)
        if (!world) return;
        cookMapDirty = false;
        std::vector<uint32_t> img((size_t)COOKMAP * COOKMAP, 0xFF181410);
        std::vector<int> top((size_t)COOKMAP * COOKMAP, INT_MIN);
        int cy0 = floorDiv(cookLayerView ? cookLayer : cookY0 - 64, CS), cy1 = floorDiv(cookLayerView ? cookLayer : cookY1 + 64, CS);
        for (int cz = floorDiv(cookMapZ0, CS); cz <= floorDiv(cookMapZ0 + COOKMAP - 1, CS); cz++)
            for (int cx = floorDiv(cookMapX0, CS); cx <= floorDiv(cookMapX0 + COOKMAP - 1, CS); cx++)
                for (int cy = cy1; cy >= cy0; cy--) {
                    const Chunk* ch = world->chunk({ cx, cy, cz }); if (!ch) continue;
                    for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
                        int mx = cx * CS + lx - cookMapX0, mz = cz * CS + lz - cookMapZ0; if (mx < 0 || mz < 0 || mx >= COOKMAP || mz >= COOKMAP) continue;
                        size_t pi = (size_t)mz * COOKMAP + mx;
                        if (cookLayerView) {
                            int wy = cookLayer; if (floorDiv(wy, CS) != cy) continue;
                            BlockId v = ch->get(lx, floorMod(wy, CS), lz);
                            uint32_t c = v == AIR ? 0x101010 : (BlockMapColor(v) >> 1) & 0x7F7F7F;
                            if (cookHave) { int rid = cookRes.roomAt(cx * CS + lx, wy, cz * CS + lz); if (rid) c = RoomColor(rid, cookRes.rooms[rid - 1].outside); if (rid && cookRes.rooms[rid - 1].outside) c = (c >> 1) & 0x7F7F7F; }
                            img[pi] = 0xFF000000 | ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); continue;
                        }
                        if (top[pi] != INT_MIN) continue;
                        for (int ly = CS - 1; ly >= 0; ly--) {
                            BlockId v = ch->get(lx, ly, lz); if (v == AIR) continue;
                            int wy = cy * CS + ly; top[pi] = wy;
                            uint32_t c = BlockMapColor(v); float k = std::clamp(0.55f + (wy - cookY0) / std::max(1.f, (float)(cookY1 - cookY0)) * 0.6f, 0.35f, 1.15f);
                            int r = std::min(255, (int)(((c >> 16) & 255) * k)), g = std::min(255, (int)(((c >> 8) & 255) * k)), b = std::min(255, (int)((c & 255) * k));
                            img[pi] = 0xFF000000 | (b << 16) | (g << 8) | r; break;
                        }
                    }
                }
        if (!cookTex) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = COOKMAP; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture2D(&d, nullptr, &cookTex)); HR(dev->CreateShaderResourceView(cookTex.Get(), nullptr, &cookSRV));
        }
        ctx->UpdateSubresource(cookTex.Get(), 0, nullptr, img.data(), COOKMAP * 4, 0);
    }

std::vector<CookDoor> App::CookDoors() const {   // the doors' openings (blocks)
        std::vector<CookDoor> v;
        for (const WorldObject& o : objects) if (o.kind == ObjKind::Door) {
            double a = o.yaw * 3.14159265 / 180, c = std::fabs(std::cos(a)), sn = std::fabs(std::sin(a));
            double hx = c * o.door.w * 0.5 + sn * 0.5, hz = sn * o.door.w * 0.5 + c * 0.5;
            CookDoor d; d.name = o.name; d.obj = o.id;
            d.lo = { (int)std::floor(o.pos.x - hx + 0.01), (int)std::floor(o.pos.y + 0.01), (int)std::floor(o.pos.z - hz + 0.01) };
            d.hi = { (int)std::floor(o.pos.x + hx - 0.01), (int)std::floor(o.pos.y + o.door.h - 0.01), (int)std::floor(o.pos.z + hz - 0.01) };
            v.push_back(d);
        }
        return v;
    }

void App::TestCook() {
        if (!world || cookSel[2] < cookSel[0]) { cookMsg = "Pick the chunks to cook first (drag on the map)."; return; }
        FinishProbeBake(false);
        cookArea.cx0 = cookSel[0]; cookArea.cz0 = cookSel[1]; cookArea.cx1 = cookSel[2]; cookArea.cz1 = cookSel[3]; cookArea.y0 = cookY0; cookArea.y1 = cookY1;
        auto t0 = std::chrono::steady_clock::now();
        cookRes = findRooms(*world, cookArea, CookDoors(), info.zones);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        if (cookRes.rooms.empty()) { cookMsg = "Too big to cook at once (or nothing there): pick fewer chunks or a smaller height range."; cookHave = false; cookUse = false; return; }
        cookHave = true; cookMapDirty = true; cookLayerView = true;
        int outsideN = 0, pockets = 0; for (const CookRoom& r : cookRes.rooms) { outsideN += r.outside; pockets += r.pocket(); }
        char b[256]; std::snprintf(b, sizeof b, "Found %d rooms%s, %d portals (doors / open zone edges), %d tiny gaps left out. (%.0f ms)", cookRes.count(false), outsideN ? " and the outside" : "", (int)cookRes.portals.size(), pockets, ms);
        cookMsg = b;
        if (!projectDir.empty()) { std::error_code ec; fs::create_directories(fs::u8path(projectDir + "/cook"), ec); saveCookRooms(projectDir + "/cook/rooms.txt", cookArea, cookRes); }
        cookChunkRooms = chunkRooms(cookRes);
        {   // the lamps' light, baked into the air
            auto t1 = std::chrono::steady_clock::now();
            std::vector<CookLamp> lamps;
            for (const LampProxy& lp : RealLampLights({ cookArea.cx0 - 2, floorDiv(cookArea.y0, CS) - 2, cookArea.cz0 - 2 }, { cookArea.cx1 + 2, floorDiv(cookArea.y1 - 1, CS) + 2, cookArea.cz1 + 2 }, false))
                lamps.push_back({ lp.p, lp.half, lp.range, lp.col });
            CookLit L = bakeLight(*world, cookArea, lamps, (int)std::max(1u, std::thread::hardware_concurrency()));
            UploadCookLight(L);
            double lms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
            char lb[160];
            if (cookLitHave) std::snprintf(lb, sizeof lb, "\nBaked the light of %zu lamps (%.0f ms).", lamps.size(), lms);
            else std::snprintf(lb, sizeof lb, "\nNo baked light: the area is too big for it (pick fewer chunks or heights).");
            cookMsg += lb;
        }
        cookUse = true;
        StartProbeBake();
    }

void App::HizBuild(const XMMATRIX& vp) {   // (right after the depth of everything solid; the depth must not be bound as a target)
        if (!psHiZ) return;
        if (!hizTex) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = HIZW; d.Height = HIZH; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R32_FLOAT; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET;
            HR(dev->CreateTexture2D(&d, nullptr, &hizTex)); HR(dev->CreateRenderTargetView(hizTex.Get(), nullptr, &hizRTV));
            d.BindFlags = 0; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            for (int k = 0; k < 3; k++) HR(dev->CreateTexture2D(&d, nullptr, &hizStage[k]));
            hizCpu.assign(HIZW * HIZH, 1.f);
        }
        ctx->OMSetRenderTargets(1, hizRTV.GetAddressOf(), nullptr);
        D3D11_VIEWPORT hv{ 0, 0, (float)HIZW, (float)HIZH, 0, 1 }; ctx->RSSetViewports(1, &hv);
        ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->RSSetState(rsNoCull.Get()); ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psHiZ.Get(), nullptr, 0);
        ctx->PSSetShaderResources(2, 1, depthSRV.GetAddressOf());
        ctx->Draw(3, 0);
        { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(2, 1, &n1); }
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        ctx->CopyResource(hizStage[hizCur].Get(), hizTex.Get());
        XMStoreFloat4x4(&hizMeta[hizCur].vp, vp); hizMeta[hizCur].cam = camPos; hizMeta[hizCur].live = true;
        hizCur = (hizCur + 1) % 3;
        HizMeta& old = hizMeta[hizCur];   // the oldest: ready by now, usually
        if (old.live) {
            D3D11_MAPPED_SUBRESOURCE m;
            if (ctx->Map(hizStage[hizCur].Get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m) == S_OK) {
                for (int y = 0; y < HIZH; y++) std::memcpy(&hizCpu[(size_t)y * HIZW], (const uint8_t*)m.pData + (size_t)y * m.RowPitch, HIZW * 4);
                ctx->Unmap(hizStage[hizCur].Get(), 0);
                hizVP = old.vp; hizCam = old.cam; hizHave = true; old.live = false;
            }
        }
    }

bool App::HizVisible(V3 lo, V3 hi) const {   // (world positions) could any of this box show?
        V3 mv = camPos - hizCam; double moved = std::sqrt(mv.x * mv.x + mv.y * mv.y + mv.z * mv.z);
        if (moved > 6) return true;   // (a jump: that depth says nothing about here)
        double g = moved * 1.5 + 0.5; lo = lo - V3{ g, g, g }; hi = hi + V3{ g, g, g };   // (what moving a little could have uncovered)
        if (hizCam.x > lo.x && hizCam.x < hi.x && hizCam.y > lo.y && hizCam.y < hi.y && hizCam.z > lo.z && hizCam.z < hi.z) return true;
        const float* M = &hizVP._11; float zmin = 1, x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (int k = 0; k < 8; k++) {
            float x = (float)((k & 1 ? hi.x : lo.x) - hizCam.x), y = (float)((k & 2 ? hi.y : lo.y) - hizCam.y), z = (float)((k & 4 ? hi.z : lo.z) - hizCam.z);
            float cx = x * M[0] + y * M[4] + z * M[8] + M[12], cy = x * M[1] + y * M[5] + z * M[9] + M[13], cz = x * M[2] + y * M[6] + z * M[10] + M[14], cw = x * M[3] + y * M[7] + z * M[11] + M[15];
            if (cw <= 0.05f) return true;
            float nx = cx / cw, ny = cy / cw; if (nx < -1 || nx > 1 || ny < -1 || ny > 1) return true;   // (partly off that frame's screen: it may be on this one's)
            zmin = std::min(zmin, cz / cw); x0 = std::min(x0, nx); x1 = std::max(x1, nx); y0 = std::min(y0, ny); y1 = std::max(y1, ny);
        }
        int tx0 = std::clamp((int)std::floor((x0 * 0.5f + 0.5f) * HIZW), 0, HIZW - 1), tx1 = std::clamp((int)std::floor((x1 * 0.5f + 0.5f) * HIZW), 0, HIZW - 1);
        int ty0 = std::clamp((int)std::floor((0.5f - y1 * 0.5f) * HIZH), 0, HIZH - 1), ty1 = std::clamp((int)std::floor((0.5f - y0 * 0.5f) * HIZH), 0, HIZH - 1);
        if ((tx1 - tx0 + 1) * (ty1 - ty0 + 1) > 4000) return true;
        for (int ty = ty0; ty <= ty1; ty++) for (int tx = tx0; tx <= tx1; tx++) if (hizCpu[(size_t)ty * HIZW + tx] >= zmin) return true;
        return false;
    }

void App::HizCull() {   // this frame: the chunks and far copies that are hidden
        hizHiddenChunks.clear(); hizHidden = 0;
        if (!settings.hideHidden || !hizHave || cookBake.on || !world) return;
        I3 cc = chunkOf(ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z));
        for (auto& kv : gpu) {
            I3 c = kv.first; if (std::abs(c.x - cc.x) <= 1 && std::abs(c.y - cc.y) <= 1 && std::abs(c.z - cc.z) <= 1) continue;
            V3 lo{ c.x * (double)CS, c.y * (double)CS, c.z * (double)CS };
            if (!HizVisible(lo, lo + V3{ (double)CS, (double)CS, (double)CS })) { hizHiddenChunks.insert(c); hizHidden++; }
        }
        size_t before = lodDraw.size();
        lodDraw.erase(std::remove_if(lodDraw.begin(), lodDraw.end(), [&](const LodDraw& d) {
            double sz = (double)(CS << d.k); V3 lo{ d.g.x * sz, d.g.y * sz, d.g.z * sz }; return !HizVisible(lo, lo + V3{ sz, sz, sz }); }), lodDraw.end());
        hizHidden += (int)(before - lodDraw.size());
    }

void App::LodClear() {
        for (int k = 0; k < 4; k++) for (auto& kv : lodGroups[k]) InstFree(kv.second.inst);
        lodSum.clear(); lodGenMemo.clear(); for (int k = 0; k < 4; k++) { lodGroups[k].clear(); lodDirty[k].clear(); lodWaitOn[k].clear(); lodBuildBusy[k].clear(); } lodBuildScanAt = { INT_MIN, 0, 0 }; lodTodo.clear(); lodTodoPos = 0; lodTodoAt = { INT_MIN, 0, 0 };
        lodEpoch++; lodSumBusy.clear(); lodResults.clear(); if (lodWorkers) lodWorkers->drop(); lodSelRun = false;   // (what the workers still finish is from before: dropped by its era)
        if (gpu.empty()) InstReset();   // (nothing left: start the list over)
        lodQueue.clear(); lodQueuePos = 0; lodQueueAt = { INT_MIN, 0, 0 }; lodQueueR = -1; lodDraw.clear(); lodCovered.clear(); lodCleanAt = { INT_MIN, 0, 0 }; lodRoundMoved = false; lodPending.clear(); lodCleaning = false; lodCleanBucket = 0; lodSelGen++; lodSelForce = true;
    }

void App::LodSetSummary(I3 c, std::shared_ptr<const LodSummary> sm) {
        auto it = lodSum.find(c);
        if (it != lodSum.end() && (it->second == sm || it->second->sameAs(*sm))) return;
        lodSum[c] = std::move(sm);
        const I3 cc = lodQueueAt; const int R = LodReach();
        for (int k = 1; k <= lodK; k++) {   // the groups it is in, and those whose border it is in (each once; not the ones past their level's band: UpdateLod would only take them off the list again)
            const int sz = 1 << k; const double band = (k < lodK ? (double)(settings.renderDistance << k) : (double)R) + 4.0 * sz;
            for (int gz = floorDiv(c.z - 1, sz); gz <= floorDiv(c.z + 1, sz); gz++) for (int gx = floorDiv(c.x - 1, sz); gx <= floorDiv(c.x + 1, sz); gx++) {
                double x = (gx + 0.5) * sz - cc.x, z = (gz + 0.5) * sz - cc.z; const bool out = x * x + z * z > band * band;
                for (int gy = floorDiv(c.y - 1, sz); gy <= floorDiv(c.y + 1, sz); gy++) if (!out || lodGroups[k].count({ gx, gy, gz })) lodDirty[k].insert({ gx, gy, gz });
            }
        }
    }

void App::LodTake(LodResult& r) {   // a far group's mesh, done: shown from now on
        auto li = lodGroups[r.k].try_emplace(r.c); LodGroup& lg = li.first->second;
        if (li.second) { lg.inst = InstAlloc(); double gs = (double)(CS << r.k); InstSet(lg.inst, r.c.x * gs, r.c.y * gs, r.c.z * gs); }
        UploadBlocks(r.mesh, r.sort, lg.vb, lg.ib, lg.n, lg.ix); lg.sort = r.sort; lg.built = true; lodSelGen++;
    }

void App::UpdateLod() {   // each frame: boil down far chunks and build far groups (a few milliseconds at most)
        int want = world ? std::clamp(settings.distantDetail, 0, 3) : 0;
        if (want != lodK) { LodClear(); lodK = want; }
        if (!lodK || !world) return;
        if (!lodTmp) lodTmp = std::make_unique<Chunk>();
        auto t0 = std::chrono::steady_clock::now();
        auto ms = [&]() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
        const V3 eye = player.eye();   // (where the camera is now - as RenderWorld will put it: camPos is only the last drawn frame's,
        I3 cc = chunkOf(ifloor(eye.x), ifloor(eye.y), ifloor(eye.z)); int R = LodReach(), V = LodVert();   //  stale on the loading screen after a jump)
        if (!lodWorkers) { lodWorkers = std::make_unique<LodWorkers>(reg); lodWorkers->start(std::clamp((int)std::thread::hardware_concurrency() / 4, 1, 3)); }
        CpuMark("far copies: taking in finished ones");
        {   // what the background finished: summaries in (marking their groups to build), far groups' meshes uploaded (a little each frame)
            lodWorkers->collect(lodResults);
            double takeMs = loadingOn ? 60 : std::min(1.5, BgLimit(3.0));
            size_t i = 0;
            for (; i < lodResults.size(); i++) {
                LodResult& r = lodResults[i];
                if (r.epoch != lodEpoch) continue;   // (from before a reset)
                if (r.type == 0) { if (lodSumBusy.erase(r.c)) LodSetSummary(r.c, std::make_shared<const LodSummary>(std::move(r.sum))); continue; }
                if (ms() >= takeMs) break;   // (uploading takes the time: the rest next frame)
                if (!lodBuildBusy[r.k].erase(r.c)) continue;
                LodTake(r);
            }
            lodResults.erase(lodResults.begin(), lodResults.begin() + i);
        }
        CpuMark("far copies: what came into reach, forgetting what is far behind");
        if (lodQueueR != R) {   // the offsets around you, nearest first: made once (not again every time you move a chunk - that was a long stutter)
            lodQueue.clear(); lodQueueR = R; lodQueuePos = 0;
            for (int dz = -R - 1; dz <= R + 1; dz++) for (int dx = -R - 1; dx <= R + 1; dx++) {
                if (dx * dx + dz * dz > (R + 1) * (R + 1)) continue;
                for (int dy = -V; dy <= V; dy++) lodQueue.push_back({ dx, dy, dz });
            }
            std::sort(lodQueue.begin(), lodQueue.end(), [](const I3& a, const I3& b) { return a.x * a.x + a.z * a.z + a.y * a.y * 4 < b.x * b.x + b.z * b.z + b.y * b.y * 4; });
            lodSum.reserve((size_t)(3.2 * (R + 9) * (R + 9) * (2 * V + 9)));   // room for all it keeps (out to R + 8, V + 4) made now, once: the table growing on its own while you play was one 35-40 ms frame each time
        }
        if (!(cc == lodQueueAt)) {   // moved to another chunk
            I3 old = lodQueueAt; lodQueueAt = cc;
            bool shortHop = old.x != INT_MIN && std::abs(cc.x - old.x) <= 4 && std::abs(cc.z - old.z) <= 4 && std::abs(cc.y - old.y) <= 4;
            if (!shortHop) { lodRoundMoved = true; lodPending.clear(); }   // (a jump: the whole round again after this one)
            else {   // what the round has passed around you now but hadn't around where you were: pending (the new edge of the circle when the round is done).
                     // (A round going on while you moved started over every time: hundreds of thousands of lookups a frame, ~1 ms, the whole flight long)
                const bool done = lodQueuePos >= lodQueue.size(); const int R1 = R + 1;
                long long lim = 0; if (!done) { const I3& q = lodQueue[lodQueuePos]; lim = (long long)q.x * q.x + (long long)q.z * q.z + 4ll * q.y * q.y; }
                auto ymax = [&](long long h2, bool strict) -> int {   // the highest |dy| passed in a column this far out (-1: none)
                    if (h2 > (long long)R1 * R1) return -1;
                    if (done) return V;
                    long long rem = lim - h2; if (strict ? rem <= 0 : rem < 0) return -1;
                    int dy = (int)std::sqrt((double)rem / 4.0) + 1;
                    while (dy >= 0 && !(strict ? 4ll * dy * dy < rem : 4ll * dy * dy <= rem)) dy--;
                    return std::min(dy, V);
                };
                for (int dz = -R1; dz <= R1; dz++) {
                    int w = (int)std::floor(std::sqrt((double)(R1 * R1 - dz * dz))); int z = cc.z + dz;
                    for (int dx = -w; dx <= w; dx++) {
                        int x = cc.x + dx, ox = x - old.x, oz = z - old.z;
                        int a = ymax((long long)dx * dx + (long long)dz * dz, false); if (a < 0) continue;
                        int b = ymax((long long)ox * ox + (long long)oz * oz, true);
                        if (b == a && cc.y == old.y) continue;   // (passed the same way around both: nothing new)
                        for (int y = cc.y - a; y <= cc.y + a; y++) if (b < 0 || std::abs(y - old.y) > b) lodPending.push_back({ x, y, z });
                    }
                }
            }
        }
        if (lodQueuePos >= lodQueue.size() && lodRoundMoved) { lodQueuePos = 0; lodRoundMoved = false; }
        if (!lodCleaning && std::abs(cc.x - lodCleanAt.x) + std::abs(cc.z - lodCleanAt.z) + std::abs(cc.y - lodCleanAt.y) >= 6) { lodCleaning = true; lodCleanBucket = 0; lodCleanAt = cc; }
        if (lodCleaning) {   // forget what is far behind - a slice of the table each frame (all at once: up to 13 ms with 170 000 summaries)
            size_t nb = lodSum.bucket_count(), end = std::min(nb, lodCleanBucket + (loadingOn ? nb : (size_t)8192));
            static std::vector<I3> kill; kill.clear();
            for (size_t bk = lodCleanBucket; bk < end; bk++) for (auto it = lodSum.begin(bk); it != lodSum.end(bk); ++it) {
                int x = it->first.x - cc.x, z = it->first.z - cc.z, y = it->first.y - cc.y;
                if (x * x + z * z > (R + 8) * (R + 8) || std::abs(y) > V + 4) kill.push_back(it->first);
            }
            for (const I3& k : kill) lodSum.erase(k);
            lodCleanBucket = end;
            if (end >= nb) {   // (the table done: the groups too - far fewer of them)
                lodCleaning = false;
                for (int k = 1; k <= 3; k++) for (auto it = lodGroups[k].begin(); it != lodGroups[k].end();) {
                    int sz = 1 << k; double x = (it->first.x + 0.5) * sz - cc.x, z = (it->first.z + 0.5) * sz - cc.z;
                    double band = (k < lodK ? (double)(settings.renderDistance << k) : (double)R) + 4.0 * sz + 4;   // (well past where its level is shown)
                    bool gone = x * x + z * z > (R + 2.0 * sz + 8) * (R + 2.0 * sz + 8), unused = !gone && x * x + z * z > band * band;
                    if (gone || unused) { InstFree(it->second.inst); it = lodGroups[k].erase(it); lodSelForce = true; } else ++it;   // (unused: asked for again by the selection when it is needed)
                }
            }
        }
        CpuMark("far copies: handing out chunks to boil down");
        double sumMs = loadingOn ? 40 : std::min(1.0, BgLimit(3.0));   // (flying around: a little each frame - the edge comes in a bit slower, no spikes)   // (the loading screen: as much as a frame can take)
        // boil down: never-edited land is made and boiled down by the background workers; an edited chunk is read here (from disk, or the
        // loaded one) and its copy boiled down there; flat / empty worlds share one summary per height (made here once)
        const size_t SUM_BUSY_MAX = loadingOn ? 4096 : 512;
        const TerrainGen* land = world->gen.kind == Generator::Terrain ? world->gen.terrain.get() : nullptr;
        auto boil = [&](I3 c) {
            if (land && world->untouched(c) && land->knownAir(c)) { LodSetSummary(c, lodAirPtr); return; }   // (the sky over the land, the nothing under it: most of all chunks - no work in the background)
            if (world->untouched(c) && !world->gen.uniform()) { LodJob j; j.type = 0; j.epoch = lodEpoch; j.c = c; j.gen = world->gen; lodWorkers->submit(std::move(j)); lodSumBusy.insert(c); return; }
            if (world->untouched(c)) {   // never changed: the generator's own, the same for every chunk at this height
                auto m = lodGenMemo.find(c.y);
                if (m == lodGenMemo.end()) { lodTmp->pos = c; world->gen.fill(*lodTmp); m = lodGenMemo.emplace(c.y, std::make_shared<const LodSummary>(lodSummarize(reg, *lodTmp))).first; }
                LodSetSummary(c, m->second); return;
            }
            LodJob j; j.type = 0; j.epoch = lodEpoch; j.c = c; j.copy = std::make_unique<Chunk>(); world->peekChunk(c, *j.copy); lodWorkers->submit(std::move(j)); lodSumBusy.insert(c);
        };
        for (int skips = 0; lodQueuePos < lodQueue.size();) {
            const I3& o = lodQueue[lodQueuePos]; I3 c{ cc.x + o.x, cc.y + o.y, cc.z + o.z };
            if (lodSum.count(c) || lodSumBusy.count(c)) { lodQueuePos++; if ((++skips & 1023) == 0 && ms() >= sumMs) break; continue; }
            if (ms() >= sumMs || lodSumBusy.size() >= SUM_BUSY_MAX) break;   // (the clock after every chunk handed out; and not too much waiting in the background)
            lodQueuePos++; boil(c);
        }
        for (int skips = 0; !lodPending.empty();) {   // the new edge (a ring of chunks per move - but a move up or down a chunk puts a whole layer of the circle here)
            if ((++skips & 1023) == 0 && ms() >= sumMs) break;   // (the clock on the ones skipped too: tens of thousands already boiled down, two table looks each, were one 40 ms frame)
            I3 c = lodPending.back();
            { int dx = c.x - cc.x, dz = c.z - cc.z; if (dx * dx + dz * dz > (R + 1) * (R + 1) || std::abs(c.y - cc.y) > V) { lodPending.pop_back(); continue; } }   // (out of reach again)
            if (lodSum.count(c) || lodSumBusy.count(c)) { lodPending.pop_back(); continue; }
            if (ms() >= sumMs || lodSumBusy.size() >= SUM_BUSY_MAX) break;
            lodPending.pop_back(); boil(c);
        }
        // build: only where each level is shown (level k up to about the render distance x 2^k, the coarsest out to the reach; a group a little
        // past its level's band too, for the moment you move), the nearest first across all levels. (Every level was built out to the reach,
        // the finest first: thousands of fine groups nobody sees - 6688 built for 97 shown - while the horizon's coarse groups waited.)
        CpuMark("far copies: handing out groups to build");
        const size_t BUILD_BUSY_MAX = loadingOn ? 2048 : 96;
        size_t buildBusy = 0; for (int k = 1; k <= 3; k++) buildBusy += lodBuildBusy[k].size();
        if (buildBusy >= BUILD_BUSY_MAX && cc == lodBuildScanAt) { lodMore = true; return; }   // (the background is full: nothing to hand out - no need to look through the list)
        lodBuildScanAt = cc;
        lodMore = false;
        // the list of what waits, nearest first: made when you move a chunk, else once it was gone through (and not more than a few times a second),
        // and worked off a slice a frame. (Made anew every frame, a list of 24 000 took longer than the time there was: nothing was ever handed out)
        const auto tb = std::chrono::steady_clock::now(); auto bms = [&]() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tb).count(); };
        const bool eachTime = loadingOn || noFades || !shotDir.empty();
        if (eachTime || !(cc == lodTodoAt) || (lodTodoPos >= lodTodo.size() && tb >= lodTodoNext)) {
        std::vector<LodTodo>& todo = lodTodo; todo.clear(); lodTodoPos = 0; lodTodoAt = cc; lodWaiting = 0; lodTodoNext = tb + std::chrono::milliseconds(250);
        for (int k = 1; k <= lodK; k++) {
            int sz = 1 << k; double band = (k < lodK ? (double)(settings.renderDistance << k) : (double)R) + 2.0 * sz;
            for (auto it = lodDirty[k].begin(); it != lodDirty[k].end();) {
                double x = (it->x + 0.5) * sz - cc.x, z = (it->z + 0.5) * sz - cc.z, y = (it->y + 0.5) * sz - cc.y;
                bool tooFar = x * x + z * z > (R + 2.0 * sz) * (R + 2.0 * sz) || std::abs(y) > V + sz;
                if (tooFar) { lodWaitOn[k].erase(*it); it = lodDirty[k].erase(it); continue; }
                if (x * x + z * z > band * band) {   // out of its band: off the list - the selection asks for it again when it is needed (kept waiting here,
                    auto gi = lodGroups[k].find(*it);  //  hundreds of thousands were looked through every frame at a long reach: 6 ms)
                    if (gi != lodGroups[k].end()) { InstFree(gi->second.inst); lodGroups[k].erase(gi); lodSelForce = true; }   // (built but changed since: built fresh then)
                    lodWaitOn[k].erase(*it); it = lodDirty[k].erase(it); continue;
                }
                todo.push_back({ x * x + z * z + y * y * 4, k, *it }); lodWaiting++;
                ++it;
            }
        }
        std::sort(todo.begin(), todo.end(), [](const LodTodo& a, const LodTodo& b) { return a.d < b.d; });
        }
        auto sumAt = [&](I3 c, bool& missing) -> std::shared_ptr<const LodSummary> {   // (as `get`: past the reach, above / below - air; not boiled down yet: missing)
            int dx = c.x - cc.x, dz = c.z - cc.z;
            if (std::abs(c.y - cc.y) > V || dx * dx + dz * dz > (R + 1) * (R + 1)) return lodAirPtr;
            auto it = lodSum.find(c); if (it == lodSum.end()) { missing = true; return nullptr; }
            return it->second;
        };
        const double handMs = loadingOn ? 80 : std::max(0.5, std::min(1.0, BgLimit(3.0)));   // (its own share, counted from after the list was made)
        const auto handFrom = std::chrono::steady_clock::now(); int looked = 0;
        for (; lodTodoPos < lodTodo.size(); lodTodoPos++) {   // hand the ready ones to the background (what they read: shared, never changed - an edit makes a new summary)
            const LodTodo td = lodTodo[lodTodoPos]; const int k = td.k, sz = 1 << k; const I3 g = td.g;
            if ((++looked & 31) == 0 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - handFrom).count() >= handMs) { lodMore = true; break; }
            if (!lodDirty[k].count(g)) continue;   // (off the list since)
            if (lodBuildBusy[k].count(g)) continue;   // (already being built: once it's done, it is built again if it changed meanwhile)
            if (buildBusy >= BUILD_BUSY_MAX) { lodMore = true; break; }
            {   // (still waiting for the chunk it waited for last time: one lookup, not hundreds)
                auto w = lodWaitOn[k].find(g);
                if (w != lodWaitOn[k].end()) { bool miss = false; sumAt(w->second, miss); if (miss) continue; lodWaitOn[k].erase(w); }
            }
            // ready when its chunks AND the ring around it are boiled down: built once, not again for every neighbour chunk that comes in
            // after it (its border shows its neighbours' faces - while flying, groups were built several times over: ~20 a frame)
            LodJob j; j.type = 1; j.epoch = lodEpoch; j.k = k; j.c = g; j.span = sz + 2; j.c0 = { g.x * sz - 1, g.y * sz - 1, g.z * sz - 1 };
            j.sums.resize((size_t)j.span * j.span * j.span);
            bool missing = false; I3 miss{};
            for (int y = 0; y < j.span && !missing; y++) for (int z = 0; z < j.span && !missing; z++) for (int x = 0; x < j.span && !missing; x++) {
                I3 c{ j.c0.x + x, j.c0.y + y, j.c0.z + z };
                j.sums[((size_t)y * j.span + z) * j.span + x] = sumAt(c, missing);
                if (missing) miss = c;
            }
            if (missing) { lodWaitOn[k][g] = miss; continue; }   // (its chunks or its ring aren't all boiled down yet)
            lodDirty[k].erase(g);
            bool air = true; for (const auto& sm : j.sums) if (sm->kind != 0) { air = false; break; }
            if (air) { LodResult r; r.type = 1; r.k = k; r.c = g; LodTake(r); continue; }   // (all sky: nothing to build)
            lodWorkers->submit(std::move(j)); lodBuildBusy[k].insert(g); buildBusy++;
        }
        if (buildBusy > 0) lodMore = true;
    }

bool App::LodBuilt(int k, I3 g, I3 cc) const {   // (groups entirely above or below the far copies' heights count as built: nothing in them)
        int sz = 1 << k; if (g.y * sz > cc.y + LodVert() || (g.y + 1) * sz - 1 < cc.y - LodVert()) return true;
        auto it = lodGroups[k].find(g); return it != lodGroups[k].end() && it->second.built;
    }

void App::LodVisit(int k, I3 g, I3 cc) {
        int sz = 1 << k, R = settings.renderDistance, Vs = settings.verticalDistance;
        auto axisDist = [](int c, int lo, int hi) { return c < lo ? lo - c : c > hi ? c - hi : 0; };
        int hx = axisDist(cc.x, g.x * sz, g.x * sz + sz - 1), hz = axisDist(cc.z, g.z * sz, g.z * sz + sz - 1), vd = axisDist(cc.y, g.y * sz, g.y * sz + sz - 1);
        double hd = std::sqrt((double)hx * hx + (double)hz * hz);
        bool split = false;
        if (k == 1) {   // its chunks themselves: only when every one is loaded and built
            split = hd < R && vd <= Vs;
            for (int y = 0; y < 2 && split; y++) for (int z = 0; z < 2 && split; z++) for (int x = 0; x < 2 && split; x++) {
                I3 c{ g.x * 2 + x, g.y * 2 + y, g.z * 2 + z }; int dx = c.x - cc.x, dz = c.z - cc.z, dy = c.y - cc.y;
                if (std::abs(dy) > Vs) continue;   // (above / below the loaded chunks: nothing is drawn there anyway)
                split = dx * dx + dz * dz <= R * R + R && chunkMeshed.count(c);   // (meshed: it has its mesh - an older one while it is built again is fine; unloaded ones leave chunkMeshed)
            }
            if (split) return;   // (the chunks draw themselves)
        } else {
            split = hd < (R << (k - 1)) && vd <= LodVert();   // (a finer part not built yet falls back to what is under it)
            if (split) { for (int y = 0; y < 2; y++) for (int z = 0; z < 2; z++) for (int x = 0; x < 2; x++) LodVisit(k - 1, { g.x * 2 + x, g.y * 2 + y, g.z * 2 + z }, cc); return; }
        }
        auto it = lodGroups[k].find(g);
        if (it == lodGroups[k].end() || !it->second.built) {   // not built yet: asked for (UpdateLod builds it), and meanwhile its finer parts, if they are
            {   // (only inside where its level is shown - the same band UpdateLod builds in: a coarse group's finer fallbacks far out aren't asked for)
                double band = (k < lodK ? (double)(settings.renderDistance << k) : (double)LodReach()) + 2.0 * sz;
                if (hd + sz <= band && vd <= LodVert()) lodDirty[k].insert(g);   // (hd: its nearest edge; UpdateLod measures its centre - within a group of it)
            }
            if (k > 1) {   // (only where the finer level is ever built: past its band they never are, and going down to the bottom for every unbuilt far
                           //  group was ~73 lookups each - the 6-11 ms spikes while flying)
                double fineBand = (double)(settings.renderDistance << (k - 1)) + 2.0 * (sz / 2);
                if (hd <= fineBand) for (int y = 0; y < 2; y++) for (int z = 0; z < 2; z++) for (int x = 0; x < 2; x++) LodVisit(k - 1, { g.x * 2 + x, g.y * 2 + y, g.z * 2 + z }, cc);
            }
            return;
        }
        if (it->second.n) lodDraw.push_back({ k, g });
        if (hd > R + 2 || vd > Vs + 2) return;   // (no loaded chunk can be inside it: nothing to hide - this was thousands of set inserts a frame)
        int m = 1 << (k - 1);   // the level-1 groups it covers: their chunks are not drawn
        for (int y = 0; y < m; y++) for (int z = 0; z < m; z++) for (int x = 0; x < m; x++) lodCovered.insert({ g.x * m + x, g.y * m + y, g.z * m + z });
    }

void App::LodSelect() {   // which far groups this frame (the camera's own view)
        if (!lodK || !world) { if (!lodDraw.empty()) lodDrawGen++; lodDraw.clear(); lodCovered.clear(); lodDrawSel.clear(); lodSelDone = 0; lodSelRun = false; return; }
        I3 cc = chunkOf(ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z));
        lodSelWait++;
        if (!lodSelRun) {
            bool same = cc == lodSelAt && lodSelKey[0] == lodK && lodSelKey[1] == settings.renderDistance && lodSelKey[2] == settings.verticalDistance && !lodSelForce;
            if (same && (lodSelDone == lodSelGen || lodSelWait < 8)) {   // (new far groups / chunks built: shown within 8 frames - it was a new choice nearly every frame while flying)
                lodDraw = lodDrawSel; return;   // (the same chunk, nothing built or meshed since: the same choice - this was ~1 ms every frame)
            }
            // a new choice: the coarsest groups out to the reach, gone through a slice each frame (all at once it was up to 25-33 ms in play:
            // a hitch every time you crossed into another chunk) - the choice before stays on screen until the new one is complete
            lodSelDone = lodSelGen; lodSelAt = cc; lodSelForce = false; lodSelWait = 0; lodSelKey[0] = lodK; lodSelKey[1] = settings.renderDistance; lodSelKey[2] = settings.verticalDistance;
            int K = lodK, sz = 1 << K, reach = LodReach(), V = LodVert();
            lodSelCC = cc; lodSelTodo.clear(); lodSelPos = 0; lodDrawNext.clear(); lodCoveredNext.clear();
            for (int gy = floorDiv(cc.y - V, sz); gy <= floorDiv(cc.y + V, sz); gy++)
                for (int gz = floorDiv(cc.z - reach, sz); gz <= floorDiv(cc.z + reach, sz); gz++)
                    for (int gx = floorDiv(cc.x - reach, sz); gx <= floorDiv(cc.x + reach, sz); gx++) {
                        double x = std::max({ 0, gx * sz - cc.x, cc.x - (gx * sz + sz - 1) }), z = std::max({ 0, gz * sz - cc.z, cc.z - (gz * sz + sz - 1) });
                        if (x * x + z * z > (double)reach * reach) continue;
                        lodSelTodo.push_back({ gx, gy, gz });
                    }
            std::sort(lodSelTodo.begin(), lodSelTodo.end(), [&](const I3& a, const I3& b) {   // (nearest first: they decide the most, and are what the slices start with)
                auto d = [&](const I3& g) { double x = (g.x + 0.5) * sz - cc.x, z = (g.z + 0.5) * sz - cc.z; return x * x + z * z; }; return d(a) < d(b); });
            lodSelRun = true;
        }
        const bool all = loadingOn || noFades || lodDrawSel.empty();   // (the loading screen, test pictures, the very first choice: at once)
        auto t0 = std::chrono::steady_clock::now();
        std::swap(lodDraw, lodDrawNext); std::swap(lodCovered, lodCoveredNext);   // (LodVisit fills lodDraw / lodCovered: the new choice's, meanwhile)
        while (lodSelPos < lodSelTodo.size()) {
            LodVisit(lodK, lodSelTodo[lodSelPos++], lodSelCC);
            if (!all && (lodSelPos & 7) == 0 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() > 1.5) break;
        }
        std::swap(lodDraw, lodDrawNext); std::swap(lodCovered, lodCoveredNext);
        if (lodSelPos < lodSelTodo.size()) { lodDraw = lodDrawSel; return; }   // (not done: the choice before, as it was)
        lodSelRun = false;
        lodDraw = std::move(lodDrawNext); lodCovered = std::move(lodCoveredNext); lodDrawNext.clear(); lodCoveredNext.clear();
        lodDrawSel = lodDraw; lodDrawGen++;
    }

void App::RenderFogGrid() {   // (the frame's constants, the sun's shadow and the lights are bound already)
        if (!psFogGrid) return;
        if (!fogSum) {
            D3D11_TEXTURE3D_DESC d{}; d.Width = FOGW; d.Height = FOGH; d.Depth = FOGD; d.MipLevels = 1; d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            for (int k = 0; k < 2; k++) { HR(dev->CreateTexture3D(&d, nullptr, &fogCell[k])); HR(dev->CreateUnorderedAccessView(fogCell[k].Get(), nullptr, &fogCellUAV[k])); HR(dev->CreateShaderResourceView(fogCell[k].Get(), nullptr, &fogCellSRV[k])); }
            HR(dev->CreateTexture3D(&d, nullptr, &fogSum)); HR(dev->CreateUnorderedAccessView(fogSum.Get(), nullptr, &fogSumUAV)); HR(dev->CreateShaderResourceView(fogSum.Get(), nullptr, &fogSumSRV));
            { const float clearAir[4] = { 0, 0, 0, 1 }; ctx->ClearUnorderedAccessViewFloat(fogSumUAV.Get(), clearAir); }   // (a new grid: clear air - nothing added, everything let through; not black)
            fogHistOk = false;
        }
        V3 moved = camPos - fogLastCam; bool jump = moved.x * moved.x + moved.y * moved.y + moved.z * moved.z > 16;   // (a teleport, a cut: start fresh)
        V3 fwNow = normalize(camFwdNow); if (dot(fwNow, fogLastFwd) < 0.8) jump = true;   // (a cut to another view: start fresh too)
        double spd = length(moved) / std::max(1e-3, frameDt); float keep = (float)std::clamp(1.0 - (spd - 6) / 40, 0.3, 1.0);   // a fast camera (a cutscene's, following the ship): less of the frames before
        fogLastFwd = fwNow;
        CookCB& c = cookCB; c.fogG[0] = FOGW; c.fogG[1] = FOGH; c.fogG[2] = FOGD; c.fogG[3] = 1;
        double fr = (double)(frameNo % 4096);
        c.fogR[0] = 192; c.fogR[1] = (float)std::fmod(fr * 0.6180339887, 1.0); c.fogR[2] = fogHistOk && !jump ? std::min(0.95f, 0.85f + 0.07f * fogSteady) * keep : 0.f; c.fogJ[2] = std::min(0.9f, 0.78f * fogSteady);   // (fogJ z: how much of its memory a spot keeps at least)
        c.fogR[3] = 56;
        c.fogJ[0] = (float)std::fmod(0.5 + fr * 0.7548776662, 1.0); c.fogJ[1] = (float)std::fmod(0.5 + fr * 0.5698402910, 1.0);
        UploadCookCB();
        int nx = 1 - fogCur;
        { ID3D11ShaderResourceView* n2[2] = { nullptr, nullptr }; ctx->PSSetShaderResources(49, 2, n2); }
        ID3D11UnorderedAccessView* u[2] = { fogCellUAV[nx].Get(), fogSumUAV.Get() };
        ctx->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 2, u, nullptr);
        D3D11_VIEWPORT fv{ 0, 0, (float)FOGW, (float)FOGH, 0, 1 }; ctx->RSSetViewports(1, &fv);
        ctx->PSSetShaderResources(50, 1, fogCellSRV[fogCur].GetAddressOf());
        // its own drawing state: the full-screen triangle faces away, so whatever the pass before left (culling it) must not decide whether it runs -
        // in the editor that left the grid never drawn: black after opening, then whatever Play or another world last put in it, stuck on the screen
        ctx->RSSetState(rsNoCull.Get()); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psFogGrid.Get(), nullptr, 0);
        ctx->Draw(3, 0);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(50, 1, &n1); }
        ctx->PSSetShaderResources(49, 1, fogSumSRV.GetAddressOf());
        fogCur = nx; fogHistOk = true; fogLastCam = camPos;
    }

void App::UploadCookCB() {
        if (!cbCook) { D3D11_BUFFER_DESC d{}; d.ByteWidth = sizeof(CookCB); d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_CONSTANT_BUFFER; HR(dev->CreateBuffer(&d, nullptr, &cbCook)); }
        ctx->UpdateSubresource(cbCook.Get(), 0, nullptr, &cookCB, 0, 0); ctx->PSSetConstantBuffers(13, 1, cbCook.GetAddressOf());
    }

bool App::CookInArea(V3 p) const { return cookHave && p.x >= cookArea.cx0 * CS && p.x < (cookArea.cx1 + 1) * CS && p.z >= cookArea.cz0 * CS && p.z < (cookArea.cz1 + 1) * CS && p.y >= cookArea.y0 && p.y < cookArea.y1; }

void App::UploadCookLight(const CookLit& L) {
        cookLitTex.Reset(); cookDirTex.Reset(); cookLitSRV.Reset(); cookDirSRV.Reset(); cookLitHave = false;
        if (L.X <= 0 || L.X > 2048 || L.Y > 2048 || L.Z > 2048) return;
        size_t n = (size_t)L.X * L.Y * L.Z;
        // (the grid goes to the card as x, y, z = x, height, z: a 3D texture's depth is its third axis)
        std::vector<uint16_t> lit(n * 4); std::vector<int8_t> dir(n * 4);
        for (int y = 0; y < L.Y; y++) for (int z = 0; z < L.Z; z++) for (int x = 0; x < L.X; x++) {
            size_t i = L.at(x, y, z) * 3, o = (((size_t)z * L.Y + y) * L.X + x) * 4;
            for (int c = 0; c < 3; c++) { lit[o + c] = DirectX::PackedVector::XMConvertFloatToHalf(L.rgb[i + c]); dir[o + c] = (int8_t)std::lround(std::clamp(L.dir[i + c], -1.f, 1.f) * 127); }
            lit[o + 3] = DirectX::PackedVector::XMConvertFloatToHalf(1.f); dir[o + 3] = 0;
        }
        D3D11_TEXTURE3D_DESC d{}; d.Width = L.X; d.Height = L.Y; d.Depth = L.Z; d.MipLevels = 1; d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; D3D11_SUBRESOURCE_DATA sd{ lit.data(), (UINT)(L.X * 8), (UINT)(L.X * L.Y * 8) };
        if (FAILED(dev->CreateTexture3D(&d, &sd, &cookLitTex))) return;
        d.Format = DXGI_FORMAT_R8G8B8A8_SNORM; D3D11_SUBRESOURCE_DATA sd2{ dir.data(), (UINT)(L.X * 4), (UINT)(L.X * L.Y * 4) };
        if (FAILED(dev->CreateTexture3D(&d, &sd2, &cookDirTex))) { cookLitTex.Reset(); return; }
        HR(dev->CreateShaderResourceView(cookLitTex.Get(), nullptr, &cookLitSRV)); HR(dev->CreateShaderResourceView(cookDirTex.Get(), nullptr, &cookDirSRV));
        cookLitLo = L.lo; cookLitN = { L.X, L.Y, L.Z }; cookLitHave = true;
    }

bool App::CookChunkSeen(I3 c) const {   // (chunks outside the cooked area, or only partly inside its heights: always)
        if (c.x < cookArea.cx0 || c.x > cookArea.cx1 || c.z < cookArea.cz0 || c.z > cookArea.cz1 || c.y * CS < cookArea.y0 || (c.y + 1) * CS > cookArea.y1) return true;
        auto it = cookChunkRooms.find(c); if (it == cookChunkRooms.end()) return false;
        for (uint16_t id : it->second) if (id < cookVis.size() && cookVis[id]) return true;
        return false;
    }

uint64_t App::AmbSig(const AmbRt& r) const {   // (the chunks it covers: when one changes, it fills again)
        if (!world || r.fill->hi.x < r.fill->lo.x) return 0x9E37;
        uint64_t h = 1469598103934665603ull;
        I3 a = chunkOf(r.fill->lo.x - 2, r.fill->lo.y - 2, r.fill->lo.z - 2), b = chunkOf(r.fill->hi.x + 2, r.fill->hi.y + 2, r.fill->hi.z + 2);
        for (int y = a.y; y <= b.y; y++) for (int z = a.z; z <= b.z; z++) for (int x = a.x; x <= b.x; x++) { const Chunk* c = world->chunk({ x, y, z }); h = (h ^ (c ? c->version : 0)) * 1099511628211ull; }
        return h;
    }

void App::UpdateAmbient(double dt) {
        ambOn = false; if (!world) return;
        std::vector<const WorldObject*> list; for (const WorldObject& o : objects) if (o.kind == ObjKind::Ambient) list.push_back(&o);
        if (list.size() > 200) list.resize(200);
        peekBudget = 6;   // (chunks read from disk a frame)
        if (list.empty()) { ambRt.clear(); ambOrder.clear(); return; }
        bool changed = false; std::vector<CookDoor> doors; bool doorsMade = false;
        if (breakables.marks.size() != ambBreakN) { ambBreakN = breakables.marks.size(); for (auto& kv : ambRt) kv.second.sig ^= 1; for (auto& kv : ambRt) kv.second.age = 99; }   // (blocks marked or unmarked breakable: fill again)
        std::vector<uint32_t> order; for (const WorldObject* o : list) order.push_back(o->id);
        if (order != ambOrder) { ambOrder = order; changed = true; for (auto it = ambRt.begin(); it != ambRt.end();) { if (std::find(order.begin(), order.end(), it->first) == order.end()) it = ambRt.erase(it); else ++it; } }
        if (ambBusy && ambFut.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {   // a fill is done
            AmbientFill f = ambFut.get(); ambBusy = false;
            auto it = ambRt.find(ambJobId); if (it != ambRt.end()) { it->second.fill = std::make_shared<const AmbientFill>(std::move(f)); it->second.sig = AmbSig(it->second); changed = true; }
        }
        for (const WorldObject* o : list) {
            AmbRt& rt = ambRt[o->id]; rt.age += dt;
            bool param = rt.pos.x != o->pos.x || rt.pos.y != o->pos.y || rt.pos.z != o->pos.z || rt.reach != o->ambient.reach || rt.blend != o->ambient.blend || rt.glass != (int)o->ambient.throughGlass;
            bool check = !playMode && rt.age > 1.0;   // (the editor: blocks around it may change - a look now and then; playing: it stays as it was filled at loading)
            if (!(param && rt.age > 0.1) && !check && rt.age < 50) continue;   // (dragging it around: a few times a second)
            rt.age = 0;
            if (!param && AmbSig(rt) == rt.sig) continue;
            if (ambBusy) { rt.age = 99; continue; }   // (one fill at a time: this one next)
            if (!doorsMade) { doors = CookDoors(); doorsMade = true; }
            {   // a copy of the chunks it can reach (and the breakable blocks there: it goes through them), filled on its own thread
                I3 lo, hi; ambientBox(o->pos, o->ambient.reach, o->ambient.blend, lo, hi);
                I3 k0 = chunkOf(lo.x, lo.y, lo.z), k1 = chunkOf(hi.x, hi.y, hi.z);
                {   // chunks that are not loaded: read from disk a few a frame first (all at once: a long stutter)
                    bool missing = false;
                    for (int y = k0.y; y <= k1.y && !missing; y++) for (int z = k0.z; z <= k1.z && !missing; z++) for (int x = k0.x; x <= k1.x && !missing; x++) {
                        I3 c{ x, y, z }; if (world->chunk(c) || roomPeek.count(c)) continue;
                        if (peekBudget <= 0) { missing = true; break; }
                        auto ch = std::make_unique<Chunk>(); world->peekChunk(c, *ch); roomPeek[c] = std::move(ch); peekBudget--;
                    }
                    if (missing) { rt.age = 99; continue; }   // (the rest next frame)
                }
                auto snap = std::make_shared<std::unordered_map<I3, std::unique_ptr<Chunk>, I3Hash>>();
                for (int y = k0.y; y <= k1.y; y++) for (int z = k0.z; z <= k1.z; z++) for (int x = k0.x; x <= k1.x; x++) {   // (chunks that are not loaded: read from disk - a light far from you still fills its whole room)
                    I3 c{ x, y, z }; const Chunk* ch = world->chunk(c); if (!ch) { auto it = roomPeek.find(c); if (it != roomPeek.end()) ch = it->second.get(); }
                    if (ch) (*snap)[c] = std::make_unique<Chunk>(*ch);
                }
                auto marks = std::make_shared<std::unordered_set<I3, I3Hash>>();
                for (const auto& kv : breakables.marks) { I3 p{ kv.first[0], kv.first[1], kv.first[2] }; if (p.x >= lo.x && p.y >= lo.y && p.z >= lo.z && p.x <= hi.x && p.y <= hi.y && p.z <= hi.z) marks->insert(p); }
                V3 at = o->pos; float reach = o->ambient.reach; int blend = o->ambient.blend; bool glassWalls = !o->ambient.throughGlass; const BlockRegistry* rg = &reg; std::vector<CookDoor> dc = doors;
                ambFut = std::async(std::launch::async, [snap, marks, dc, at, reach, blend, rg, glassWalls]() {
                    AmbientFill f;
                    fillAmbient(*rg, [&](I3 c) -> const Chunk* { auto it = snap->find(c); return it == snap->end() ? nullptr : it->second.get(); }, at, reach, blend, dc, f, 400000,
                                [&](int x, int y, int z) { return marks->count(I3{ x, y, z }) > 0; }, glassWalls);
                    return f;
                });
                ambBusy = true; ambJobId = o->id;
            }
            rt.pos = o->pos; rt.reach = o->ambient.reach; rt.blend = o->ambient.blend; rt.glass = (int)o->ambient.throughGlass;
        }
        I3 cb{ ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z) };
        I3 want{ floorDiv(cb.x - AMBX / 2, 16) * 16, floorDiv(cb.y - AMBY / 2, 16) * 16, floorDiv(cb.z - AMBZ / 2, 16) * 16 };
        if (!(want == ambOrigin)) { ambOrigin = want; changed = true; }
        if (changed) ambVolAgain = true;
        if (ambVolBusy && ambVolFut.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {   // the volume is ready: to the card
            ambVolCpu = ambVolFut.get(); ambVolBusy = false; ambVolOrigin = ambVolJobOrigin;
            if (!ambVolTex) {
                D3D11_TEXTURE3D_DESC d{}; d.Width = AMBX; d.Height = AMBY; d.Depth = AMBZ; d.MipLevels = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UINT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                HR(dev->CreateTexture3D(&d, nullptr, &ambVolTex)); HR(dev->CreateShaderResourceView(ambVolTex.Get(), nullptr, &ambVolSRV));
            }
            ctx->UpdateSubresource(ambVolTex.Get(), 0, nullptr, ambVolCpu.data(), AMBX * 4, AMBX * AMBY * 4);
        }
        if (ambVolAgain && !ambVolBusy) {   // whose room each block near you is in (the two that reach it most): put together on its own thread
            ambVolAgain = false; I3 org = ambOrigin; ambVolJobOrigin = org;
            std::vector<std::shared_ptr<const AmbientFill>> fills; for (const WorldObject* o : list) fills.push_back(ambRt[o->id].fill);
            ambVolFut = std::async(std::launch::async, [fills, org]() {
                std::vector<uint8_t> vol((size_t)AMBX * AMBY * AMBZ * 4, 0);
                for (size_t k = 0; k < fills.size(); k++) {
                    for (const auto& c : fills[k]->cells) {
                        int x = c.first.x - org.x, y = c.first.y - org.y, z = c.first.z - org.z;
                        if (x < 0 || y < 0 || z < 0 || x >= AMBX || y >= AMBY || z >= AMBZ) continue;
                        uint8_t* v = &vol[(((size_t)z * AMBY + y) * AMBX + x) * 4]; uint8_t id = (uint8_t)(k + 1), w = c.second;
                        if (!v[0] || w > v[1]) { v[2] = v[0]; v[3] = v[1]; v[0] = id; v[1] = w; } else if (!v[2] || w > v[3]) { v[2] = id; v[3] = w; }
                    }
                }
                return vol;
            });
            ambVolBusy = true;
        }
        {   // each light's colours (every frame: editing shows at once)
            std::vector<AmbGpuC> g(list.size());
            auto lin = [](uint32_t c, float k, float* o) { for (int i = 0; i < 3; i++) o[i] = std::pow(((c >> (16 - 8 * i)) & 255) / 255.f, 2.2f) * k; };
            for (size_t k = 0; k < g.size(); k++) {
                const AmbientSettings& A = AmbEff(list[k]->ambient); float st = std::max(0.f, A.strength);
                const uint32_t dirs[6] = { A.east, A.west, A.up, A.down, A.south, A.north };
                for (int d = 0; d < 6; d++) { lin(dirs[d], st, g[k].c[d]); g[k].c[d][3] = 0; }
                g[k].c[0][3] = std::clamp(A.mix, 0.f, 1.f);
                lin(A.fog, 1.f, g[k].fog); g[k].fog[3] = std::clamp(A.fogAmount, 0.f, 1.f);
            }
            if (g.size() > ambObjCap) { ambObjCap = std::max<size_t>(g.size() * 2, 16); ambObjSRV.Reset(); ambObjBuf = MakeStructured((UINT)ambObjCap, sizeof(AmbGpuC), ambObjSRV); }
            Upload(ambObjBuf.Get(), g.data(), g.size() * sizeof(AmbGpuC));
        }
        ambOn = true;
    }

const AmbientSettings* App::AmbientAt(V3 p) const {   // whose ambient light this spot is mostly in (nullptr: none)
        if (!ambOn || ambVolCpu.empty()) return nullptr;
        int x = ifloor(p.x) - ambVolOrigin.x, y = ifloor(p.y) - ambVolOrigin.y, z = ifloor(p.z) - ambVolOrigin.z;
        if (x < 0 || y < 0 || z < 0 || x >= AMBX || y >= AMBY || z >= AMBZ) return nullptr;
        const uint8_t* v = &ambVolCpu[(((size_t)z * AMBY + y) * AMBX + x) * 4]; if (!v[0] || v[1] < 128 || v[0] > ambOrder.size()) return nullptr;
        uint32_t id = ambOrder[v[0] - 1];
        for (const WorldObject& o : objects) if (o.id == id) return &AmbEff(o.ambient);
        return nullptr;
    }












void App::BeginLoading() {
        loadingOn = true; loadStep = 0; loadStable = 0; loadT = loadStepT = 0; loadLastLoaded = 0; loadFrac = loadShown = 0;
        for (LshSlot& sl : lshSlots) sl.staticOk = false;   // (every lamp's shadow baked fresh)
    }

void App::FinishLoading() { loadingOn = false; }

void App::UpdateLoading(double dt) {
        if (!playMode && !bench.loading && !titleWorldOn) { loadingOn = false; return; }   // (the editor: only the benchmark loads)
        if (!loadingOn) return;
        loadT += dt; loadStepT += dt;
        I3 pc = chunkOf(ifloor(player.feet.x), ifloor(player.feet.y), ifloor(player.feet.z));
        auto ease = [](double t) { return (float)(1 - std::exp(-t)); };
        switch (loadStep) {
        case 0: {   // the world around you: read, and built into meshes
            world->stream(pc, settings.renderDistance, settings.verticalDistance, 256);
            size_t n = world->loadedCount(); bool settled = n == loadLastLoaded && world->dirty.empty() && workers->pending() == 0 && meshWait.empty(); loadLastLoaded = n;
            loadStable = settled ? loadStable + 1 : 0;
            loadWhat = "Reading the world: " + std::to_string(n) + " chunks"; loadFrac = 0.02f + 0.3f * ease(loadStepT / 2);
            if (loadStable > 8 || loadStepT > 45) NextLoadStep();
            break; }
        case 1:   // the far copies
            if (settings.distantDetail <= 0) { NextLoadStep(); break; }
            loadWhat = "Distant detail"; loadFrac = 0.32f + 0.1f * ease(loadStepT);
            { size_t left = lodQueue.size() - std::min(lodQueuePos, lodQueue.size()) + lodSumBusy.size(), dirty = (size_t)std::max(0, lodWaiting);
              loadWhat = "Distant detail: " + std::to_string(left) + " chunks, " + std::to_string(dirty) + " groups to go";
              if (LodIdle()) loadStable++; else loadStable = 0; }
            if (loadStable > 5 || loadStepT > 60) NextLoadStep();
            break;
        case 2: NextLoadStep(); break;   // (was: finding the Room Manager's rooms)
        case 3: {   // the ambient lights fill their rooms
            int all = 0, done = 0;
            for (const WorldObject& o : objects) if (o.kind == ObjKind::Ambient) { all++; auto it = ambRt.find(o.id); if (it != ambRt.end() && it->second.pos.x == o.pos.x && it->second.pos.y == o.pos.y && it->second.pos.z == o.pos.z && !(ambBusy && ambJobId == o.id)) done++; }
            loadWhat = "Ambient lights: " + std::to_string(done) + " / " + std::to_string(all); loadFrac = 0.55f + 0.1f * (all ? (float)done / all : 1.f);
            loadStable = (done >= all && !ambBusy) ? loadStable + 1 : 0;
            if (loadStable > 3 || loadStepT > 30) NextLoadStep();
            break; }
        case 4: {   // every lamp's shadow, baked one after another
            int all = 0, ok = 0; lampShadowProgress(lshSlots, ok, all);
            loadLampsAll = all; loadLampsDone = ok;
            loadWhat = all ? "Baking lamp shadows: " + std::to_string(ok) + " / " + std::to_string(all) : "Lamp shadows"; loadFrac = 0.65f + 0.3f * (all ? (float)ok / all : 1.f);
            loadStable = (loadStepT > 0.4 && ok >= all) ? loadStable + 1 : 0;
            if (loadStable > 3 || loadStepT > 40) NextLoadStep();
            break; }
        default:   // the light settling in (probes, the fog), then in
            loadWhat = "Light"; loadFrac = 0.95f + 0.05f * (float)std::min(1.0, loadStepT / 0.8);
            if (loadStepT > 0.8) FinishLoading();
            break;
        }
    }

void App::DrawLoading(ImDrawList* dl, float vx, float vy, float cw, float ch) {   // the loading screen: black, LOADING, a bar, what is happening, a light for each lamp as its shadow bakes
        if (hg.deployed && hg.doors.any()) { loadShown += (std::max(loadShown, loadFrac) - loadShown) * 0.25f; return; }   // (the hangar's doors are the loading screen: HgDoorsPlay)
        float ui = settings.uiScale; loadShown += (std::max(loadShown, loadFrac) - loadShown) * 0.25f;
        if (playMode) { DrawLoadingLook(dl, vx, vy, cw, ch); return; }   // (the game's own: Lorey's loading screen)
        dl->AddRectFilled(ImVec2(vx, vy), ImVec2(vx + cw, vy + ch), IM_COL32(0, 0, 0, 255));
        ImFont* f = ImGui::GetFont(); ImVec2 c(vx + cw * 0.5f, vy + ch * 0.52f);
        const char* title = "L O A D I N G"; float ts = 30 * ui; ImVec2 tz = f->CalcTextSizeA(ts, FLT_MAX, 0, title);
        float pulse = 0.75f + 0.25f * (float)std::sin(uiClock * 3);
        dl->AddText(f, ts, ImVec2(c.x - tz.x * 0.5f, c.y - 70 * ui), IM_COL32(110, 220, 255, (int)(230 * pulse)), title);
        float bw = std::min(520 * ui, cw * 0.6f), bh = 6 * ui; ImVec2 b0(c.x - bw * 0.5f, c.y - 10 * ui), b1(c.x + bw * 0.5f, b0.y + bh);
        float fr = std::clamp(loadShown, 0.f, 1.f);
        dl->AddRect(ImVec2(b0.x - 3, b0.y - 3), ImVec2(b1.x + 3, b1.y + 3), IM_COL32(60, 150, 200, 160), 2, 1.2f * ui, 0);
        dl->AddRectFilled(ImVec2(b0.x, b0.y - 2 * ui), ImVec2(b0.x + bw * fr, b1.y + 2 * ui), IM_COL32(110, 220, 255, 40), 2);
        dl->AddRectFilled(b0, ImVec2(b0.x + bw * fr, b1.y), IM_COL32(110, 220, 255, 230), 1);
        ImVec2 wz = ImGui::CalcTextSize(loadWhat.c_str()); dl->AddText(ImVec2(c.x - wz.x * 0.5f, b1.y + 14 * ui), IM_COL32(170, 215, 240, 220), loadWhat.c_str());
        if (loadStep >= 4 && loadLampsAll > 0) {   // a little light for every lamp, coming on as its shadow is baked
            int per = std::min(loadLampsAll, 32); float s = 9 * ui, gap = 5 * ui, w = per * (s + gap) - gap;
            for (int i = 0; i < loadLampsAll; i++) {
                int r = i / per, k = i % per; ImVec2 p(c.x - w * 0.5f + k * (s + gap), b1.y + 44 * ui + r * (s + gap)); bool on = i < loadLampsDone;
                if (on) dl->AddRectFilled(ImVec2(p.x - 2, p.y - 2), ImVec2(p.x + s + 2, p.y + s + 2), IM_COL32(255, 220, 140, 60), 3);
                dl->AddRectFilled(p, ImVec2(p.x + s, p.y + s), on ? IM_COL32(255, 228, 160, 255) : IM_COL32(40, 50, 60, 255), 2);
            }
        }
    }





BlockId App::HoleFiller(I3 c) const {   // what to fill a hole with: the block most of its neighbours are made of (sides first)
        std::map<BlockId, int> n;
        for (const auto& d : { I3{ 1, 0, 0 }, I3{ -1, 0, 0 }, I3{ 0, 0, 1 }, I3{ 0, 0, -1 }, I3{ 0, 1, 0 }, I3{ 0, -1, 0 } }) {
            BlockId v = world->get(c.x + d.x, c.y + d.y, c.z + d.z); if (v == AIR) continue; const BlockDef& bd = reg.get(v); if (bd.liquid || !bd.solid) continue;
            n[v] += d.y == 0 ? 2 : 1;
        }
        BlockId best = AIR; int bn = 0; for (auto& kv : n) if (kv.second > bn) { bn = kv.second; best = kv.first; }
        return best;
    }

void App::FillHole(I3 c) {
        BlockId was = world->get(c.x, c.y, c.z), f = HoleFiller(c); if (f == AIR) { Toast("Nothing around it to fill it with"); return; }
        world->set(c.x, c.y, c.z, f); history.push({ { c.x, c.y, c.z, was, f } });
        Toast("Hole filled with " + reg.get(f).name + " (Ctrl+Z undoes it)");
    }

void App::LeakUI(const char* id, int leak, I3 at, const std::vector<I3>& gaps, bool roofless) {   // where a room's air gets out, its holes: go there, fill them
        ImGui::PushID(id);
        if (roofless) ImGui::TextWrapped("It has no roof: its air goes up into the sky at %d %d %d (the red line). If it should have a roof, look there.", at.x, at.y, at.z);
        else ImGui::TextWrapped("It is not closed: its air gets out %s at %d %d %d. The red line shows the way.", leak == 2 ? "(it is too big: more than a room)" : leak == 4 ? "(into chunks that are not loaded)" : "to the sky", at.x, at.y, at.z);
        if (ImGui::SmallButton("Go to where it gets out")) GoNear(at);
        for (size_t i = 0; i < gaps.size(); i++) {
            ImGui::PushID((int)i); const I3& g = gaps[i];
            ImGui::TextColored(ImVec4(1, 0.45f, 0.4f, 1), "A hole at %d %d %d", g.x, g.y, g.z);
            ImGui::SameLine(); if (ImGui::SmallButton("Go to it")) GoNear(g);
            ImGui::SameLine(); if (ImGui::SmallButton("Fill it")) FillHole(g);
            if (ImGui::IsItemHovered()) { BlockId f = HoleFiller(g); ImGui::SetTooltip("Puts %s there (what is around it)", f ? reg.get(f).name.c_str() : "nothing"); }
            ImGui::PopID();
        }
        if (gaps.empty() && !roofless) ImGui::TextDisabled("(no single-block hole on the way: a bigger opening, or the room is open on purpose)");
        ImGui::PopID();
    }

void App::DrawLeak(ImDrawList* dl, const std::vector<I3>& path, const std::vector<I3>& gaps, I3 at) {
        size_t n = path.size(), step = std::max<size_t>(1, n / 1500);
        for (size_t i = step; i < n; i += step) {
            const I3& a = path[i - step]; const I3& b = path[i]; float t = (float)i / std::max<size_t>(1, n - 1);
            Line3D(dl, { a.x + 0.5, a.y + 0.5, a.z + 0.5 }, { b.x + 0.5, b.y + 0.5, b.z + 0.5 }, IM_COL32(255, (int)(200 * (1 - t)), 60, 230));
        }
        for (const I3& g : gaps) {
            V3 c[8]; for (int k = 0; k < 8; k++) c[k] = { g.x + ((k & 1) ? 1.05 : -0.05), g.y + ((k & 2) ? 1.05 : -0.05), g.z + ((k & 4) ? 1.05 : -0.05) };
            const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
            for (auto& k : e) Line3D(dl, c[k[0]], c[k[1]], IM_COL32(255, 60, 60, 255));
            ImVec2 sp; if (Project({ g.x + 0.5, g.y + 1.3, g.z + 0.5 }, sp)) dl->AddText(ImVec2(sp.x - 14, sp.y - 14), IM_COL32(255, 90, 90, 255), "hole");
        }
        ImVec2 sp; if (Project({ at.x + 0.5, at.y + 0.5, at.z + 0.5 }, sp)) dl->AddText(ImVec2(sp.x - 40, sp.y - 14), IM_COL32(255, 200, 80, 255), "air gets out");
    }



void App::UpdateLavaMap() {
        lavaAge += frameDt; if (!world || settings.lavaLight <= 0) { lavaAny = false; return; }
        I3 cb{ ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z) };
        bool moved = std::abs(cb.x - lavaAt.x - LAVAN / 2) > 8 || std::abs(cb.z - lavaAt.z - LAVAN / 2) > 8 || std::abs(cb.y - lavaBase) > 4;
        if (!moved && lavaAge < (lavaAny ? 0.5 : 2.0)) return;
        lavaAge = 0; lavaAt = { cb.x - LAVAN / 2, 0, cb.z - LAVAN / 2 }; lavaBase = cb.y;
        if (!lavaTex) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = LAVAN; d.MipLevels = 0; d.ArraySize = 1; d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; d.SampleDesc.Count = 1;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
            HR(dev->CreateTexture2D(&d, nullptr, &lavaTex)); HR(dev->CreateShaderResourceView(lavaTex.Get(), nullptr, &lavaSRV));
        }
        int y0 = lavaBase - 40, y1 = lavaBase + 16;
        {   // nothing changed (no chunk with lava changed, not moved): keep it
            uint64_t sig = 1469598103934665603ull ^ (uint64_t)(lavaAt.x * 73856093) ^ (uint64_t)(lavaAt.z * 19349663) ^ (uint64_t)(lavaBase * 83492791);
            for (int cz = floorDiv(lavaAt.z, CS); cz <= floorDiv(lavaAt.z + LAVAN - 1, CS); cz++) for (int cx = floorDiv(lavaAt.x, CS); cx <= floorDiv(lavaAt.x + LAVAN - 1, CS); cx++)
                for (int cy = floorDiv(y1, CS); cy >= floorDiv(y0, CS); cy--) { const Chunk* ch = world->chunk({ cx, cy, cz }); if (ch && ch->emitters) sig = (sig ^ (ch->version + 1) ^ ((uint64_t)(cx * 31 + cz * 977 + cy * 7919) << 20)) * 1099511628211ull; }
            if (!moved && sig == lavaSig) return;
            lavaSig = sig;
        }
        lavaPx.assign((size_t)LAVAN * LAVAN * 4, 0); bool any = false;
        const uint16_t one = DirectX::PackedVector::XMConvertFloatToHalf(1.f);
        for (int cz = floorDiv(lavaAt.z, CS); cz <= floorDiv(lavaAt.z + LAVAN - 1, CS); cz++)
            for (int cx = floorDiv(lavaAt.x, CS); cx <= floorDiv(lavaAt.x + LAVAN - 1, CS); cx++)
                for (int cy = floorDiv(y1, CS); cy >= floorDiv(y0, CS); cy--) {
                    const Chunk* ch = world->chunk({ cx, cy, cz }); if (!ch || !ch->emitters) continue;
                    LavaTops& lt = lavaTops[I3{ cx, cy, cz }];   // (each chunk's lava tops, worked out once per change)
                    if (!lt.have || lt.ver != ch->version) {
                        lt.have = true; lt.ver = ch->version;
                        for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
                            int8_t t = -1;
                            for (int ly = CS - 1; ly >= 0; ly--) { BlockId v = ch->get(lx, ly, lz); if (v != AIR && (soakOf(v) == 2 || reg.get(v).liquid == 2)) { t = (int8_t)ly; break; } }
                            lt.top[lz * CS + lx] = t;
                        }
                    }
                    for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
                        int t = lt.top[lz * CS + lx]; if (t < 0) continue;
                        int wy = cy * CS + t; if (wy < y0 || wy > y1) continue;
                        int mx = cx * CS + lx - lavaAt.x, mz = cz * CS + lz - lavaAt.z; if (mx < 0 || mz < 0 || mx >= LAVAN || mz >= LAVAN) continue;
                        uint16_t* o = &lavaPx[((size_t)mz * LAVAN + mx) * 4]; if (o[0]) continue;   // (a higher one is there already)
                        o[0] = one; o[1] = DirectX::PackedVector::XMConvertFloatToHalf((float)(wy + 0.9 - lavaBase)); o[3] = one; any = true;
                    }
                }
        lavaAny = any;
        ctx->UpdateSubresource(lavaTex.Get(), 0, nullptr, lavaPx.data(), LAVAN * 8, 0);
        ctx->GenerateMips(lavaSRV.Get());
    }

void App::CookFrame(const XMMATRIX& vp, FrameCB& fc) {   // each frame: which rooms show, and the cooked data for the shaders
        (void)fc;
        UpdateLavaMap();
        cookCB.lavaM[0] = (float)(lavaAt.x - camPos.x); cookCB.lavaM[1] = (float)(lavaAt.z - camPos.z); cookCB.lavaM[2] = (float)LAVAN; cookCB.lavaM[3] = lavaAny ? settings.lavaLight : 0.f;
        cookCB.lavaH[0] = (float)(lavaBase - camPos.y);
        cookCB.ambV[0] = (float)(ambVolOrigin.x - camPos.x); cookCB.ambV[1] = (float)(ambVolOrigin.y - camPos.y); cookCB.ambV[2] = (float)(ambVolOrigin.z - camPos.z);
        cookCB.ambS[0] = AMBX; cookCB.ambS[1] = AMBY; cookCB.ambS[2] = AMBZ; cookCB.ambS[3] = ambOn ? 1.f : 0.f;
        { ID3D11ShaderResourceView* av[2] = { ambOn ? ambObjSRV.Get() : nullptr, ambOn ? ambVolSRV.Get() : nullptr }; ctx->PSSetShaderResources(53, 2, av); }
        { ID3D11ShaderResourceView* lv = lavaAny ? lavaSRV.Get() : nullptr; ctx->PSSetShaderResources(51, 1, &lv); }
        cookCullOn = cookUse && cookHave && !cookChunkRooms.empty();
        cookCamRoom = cookHave ? cookRes.roomAt(ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z)) : 0;
        if (cookCullOn) { XMFLOAT4X4 m; XMStoreFloat4x4(&m, vp); visibleRooms(cookRes, &m._11, camPos, cookVis); cookSeenRooms = 0; for (size_t k = 1; k < cookVis.size(); k++) cookSeenRooms += cookVis[k]; }
        cookLitOn = cookUse && cookLitHave && LampBlocks() > 0;
        CookCB& c = cookCB; std::memset(c.cook, 0, sizeof c.cook); std::memset(c.litO, 0, sizeof c.litO); std::memset(c.litS, 0, sizeof c.litS);
        int np = cookUse && cookCubeSRV ? std::min(cookProbesReady, 64) : 0;
        c.cook[0] = (float)np; c.cook[1] = cookLitOn ? 1.f : 0.f; c.cook[2] = 64; c.cook[3] = 96;   // reflections: real time to 64 blocks, the rooms' pictures from 96 on
        if (cookLitOn) {
            double H1 = CookLampFar(), H0 = H1 * 0.67;
            c.litO[0] = (float)(cookLitLo.x - camPos.x); c.litO[1] = (float)(cookLitLo.y - camPos.y); c.litO[2] = (float)(cookLitLo.z - camPos.z); c.litO[3] = (float)H0;
            c.litS[0] = (float)cookLitN.x; c.litS[1] = (float)cookLitN.y; c.litS[2] = (float)cookLitN.z; c.litS[3] = (float)H1;
        }
        for (int k = 0; k < np; k++) {
            const CookProbeInfo& p = cookProbes[k];
            c.pos[k][0] = (float)(p.pos.x - camPos.x); c.pos[k][1] = (float)(p.pos.y - camPos.y); c.pos[k][2] = (float)(p.pos.z - camPos.z); c.pos[k][3] = (float)PROBE_MIPS;
            c.lo[k][0] = (float)(p.lo.x - camPos.x); c.lo[k][1] = (float)(p.lo.y - camPos.y); c.lo[k][2] = (float)(p.lo.z - camPos.z);
            c.hi[k][0] = (float)(p.hi.x - camPos.x); c.hi[k][1] = (float)(p.hi.y - camPos.y); c.hi[k][2] = (float)(p.hi.z - camPos.z);
        }
        UploadCookCB();
        ID3D11ShaderResourceView* t3[3] = { np ? cookCubeSRV.Get() : nullptr, cookLitOn ? cookLitSRV.Get() : nullptr, cookLitOn ? cookDirSRV.Get() : nullptr };
        ctx->PSSetShaderResources(46, 3, t3);
    }

void App::StartProbeBake() {
        auto spots = probeSpots(cookRes, 64);
        cookProbes.clear(); cookProbesReady = 0; cookCubeSRV.Reset(); cookCubeTex.Reset();
        for (auto& sp : spots) { const CookRoom& rm = cookRes.rooms[sp.first - 1]; cookProbes.push_back({ sp.first, sp.second, rm.lo, rm.hi }); }
        if (cookProbes.empty() || playMode) return;
        cookProbePx.assign(cookProbes.size() * 6 * PROBE_RES * PROBE_RES * 4, 0);
        cookBake = CookBake{}; cookBake.on = true; cookBake.feet = player.feet; cookBake.yaw = player.yaw; cookBake.pitch = player.pitch;
    }

void App::FinishProbeBake(bool keep) {
        CookBake& B = cookBake; if (!B.on) return;
        B.on = false; player.feet = B.feet; player.yaw = B.yaw; player.pitch = B.pitch; player.vel = { 0, 0, 0 };
        if (!keep || cookProbes.empty()) { cookProbes.clear(); cookProbePx.clear(); return; }
        int n = (int)cookProbes.size();
        D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = PROBE_RES; d.MipLevels = PROBE_MIPS; d.ArraySize = 6 * n; d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE | D3D11_RESOURCE_MISC_GENERATE_MIPS;
        if (FAILED(dev->CreateTexture2D(&d, nullptr, &cookCubeTex))) { cookProbes.clear(); return; }
        for (int sl = 0; sl < 6 * n; sl++) ctx->UpdateSubresource(cookCubeTex.Get(), D3D11CalcSubresource(0, sl, PROBE_MIPS), nullptr, &cookProbePx[(size_t)sl * PROBE_RES * PROBE_RES * 4], PROBE_RES * 8, 0);
        D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = d.Format; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBEARRAY; sv.TextureCubeArray.MipLevels = PROBE_MIPS; sv.TextureCubeArray.NumCubes = n;
        HR(dev->CreateShaderResourceView(cookCubeTex.Get(), &sv, &cookCubeSRV));
        ctx->GenerateMips(cookCubeSRV.Get());
        cookProbesReady = n; cookProbePx.clear(); cookProbePx.shrink_to_fit();
        cookMsg += "\n" + std::to_string(n) + " room reflection pictures taken.";
    }

void App::CookBakeStep() {   // (each frame, before the world is drawn)
        CookBake& B = cookBake; if (!B.on) return;
        if (!world || playMode || screen != Screen::Game) { FinishProbeBake(false); return; }
        if (B.grabbed) {
            B.grabbed = false; B.frame = 0;
            if (++B.face == 6) { B.face = 0; B.wait = 0; if (++B.i >= (int)cookProbes.size()) { FinishProbeBake(true); return; } }
        }
        const CookProbeInfo& p = cookProbes[B.i];
        player.feet = { p.pos.x, p.pos.y - player.eyeH, p.pos.z }; player.vel = { 0, 0, 0 };
        B.grab = false;
        if (B.face == 0 && B.frame == 0) {   // a new room: wait until it is loaded and built, and the light has settled a bit
            B.wait++;
            bool ready = world->dirty.empty() && workers->pending() == 0 && B.wait >= 24;
            if (!ready && B.wait < 600) return;
        }
        B.frame++; B.grab = B.frame >= 3;
    }

void App::GrabProbeFace() {   // (inside RenderWorld, before the fog: the picture of this side, the middle square, made small)
        CookBake& B = cookBake; B.grab = false;
        D3D11_TEXTURE2D_DESC d; reflTex->GetDesc(&d);
        if (d.Format != DXGI_FORMAT_R16G16B16A16_FLOAT) { B.grabbed = true; return; }
        int W = std::min(rw, (int)d.Width), H = std::min(rh, (int)d.Height), side = std::min(W, H), x0 = (W - side) / 2, y0 = (H - side) / 2;
        D3D11_TEXTURE2D_DESC sdsc{}; sdsc.Width = sdsc.Height = side; sdsc.MipLevels = 1; sdsc.ArraySize = 1; sdsc.Format = d.Format; sdsc.SampleDesc.Count = 1; sdsc.Usage = D3D11_USAGE_STAGING; sdsc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> st; if (FAILED(dev->CreateTexture2D(&sdsc, nullptr, &st))) { B.grabbed = true; return; }
        D3D11_BOX box{ (UINT)x0, (UINT)y0, 0, (UINT)(x0 + side), (UINT)(y0 + side), 1 };
        ctx->CopySubresourceRegion(st.Get(), 0, 0, 0, 0, reflTex.Get(), 0, &box);
        D3D11_MAPPED_SUBRESOURCE m; if (FAILED(ctx->Map(st.Get(), 0, D3D11_MAP_READ, 0, &m))) { B.grabbed = true; return; }
        uint16_t* out = &cookProbePx[((size_t)B.i * 6 + B.face) * PROBE_RES * PROBE_RES * 4];
        for (int oy = 0; oy < PROBE_RES; oy++) for (int ox = 0; ox < PROBE_RES; ox++) {
            int sx0 = ox * side / PROBE_RES, sx1 = std::max(sx0 + 1, (ox + 1) * side / PROBE_RES), sy0 = oy * side / PROBE_RES, sy1 = std::max(sy0 + 1, (oy + 1) * side / PROBE_RES);
            float acc[3] = { 0, 0, 0 }; int n = 0;
            for (int sy = sy0; sy < sy1; sy++) { const uint16_t* row = (const uint16_t*)((const uint8_t*)m.pData + (size_t)sy * m.RowPitch);
                for (int sx = sx0; sx < sx1; sx++) { for (int c = 0; c < 3; c++) { float v = DirectX::PackedVector::XMConvertHalfToFloat(row[sx * 4 + c]); acc[c] += std::isfinite(v) ? std::clamp(v, 0.f, 4096.f) : 0.f; } n++; } }
            uint16_t* o = out + ((size_t)oy * PROBE_RES + ox) * 4;
            for (int c = 0; c < 3; c++) o[c] = DirectX::PackedVector::XMConvertFloatToHalf(acc[c] / std::max(n, 1));
            o[3] = DirectX::PackedVector::XMConvertFloatToHalf(1.f);
        }
        ctx->Unmap(st.Get(), 0);
        B.grabbed = true;
    }
