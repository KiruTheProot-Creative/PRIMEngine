// app_cockpit.cpp : part of App (app.h) - a mech's cockpit in first person: the cabin round the pilot's eyes and the pilot in it. What moves
// in it is worked out in src/game/cockpit.cpp. Drawn after the world in the nearest slice of depth (0 .. 0.002), so nothing outside cuts into it
#include "app.h"

static V3 InCabin(V3 d, V3 right, V3 back) { return { -dot(d, right), d.y, dot(d, back) }; }   // a way in the world -> the cabin's space (his left +x, back +z)

void App::CockpitStep(const CockpitNow& n, double dt) {
        cabinOk = pilotOk = false; if (!mechCockpit || mechDef.cockpitModel.empty()) return;
        auto ci = meshModels.find(mechDef.cockpitModel); if (ci == meshModels.end() || ci->second.raw.empty()) return; const MeshModel& cm = ci->second;
        cabinWindow = cockpitWindow(cm); cabin.step(n, dt); cabinFlash = std::max(0.f, cabinFlash - (float)dt * 14); std::vector<double> cp = cm.pose(-1, 0); cabin.pose(cm, cp);
        auto shaken = [&](std::vector<MeshVert> v) { for (MeshVert& q : v) { const V3 p = cockpitPoint(cabin, V3{ q.p[0], q.p[1], q.p[2] }); q.p[0] = (float)p.x; q.p[1] = (float)p.y; q.p[2] = (float)p.z; } return v; };
        std::vector<MeshVert> cv = shaken(cm.posedFrom(cp)); int pane = -1; for (size_t i = 0; i < cm.parts.size(); i++) if (Lower(cm.parts[i].name) == "glass") pane = (int)i;
        if (pane >= 0 && cm.vpart.size() == cv.size()) for (size_t i = 0; i < cv.size(); i++) if (cm.vpart[i] == pane) { cv[i].p[0] = cv[i].p[1] = 0; cv[i].p[2] = 40; }   // (the window pane: clear - cracks can go there later)
        UploadMeshVerts(cabinGpu, cm, cv); cabinGpu.mesh = true; cabinGpu.tex = GpuModel(cm.name).tex; cabinOk = true;
        auto pi = mechDef.pilotModel.empty() ? meshModels.end() : meshModels.find(mechDef.pilotModel); if (pi != meshModels.end() && !pi->second.parts.empty()) {
            const MeshModel& pm = pi->second; const int idle = pm.findClip("pilot_idle"); pilotT += (float)dt; const float L = idle >= 0 ? std::max(0.1f, pm.clips[idle].length) : 1; const std::vector<double> pp = pm.pose(idle, std::fmod(pilotT, L)); std::vector<MeshReach> hands; pilotHands(cm, cp, pm, pp, hands);
            std::vector<MeshVert> v = pm.posedFrom(pp, nullptr, &hands); int head = -1; for (size_t i = 0; i < pm.parts.size(); i++) if (Lower(pm.parts[i].name) == "head") head = (int)i;
            if (head >= 0 && pm.vpart.size() == v.size()) for (size_t i = 0; i < v.size(); i++) for (int p = pm.vpart[i] < pm.parts.size() ? pm.vpart[i] : -1, k = 0; p >= 0 && k < 64; k++, p = pm.parts[p].parentPart) if (p == head) { v[i].p[0] = v[i].p[1] = 0; v[i].p[2] = 40; break; }   // (his own head would be round his eyes: gone, to one spot behind him)
            UploadMeshVerts(pilotGpu, pm, shaken(v)); pilotGpu.mesh = true; pilotGpu.tex = GpuModel(pm.name).tex; pilotOk = true;
        }
        // does the sun reach his window? (blocks between them; a moment to change)
        float want = 0; const V3 sd = cabinSunDir; Hit h; if (sd.y > 0.02) want = world->raycast(mechEye, sd, 200, h) || world->sightBlocked(mechEye, sd, 200) < 200 ? 0.f : 1.f; cabinSun += (want - cabinSun) * (float)std::min(1.0, dt * 8);
    }

bool App::CockpitSees(V3 d) const {   // is this way out of the pilot's eyes through his window, not into the cabin? (lines drawn over the picture)
        if (!CockpitOn()) return true; V3 r, b; CabinAxes(r, b); const V3 c = InCabin(d, r, b); if (c.z > -1e-3) return false; const CockpitWindow& w = cabinWindow; const V3 h = c * (w.z / c.z);
        const double belt = w.bottom + (w.top - w.bottom) * 0.45, across = w.half * (1 - 0.54 * std::clamp(h.y > belt ? (h.y - belt) / (w.top - belt) : 0.0, 0.0, 1.0)); return h.y < w.top && h.y > w.low && std::fabs(h.x) < across;
    }

void App::DrawCockpit(const FrameCB& fc, bool depthOnly) {   // depthOnly: before the world is lit, so nothing behind the cabin is lit for nothing (it hides more than half the picture)
        V3 right, back; CabinAxes(right, back);
        XMFLOAT4X4 lens; XMStoreFloat4x4(&lens, proj);   // (the world's own view angle: with another one the guns outside slid against the cabin whenever he looked up or down)
        CockpitCB c{}; const XMMATRIX toWorld((float)-right.x, (float)-right.y, (float)-right.z, 0, 0, 1, 0, 0, (float)back.x, (float)back.y, (float)back.z, 0, 0, 0, 0, 1);   // the cabin's x (his left), y, z (back), as rows; its size doesn't matter: his eyes are at 0
        XMStoreFloat4x4((XMFLOAT4X4*)c.vp, toWorld * view * XMMatrixPerspectiveFovLH(2 * std::atan(1 / lens._22), (float)rw / std::max(1, rh), 0.4f, 160.f) * jitM);
        const float* sun = fc.sunDir; const V3 sd{ sun[0], sun[1], sun[2] }, sc = InCabin(sd, right, back); cabinSunDir = sd; c.sun[0] = (float)sc.x; c.sun[1] = (float)sc.y; c.sun[2] = (float)sc.z; c.sun[3] = cabinSun; c.sky[1] = 0.5f;
        c.flash[0] = cabinFlash * 2.6f; c.flash[1] = cabinFlash * 1.7f; c.flash[2] = cabinFlash * 0.8f; const V3 ah = back * -1.0; c.ahead[0] = (float)ah.x; c.ahead[2] = (float)ah.z; c.window[0] = (float)cabinWindow.half; c.window[1] = (float)cabinWindow.top; c.window[2] = (float)cabinWindow.bottom; c.window[3] = (float)cabinWindow.z;
        ctx->UpdateSubresource(cbCockpit.Get(), 0, nullptr, &c, 0, 0); ctx->VSSetShaderResources(126, 1, cockpitNumSRV.GetAddressOf()); ctx->PSSetShaderResources(126, 1, cockpitNumSRV.GetAddressOf()); BindFrame();
        ctx->OMSetRenderTargets(depthOnly ? 0 : 1, depthOnly ? nullptr : reflRTV.GetAddressOf(), dsv.Get()); D3D11_VIEWPORT v{ 0, 0, (float)rw, (float)rh, 0, 0.002f }; ctx->RSSetViewports(1, &v); ctx->RSSetState(rsNoCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsCockpit.Get(), nullptr, 0); ctx->PSSetShader(depthOnly ? psCockpitDepth.Get() : psCockpit.Get(), nullptr, 0);
        auto draw = [&](const ModelGpu& g, const MeshModel& m) {
            const double k = 1 / m.unitScale; ChunkCB cc{ { (float)m.lo.x, (float)m.lo.y, (float)m.lo.z, 0 }, { (float)k, 0, 0, 0 }, { 0, (float)k, 0, 0 }, { 0, 0, (float)k, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0); BindModelTex(g, m.name, 1.f);
            for (const auto& part : g.parts) for (int pass = 0; pass < 2; pass++) { const GpuChunk& gc = part.second; const UINT n = pass ? gc.nC : gc.nO; if (!n) continue; UINT st = sizeof(Vtx), off = 0; ctx->IASetVertexBuffers(0, 1, pass ? gc.vbC.GetAddressOf() : gc.vbO.GetAddressOf(), &st, &off); ctx->IASetIndexBuffer(pass ? gc.ibC.Get() : gc.ibO.Get(), DXGI_FORMAT_R32_UINT, 0); ctx->DrawIndexed(n, 0, 0); } };
        if (auto i = meshModels.find(mechDef.cockpitModel); i != meshModels.end()) draw(cabinGpu, i->second); if (pilotOk) if (auto i = meshModels.find(mechDef.pilotModel); i != meshModels.end()) draw(pilotGpu, i->second);
        D3D11_VIEWPORT full{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &full);
        if (depthOnly) { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(9, 1, &n1); ctx->RSSetState(rsCull.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0); return; }
        if (waterNow) {   // sparks and smoke test against the depth without the water: the cabin goes in there too
            ID3D11ShaderResourceView* none[5] = {}; ctx->PSSetShaderResources(0, 5, none); ctx->OMSetRenderTargets(0, nullptr, depthCopyDSV.Get()); ctx->RSSetState(rsNoCull.Get()); ctx->IASetInputLayout(nullptr); ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psHudDepth.Get(), nullptr, 0);
            ctx->PSSetShaderResources(2, 1, depthSRV.GetAddressOf()); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 5, none); ctx->OMSetRenderTargets(0, nullptr, nullptr); }
        { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(9, 1, &n1); } ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), dsv.Get()); ctx->RSSetState(rsCull.Get());
    }
