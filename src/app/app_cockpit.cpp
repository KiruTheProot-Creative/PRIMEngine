// app_cockpit.cpp : part of App (app.h) - a mech's cockpit in first person: the cabin round the pilot's eyes and the pilot in it. What moves
// in it is worked out in src/game/cockpit.cpp. Drawn after the world in the nearest slice of depth (0 .. 0.002), so nothing outside cuts into it
#include "app.h"

static V3 InCabin(V3 d, V3 right, V3 back) { return { -dot(d, right), d.y, dot(d, back) }; }   // a way in the world -> the cabin's space (his left +x, back +z)

void App::CockpitStep(const CockpitNow& n, double dt) {
        cabinOk = pilotOk = false; if (!mechCockpit || mechDef.cockpitModel.empty()) return;
        auto ci = meshModels.find(mechDef.cockpitModel); if (ci == meshModels.end() || ci->second.raw.empty()) return; const MeshModel& cm = ci->second;
        cabinWindow = cockpitWindow(cm); cabin.step(n, dt); cabinFlash = std::max(0.f, cabinFlash - (float)dt * 14); cabinLights.step(dt);
        const int startClip = cm.findClip("cockpit_power_on"); const float bootL = startClip >= 0 ? cm.clips[startClip].length : 0; const bool booting = mechBoot >= 0, dark = mechOff >= 0; int offClip = dark ? cm.findClip(mech.wreck ? "cockpit_destroyed" : "cockpit_power_off") : -1;   // (running: as the end of starting him left it - key turned, handle pulled)
        std::vector<double> cp = offClip >= 0 ? cm.pose(offClip, std::min(mechOff, cm.clips[offClip].length - 1e-3f)) : startClip >= 0 ? cm.pose(startClip, booting ? std::min(mechBoot, bootL - 1e-3f) : bootL - 1e-3f) : cm.pose(-1, 0); cabin.pose(cm, cp, startClip >= 0);
        auto shaken = [&](std::vector<MeshVert> v) { for (MeshVert& q : v) { const V3 p = cockpitPoint(cabin, V3{ q.p[0], q.p[1], q.p[2] }); q.p[0] = (float)p.x; q.p[1] = (float)p.y; q.p[2] = (float)p.z; } return v; };
        std::vector<MeshVert> cv = shaken(cm.posedFrom(cp)); int pane = -1; for (size_t i = 0; i < cm.parts.size(); i++) if (Lower(cm.parts[i].name) == "glass") pane = (int)i;
        if (pane >= 0 && cm.vpart.size() == cv.size()) for (size_t i = 0; i < cv.size(); i++) if (cm.vpart[i] == pane) { cv[i].p[0] = cv[i].p[1] = 0; cv[i].p[2] = 40; }   // (the window pane: clear - cracks can go there later)
        {   // what glows: the lamps that are on, the light under the roof, the screens
            int lampsN = 0; { std::set<std::string> ln; for (const MeshPart& p : cm.parts) { const std::string n = Lower(p.name); if (n.size() == 6 && n.rfind("lamp_", 0) == 0 && std::isdigit((unsigned char)n[5])) ln.insert(n); } for (const auto& kv : cabinClips.spots) if (kv.first.size() == 6 && kv.first.rfind("lamp_", 0) == 0 && std::isdigit((unsigned char)kv.first[5])) ln.insert(kv.first); lampsN = (int)ln.size(); }
            const ScreenNow sNow = CockpitScreens(); auto lampLit = [&](int i) { return booting || dark ? cabinLights.lamps == i % 3 + 1 && (!dark || std::fmod(mechOff, mechOffReady ? 0.8f : 1.6f) < (mechOffReady ? 0.5f : 1.1f)) : mechDef.zones.size() && !mech.hp.empty() && mech.whole(mechDef, mechDef.coreZone()) < 0.3f && i % 3 == 0 ? std::fmod(mechScreenT, 0.8) < 0.45 : lampOf(sNow, i, lampsN) != 0; };   // (his hull critical: the red ones blink)   // (starting: as the clip says; then: what his weapons say)
            cabinGlow.clear(); const float amp = 1.1f, lc[3][3] = { { 1.f, 0.06f, 0.03f }, { 1.f, 0.45f, 0.04f }, { 0.10f, 1.f, 0.22f } }; std::vector<V3> glow(cm.parts.size(), V3{ 0, 0, 0 }); bool any = false;
            for (size_t i = 0; i < cm.parts.size(); i++) { const std::string n = Lower(cm.parts[i].name); if (n.size() == 6 && n.rfind("lamp_", 0) == 0 && n[5] >= '1' && n[5] <= '6') { const int c = (n[5] - '1') % 3; if (lampLit(n[5] - '1')) { glow[i] = V3{ lc[c][0], lc[c][1], lc[c][2] } * amp; any = true; } } else if (n.rfind("lamp_", 0) == 0 && n.size() > 11 && n.substr(n.size() - 6) == "_light" && cabinLights.light > 0.01f) { glow[i] = V3{ 1, 0.8, 0.55 } * (1.8 * cabinLights.light); any = true; } }
            for (const auto& kv : cabinClips.spots) {   // (lamps that are boxes of a bigger part: found by where they are)
                const std::string& n = kv.first; V3 g{ 0, 0, 0 }; if (n.rfind("lamp_", 0) == 0 && n.size() == 6 && n[5] >= '1' && n[5] <= '6') { const int c = (n[5] - '1') % 3; if (lampLit(n[5] - '1')) g = V3{ lc[c][0], lc[c][1], lc[c][2] } * amp; } else if (n.rfind("lamp_", 0) == 0 && n.size() > 11 && n.substr(n.size() - 6) == "_light") g = V3{ 1, 0.8, 0.55 } * (1.8 * cabinLights.light); if (g.x + g.y < 0.02) continue;
                if (cabinSpotsFor != &cm || !cabinSpots.count(n)) { if (cabinSpotsFor != &cm) cabinSpots.clear(); cabinSpotsFor = &cm; cabinSpots[n] = spotTriangles(cm, kv.second); } for (size_t t : cabinSpots[n]) { if (cabinGlow.size() + 3 > 1900) break; for (int k = 0; k < 3; k++) { const MeshVert& v = cv[cm.idx[t + k]]; cabinGlow.push_back({ { v.p[0], v.p[1], v.p[2] }, { 0, 0 }, { (float)g.x, (float)g.y, (float)g.z, 1 }, { 0, 0, 0, 0 }, { 0, 0, 0 } }); } } }
            if (any && cm.vpart.size() == cv.size()) for (size_t t = 0; t + 2 < cm.idx.size() && cabinGlow.size() + 3 < 1900; t += 3) { const int q = cm.vpart[cm.idx[t]]; if (q < 0 || q >= (int)glow.size() || glow[q].x + glow[q].y <= 0) continue; for (int k = 0; k < 3; k++) { const MeshVert& v = cv[cm.idx[t + k]]; cabinGlow.push_back({ { v.p[0], v.p[1], v.p[2] }, { 0, 0 }, { (float)glow[q].x, (float)glow[q].y, (float)glow[q].z, 1 }, { 0, 0, 0, 0 }, { 0, 0, 0 } }); } }
            CockpitScreensPaint(cm); for (int i = 0; i < 3; i++) { const CockpitScreen& sc = screenGlass[i]; if (!sc.on) continue; static const float uv[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } }; for (int k : { 0, 1, 2, 0, 2, 3 }) { const V3 p = cockpitPoint(cabin, sc.c[k]); cabinGlow.push_back({ { (float)p.x, (float)p.y, (float)p.z }, { uv[k][0], uv[k][1] }, { 0.38f, 0.72f, 1.f, cabinLights.screen[i] }, { 1, (float)screenPic[i].w, (float)screenPic[i].h, (float)i }, { 0, 0, 0 } }); } }
        }
        UploadMeshVerts(cabinGpu, cm, cv); cabinGpu.mesh = true; cabinGpu.tex = GpuModel(cm.name).tex; cabinOk = true; if (const uint32_t* c = mechDef.wear[0] || mechDef.wear[1] ? mechDef.wear : mechDef.paint; !mechDef.cabinMask.empty() && (c[0] || c[1])) if (auto t = HgPaintTex(cm, mechDef.cabinMask, c)) cabinGpu.tex = t;   // (his cabin wears his colours)
        auto pi = mechDef.pilotModel.empty() ? meshModels.end() : meshModels.find(mechDef.pilotModel); if (pi != meshModels.end() && !pi->second.parts.empty()) {
            const MeshModel& pm = pi->second; const int idle = pm.findClip("pilot_idle"); pilotT += (float)dt; const float L = idle >= 0 ? std::max(0.1f, pm.clips[idle].length) : 1; std::vector<double> pp = pm.pose(idle, std::fmod(pilotT, L)); double hold[2] = { 1, 1 };
            if (booting) { const int pc = pm.findClip("cockpit_power_on"); if (pc >= 0) { pp = pm.pose(pc, std::min(mechBoot, pm.clips[pc].length - 1e-3f)); pilotT = 0; if (const CockpitClip* q = cabinClips.find("cockpit_power_on")) for (int i = 0; i < 2; i++) hold[i] = q->hold(i, mechBoot); } }
            const char* offName = mech.wreck ? "cockpit_destroyed" : "cockpit_power_off"; if (dark) { const int pc = pm.findClip(offName); if (pc >= 0 && mechOff < pm.clips[pc].length) { pp = pm.pose(pc, std::min(mechOff, pm.clips[pc].length - 1e-3f)); if (const CockpitClip* q = cabinClips.find(offName)) for (int i = 0; i < 2; i++) hold[i] = q->hold(i, mechOff); } else if (pc >= 0) pp = pm.pose(pc, pm.clips[pc].length - 1e-3f); }
            if (!booting && !dark) {   // thrown about by a hit; and now and then he shakes out his hand
                if (pilotHit.empty()) { if (std::fabs(mech.vel.x) + std::fabs(mech.vel.z) < 0.2 && !mech.firing[0] && !mech.firing[1]) pilotHandT -= (float)dt; else pilotHandT = std::max(pilotHandT, 6.f); if (pilotHandT <= 0) { pilotHandT = 38; pilotHit = "pilot_idle_hand"; pilotHitT = 0; } }
                if (!pilotHit.empty()) { const int pc = pm.findClip(pilotHit); pilotHitT += (float)dt; if (pc < 0 || pilotHitT >= pm.clips[pc].length) { pilotHit.clear(); pilotT = 0; } else { const std::vector<double> was = pp; pp = pm.pose(pc, pilotHitT); const double in = std::min(1.f, pilotHitT / 0.08f), out = std::min(1.f, (pm.clips[pc].length - pilotHitT) / 0.15f), w = std::min(in, out); if (w < 1) { std::vector<double> mix = was; for (size_t i = 0; i < pm.parts.size(); i++) partMix(&mix[i * 9], &pp[i * 9], w, pm.parts[i].order); pp = mix; } if (const CockpitClip* q = cabinClips.find(pilotHit)) for (int i = 0; i < 2; i++) hold[i] = q->hold(i, pilotHitT); } } }
            std::vector<MeshReach> hands; pilotHands(cm, cp, pm, pp, hands, hold);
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
        const float* sun = fc.sunDir; const V3 sd{ sun[0], sun[1], sun[2] }, sc = InCabin(sd, right, back); cabinSunDir = sd; c.sun[0] = (float)sc.x; c.sun[1] = (float)sc.y; c.sun[2] = (float)sc.z; c.sun[3] = cabinSun; c.sky[1] = 0.03f + 0.47f * cabinLights.light;
        c.flash[0] = cabinFlash * 2.6f; c.flash[1] = cabinFlash * 1.7f; c.flash[2] = cabinFlash * 0.8f; const V3 ah = back * -1.0; c.ahead[0] = (float)ah.x; c.ahead[2] = (float)ah.z; c.window[0] = (float)cabinWindow.half; c.window[1] = (float)cabinWindow.top; c.window[2] = (float)cabinWindow.bottom; c.window[3] = (float)cabinWindow.z;
        ctx->UpdateSubresource(cbCockpit.Get(), 0, nullptr, &c, 0, 0); ctx->VSSetShaderResources(126, 1, cockpitNumSRV.GetAddressOf()); ctx->PSSetShaderResources(126, 1, cockpitNumSRV.GetAddressOf()); BindFrame();
        ctx->OMSetRenderTargets(depthOnly ? 0 : 1, depthOnly ? nullptr : reflRTV.GetAddressOf(), dsv.Get()); D3D11_VIEWPORT v{ 0, 0, (float)rw, (float)rh, 0, 0.002f }; ctx->RSSetViewports(1, &v); ctx->RSSetState(rsNoCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsCockpit.Get(), nullptr, 0); ctx->PSSetShader(depthOnly ? psCockpitDepth.Get() : psCockpit.Get(), nullptr, 0);
        auto draw = [&](const ModelGpu& g, const MeshModel& m) {
            const double k = 1 / m.unitScale; ChunkCB cc{ { (float)m.lo.x, (float)m.lo.y, (float)m.lo.z, 0 }, { (float)k, 0, 0, 0 }, { 0, (float)k, 0, 0 }, { 0, 0, (float)k, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0); BindModelTex(g, m.name, 1.f);
            for (const auto& part : g.parts) for (int pass = 0; pass < 2; pass++) { const GpuChunk& gc = part.second; const UINT n = pass ? gc.nC : gc.nO; if (!n) continue; UINT st = sizeof(Vtx), off = 0; ctx->IASetVertexBuffers(0, 1, pass ? gc.vbC.GetAddressOf() : gc.vbO.GetAddressOf(), &st, &off); ctx->IASetIndexBuffer(pass ? gc.ibC.Get() : gc.ibO.Get(), DXGI_FORMAT_R32_UINT, 0); ctx->DrawIndexed(n, 0, 0); } };
        if (auto i = meshModels.find(mechDef.cockpitModel); i != meshModels.end()) draw(cabinGpu, i->second); if (pilotOk) if (auto i = meshModels.find(mechDef.pilotModel); i != meshModels.end()) draw(pilotGpu, i->second);
        if (!depthOnly && !cabinGlow.empty()) {   // lamps and screens shine by themselves
            D3D11_MAPPED_SUBRESOURCE ms; if (SUCCEEDED(ctx->Map(vbCockpitGlow.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) { const size_t n = std::min<size_t>(cabinGlow.size(), 2046) / 3 * 3; memcpy(ms.pData, cabinGlow.data(), n * sizeof(PVtx)); ctx->Unmap(vbCockpitGlow.Get(), 0);
                UINT st = sizeof(PVtx), off = 0; ctx->IASetVertexBuffers(0, 1, vbCockpitGlow.GetAddressOf(), &st, &off); ctx->IASetInputLayout(layoutParticle.Get()); ctx->VSSetShader(vsCockpitGlow.Get(), nullptr, 0); ctx->PSSetShader(psCockpitGlow.Get(), nullptr, 0); ctx->PSSetShaderResources(118, 1, screenSRV.GetAddressOf()); ctx->Draw((UINT)n, 0); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsCockpit.Get(), nullptr, 0); ctx->PSSetShader(psCockpit.Get(), nullptr, 0); } }
        D3D11_VIEWPORT full{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &full);
        if (depthOnly) { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(9, 1, &n1); ctx->RSSetState(rsCull.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0); return; }
        if (waterNow) {   // sparks and smoke test against the depth without the water: the cabin goes in there too
            ID3D11ShaderResourceView* none[5] = {}; ctx->PSSetShaderResources(0, 5, none); ctx->OMSetRenderTargets(0, nullptr, depthCopyDSV.Get()); ctx->RSSetState(rsNoCull.Get()); ctx->IASetInputLayout(nullptr); ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psHudDepth.Get(), nullptr, 0);
            ctx->PSSetShaderResources(2, 1, depthSRV.GetAddressOf()); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 5, none); ctx->OMSetRenderTargets(0, nullptr, nullptr); }
        { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(9, 1, &n1); } ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), dsv.Get()); ctx->RSSetState(rsCull.Get());
    }

// ---------------------------------------------------------------- starting him up
void App::MechBootStart(bool again) {   // play begins: in his cockpit, everything dark; the pilot wakes him (Lorey's cockpit_power_on). Without a cockpit only he himself starts
        bootAgain = again; mechBoot = -1; bootKey = 0; bootSaid = false; cabinLights = CockpitLights{}; sayNext.clear(); sayWait = 0;
        const auto ci = meshModels.find(mechDef.cockpitModel); const MeshModel* cm = ci == meshModels.end() ? nullptr : &ci->second; const bool body = mechRig.m && mechRig.m->findClip("mech_power_on") >= 0;
        if (cabinClipsFor != mechDef.cabinClips + "|" + projectDir) { cabinClipsFor = mechDef.cabinClips + "|" + projectDir; cabinClips = CockpitClips{}; cabinSpots.clear(); screenFor = nullptr; std::string t; if (!mechDef.cabinClips.empty() && vfsRead(projectDir + "/" + mechDef.cabinClips, t) && !cabinClips.parse(t)) LogW("The cockpit's clips could not be read: " + mechDef.cabinClips); }
        if (!cm || cm->findClip("cockpit_power_on") < 0) { if (body || again) mech.powerOn(0.3f); MechSay({ "launch" }); return; }
        float at = 2.17f; if (const CockpitClip* q = cabinClips.find("cockpit_power_on")) for (const auto& e : q->events) if (e.second == "mech_power_on") at = e.first;
        mechBoot = 0; if (!again) { mechCockpit = true; mechCamSet = false; } cabinLights.off(); CockpitEvent("boot", true); if (body || again) mech.powerOn(at); LogI("The mech is started up" + std::string(cabinClips.by.empty() ? " (no cockpit clips .json: no lamps and sounds)" : ""));
    }
void App::CockpitEvent(const std::string& e, bool heard) {
        cabinLights.event(e); if (!heard) return; std::string n = e; if (e.rfind("screen_", 0) == 0) n = e.size() > 3 && e.substr(e.size() - 3) == "_on" ? "screen_on" : "screen_off";
        auto i = cabinClips.sounds.find(n); if (i == cabinClips.sounds.end() || i->second.empty()) return; SoundUse u; u.file = "cockpit/" + i->second[n == "key" ? bootKey++ % i->second.size() : 0]; PlaySoundIn(SND_MENUS, u, 0.7f);   // (inside with him: never muffled)
    }
void App::MechBootStep(double dt) {
        if (hg.deployed && hg.doors.shut > 0.7f) { if (mech.move == Mech::Boot) mech.t -= (float)dt; return; }   // (behind the doors: he waits for them)
        MechSayStep(dt); if (mechOff < 0 && mechBoot < 0 && !mech.hp.empty() && !mech.wreck && mech.whole(mechDef, mechDef.coreZone()) < 0.3f && (mechAlarmT -= (float)dt) <= 0) { mechAlarmT = 6; if (mechCockpit) CockpitEvent("alarm", true); }   // (now and then, never as a loop)
        if (mechBoot < 0) return; const CockpitClip* q = cabinClips.find("cockpit_power_on"); const float was = mechBoot, L = q ? q->seconds : 4.9f; mechBoot += (float)dt; const bool skip = !bootAgain && Playing() && !menuOn && (Down(VK_SPACE) || Down(VK_RETURN)) && mechBoot > 0.3f; if (skip) mechBoot = L;
        if (q) for (const auto& e : q->events) if (e.first >= was && (e.first < mechBoot || skip)) CockpitEvent(e.second, !skip);
        if (!bootSaid && mechBoot >= L * 0.8f) { bootSaid = true; MechSay({ "launch" }); }
        if (mechBoot >= L) { mechBoot = -1; cabinLights = CockpitLights{}; if (skip && mech.move == Mech::Boot) mech.place(mech.feet, mech.heading); }
    }
void App::MechSay(const std::vector<std::string>& lines) { if (sayNext.size() > 6) return; sayNext.insert(sayNext.end(), lines.begin(), lines.end()); }   // ("left_arm", "damaged": two files that make one sentence)
void App::MechSayStep(double dt) {
        sayWait -= (float)dt; if (sayWait > 0 || sayNext.empty() || paused) return; SoundUse u; u.file = "voice/sys_" + sayNext.front() + ".wav"; sayNext.erase(sayNext.begin()); if (!vfsExists(SoundsDir() + "/" + u.file)) return;
        std::shared_ptr<WavData> w = LoadSound(u.file); if (!w || w->samples.empty() || !w->rate) return; PlaySoundIn(SND_MENUS, u, 1.f); sayWait = (float)(w->samples.size() / std::max(1, (int)w->channels)) / w->rate;
    }
