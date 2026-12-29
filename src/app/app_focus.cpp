// Depth of field: finds what the eye looks at and draws the rest soft (focus.h; PS_FocusDown, PS_FocusBlur and PS_FocusMix in block.hlsl).
#include "app.h"

void App::DrawFocus() {
        const bool show = focusShow[0] > 0, on = settings.focusBlur > 0.01f && vrEye < 0 && !dsFrame && (show || playMode) && focusLv[0].rtv && focusLv[1].rtv;   // (never in VR; the editor stays sharp)
        if (!on) { focusPull.fresh = true; return; }
        float farFrom = focusShow[0], nearTo = focusShow[1];
        if (!show) {
            auto dist = [&](V3 p) { return dot(p - camPos, camFwdNow); };
            FocusAim a; a.hero = std::max(0.3, dist(player.feet + V3{ 0, 1, 0 })); V3 at;
            if (talk.on && !talk.scene && talk.npc >= 0 && talk.npc < (int)npcRt.size()) { a.kind = FocusAim::Talk; a.subject = std::max(0.3, dist(npcRt[talk.npc].pos + V3{ 0, 1.5, 0 })); }
            else if (scene.on) { a.kind = FocusAim::Talk; for (const WorldObject& o : objects) if (o.id == scene.id) a.subject = std::max(0.3, dist(FoePos(o) + V3{ 0, 1.5, 0 })); }
            else if (HudTargetPos(at)) { a.kind = FocusAim::Fight; a.subject = std::max(0.3, dist(at + V3{ 0, 1, 0 })); }
            else { Hit h; const V3 from = camPos + camFwdNow * a.hero; a.middle = world->raycast(from, camFwdNow, 160, h) ? a.hero + h.t : 400; }
            V3 jump = camPos - blurPrevCam; if (length(jump) > 4 || dot(camFwdNow, blurPrevFwd) < 0.9) focusPull.fresh = true;   // (a cut: the focus is there at once)
            focusPull.step(a, paused ? 0 : frameDt); farFrom = (float)focusPull.farFrom; nearTo = (float)focusPull.nearTo;
        }
        const float R = std::clamp(settings.focusBlur, 0.f, 1.f) * 0.0085f * focusLv[0].h * 2;   // the widest blur, in pixels of the half size (at full strength 9 of 540)
        ChunkCB cc{ { farFrom, std::max(nearTo, 1e-3f), R, playMode ? 0.0021f : 0.f } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
        { ID3D11Buffer* cbs[2] = { cbFrame.Get(), cbChunk.Get() }; ctx->PSSetConstantBuffers(0, 2, cbs); }
        ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf()); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->RSSetState(rsNoCull.Get()); ctx->IASetInputLayout(nullptr); ctx->VSSetShader(vsSky.Get(), nullptr, 0);
        auto pass = [&](ID3D11PixelShader* ps, ID3D11RenderTargetView* to, int w, int h, ID3D11ShaderResourceView* t0, ID3D11ShaderResourceView* t1, ID3D11ShaderResourceView* t2) {
            ID3D11ShaderResourceView* n3[3] = {}; ctx->PSSetShaderResources(0, 3, n3); ctx->OMSetRenderTargets(1, &to, nullptr);
            D3D11_VIEWPORT v{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &v); ID3D11ShaderResourceView* s3[3] = { t0, t1, t2 }; ctx->PSSetShaderResources(0, 3, s3);
            ctx->PSSetShader(ps, nullptr, 0); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 3, n3);
        };
        pass(psFocusDown.Get(), focusLv[0].rtv.Get(), focusLv[0].w, focusLv[0].h, volSRV.Get(), nullptr, depthSRV.Get());
        pass(psFocusBlur.Get(), focusLv[1].rtv.Get(), focusLv[1].w, focusLv[1].h, focusLv[0].srv.Get(), nullptr, nullptr);
        pass(psFocusMix.Get(), reflRTV.Get(), rw, rh, volSRV.Get(), focusLv[1].srv.Get(), depthSRV.Get());
        std::swap(volTex, reflTex); std::swap(volRTV, reflRTV); std::swap(volSRV, reflSRV);
    }
