// app_render.cpp : part of App (app.h)
#include "app.h"
#include "../world/mirrorrect.h"

bool App::BoxVisible(const XMMATRIX& vp, float x0, float y0, float z0, float s) {
        int out[6] = {};
        for (int i = 0; i < 8; i++) {
            XMVECTOR c = XMVector4Transform(XMVectorSet(x0 + ((i & 1) ? s : 0), y0 + ((i & 2) ? s : 0), z0 + ((i & 4) ? s : 0), 1), vp);
            float x = XMVectorGetX(c), y = XMVectorGetY(c), z = XMVectorGetZ(c), w = XMVectorGetW(c);
            out[0] += x < -w; out[1] += x > w; out[2] += y < -w; out[3] += y > w; out[4] += z < 0; out[5] += z > w;
        }
        for (int k = 0; k < 6; k++) if (out[k] == 8) return false;
        return true;
    }

float App::BloomNorm() const {   // a wider glow (the look's size) weighs the blurry levels more: keep the total about the same
        float s = std::clamp(lookState.now.bloomSize, 0.3f, 2.5f), sum = 0, w = 1; for (int k = 0; k < 6; k++, w *= s) sum += w; return 6 / std::max(sum, 0.1f);
    }

// ---------------------------------------------------------------- the frame's numbers (framesplit.h)
static size_t blockSize(int b) { size_t n = 0; for (const FramePiece& p : framePieces(b)) n += p.size; return n; }
void App::NumberBuffer(size_t size, ComPtr<ID3D11Buffer>& b, ComPtr<ID3D11ShaderResourceView>& v) {   // numbers for the shaders, read as a tbuffer
        D3D11_BUFFER_DESC d{}; d.ByteWidth = (UINT)size; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; HR(dev->CreateBuffer(&d, nullptr, b.ReleaseAndGetAddressOf()));
        D3D11_SHADER_RESOURCE_VIEW_DESC q{}; q.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; q.ViewDimension = D3D11_SRV_DIMENSION_BUFFER; q.Buffer.FirstElement = 0; q.Buffer.NumElements = (UINT)(size / 16); HR(dev->CreateShaderResourceView(b.Get(), &q, v.ReleaseAndGetAddressOf()));
    }
void App::MakeFrameBlocks() {
        NumberBuffer(blockSize(0), cbFrame, viewSRV); NumberBuffer(blockSize(1), cbRare, rareSRV); NumberBuffer(blockSize(2), tbWorld, tbWorldSRV); for (auto& w : frameWas) w.clear();
    }
void App::SetFrame(const FrameCB& f) {
        ID3D11Buffer* to[3] = { cbFrame.Get(), cbRare.Get(), tbWorld.Get() };
        for (int b = 0; b < 3; b++) {
            static thread_local std::vector<uint8_t> now; now.resize(blockSize(b)); size_t at = 0; for (const FramePiece& p : framePieces(b)) { std::memcpy(&now[at], (const uint8_t*)&f + p.at, p.size); at += p.size; }
            if (now == frameWas[b]) continue; frameWas[b] = now; ctx->UpdateSubresource(to[b], 0, nullptr, now.data(), 0, 0);
        }
    }
void App::BindFrame(bool vertex) {
        ID3D11ShaderResourceView* a[4] = { tbWorldSRV.Get(), viewSRV.Get(), rareSRV.Get(), chunkSRV.Get() }; ctx->PSSetShaderResources(120, 4, a); if (vertex) ctx->VSSetShaderResources(120, 4, a);
    }
void App::SkyParams(FrameCB& fc, float hour) {
        auto mix = [](const float a[3], const float b[3], float t, float o[3]) { for (int i = 0; i < 3; i++) o[i] = a[i] + (b[i] - a[i]) * t; };
        auto sstep = [](float a, float b, float x) { float t = std::min(1.f, std::max(0.f, (x - a) / (b - a))); return t * t * (3 - 2 * t); };
        float ang = (hour - 6) / 12 * XM_PI;                       // 0 = sunrise in the east (+X), noon high up, sunset in the west
        V3 sun = normalize(V3{ std::cos(ang), std::sin(ang), 0.35 });
        float h = (float)sun.y, day = sstep(-0.12f, 0.25f, h), low = sstep(-0.2f, 0.0f, h) * (1 - sstep(0.02f, 0.35f, h));
        bool moon = h < -0.04f; V3 L = moon ? sun * -1.0 : sun;
        fc.sunDir[0] = (float)L.x; fc.sunDir[1] = (float)L.y; fc.sunDir[2] = (float)L.z; fc.sunDir[3] = settings.shadowQuality > 0 ? 1.f : 0.f;
        const EnvLook& E = envState.now; const float atm = E.atmosphere;   // colours come from the environment you are in
        const float* sunLow = E.sunLow; const float* sunHigh = E.sunHigh; const float moonC[3] = { 0.10f, 0.13f, 0.22f };
        float sc[3]; mix(sunLow, sunHigh, sstep(0.05f, 0.45f, h), sc);
        float k = moon ? sstep(0.04f, 0.2f, -h) : sstep(-0.04f, 0.08f, h);
        const float nd = std::clamp(info.nightDark, 0.f, 1.f), nightK = 1 - day;   // dark nights: the moon, the night sky's light and the eye's help all shrink
        for (int i = 0; i < 3; i++) fc.sunColor[i] = (moon ? moonC[i] * (1 - 0.8f * nd) : sc[i]) * k;
        const float ambNight[3] = { 0.035f * (1 - 0.9f * nd), 0.05f * (1 - 0.9f * nd), 0.10f * (1 - 0.88f * nd) };
        float amb[3]; mix(ambNight, E.ambDay, day, amb); mix(amb, E.ambLow, low * 0.6f, amb);
        for (int i = 0; i < 3; i++) fc.ambient[i] = E.ambDay[i] + (amb[i] - E.ambDay[i]) * atm;   // no air: only a faint, steady light
        const float skyN = 1 - 0.7f * nd, topNight[3] = { 0.004f * skyN, 0.008f * skyN, 0.025f * skyN }, horNight[3] = { 0.02f * skyN, 0.03f * skyN, 0.07f * skyN };
        mix(topNight, E.dayTop, day, fc.skyTop); float hz[3]; mix(horNight, E.dayHorizon, day, hz); mix(hz, E.lowHorizon, low, fc.skyHorizon);
        const float glowMoon[3] = { 0.06f, 0.08f, 0.12f };
        float gl[3]; mix(E.glowDay, E.glowLow, low, gl); for (int i = 0; i < 3; i++) fc.sunGlow[i] = moon ? glowMoon[i] : gl[i] * k;
        for (int i = 0; i < 3; i++) { fc.skyTop[i] *= atm; fc.skyHorizon[i] *= atm; fc.sunGlow[i] *= atm; }
        if (atm < 0.5f && moon) for (int i = 0; i < 3; i++) fc.sunColor[i] = 0;   // in space there is no moon lighting the ground
        fc.sunGlow[3] = moon ? 2.f * atm : 40.f + 60.f * (1 - atm);
        exposure = 1.0f + 2.5f * (1 - day) * (1 - 0.9f * nd);       // the eye adjusts a little at night (dark nights: hardly)
        nightEyeLimit = 2 - 1.8f * nd * nightK;                       // eye adaptation may not brighten dark nights back up
        // weather: clouds swallow sunlight, the sky turns grey; lightning flashes light everything up
        const WeatherLook W = EffWeather(); float dim = W.dim;
        auto lum = [](const float c[3]) { return c[0] * 0.2126f + c[1] * 0.7152f + c[2] * 0.0722f; };
        for (int i = 0; i < 3; i++) fc.sunColor[i] *= (1 - dim);
        float ga = lum(fc.ambient), gt = lum(fc.skyTop), gh = lum(fc.skyHorizon);
        for (int i = 0; i < 3; i++) {
            fc.ambient[i] = (fc.ambient[i] + (ga * 0.95f - fc.ambient[i]) * dim * 0.85f) * (1 - dim * 0.55f - W.dark * 0.2f);
            fc.skyTop[i] += (gh * 0.6f - fc.skyTop[i]) * dim; fc.skyHorizon[i] += (gh * 0.75f - fc.skyHorizon[i]) * dim;
            fc.skyTop[i] *= 1 - W.dark * 0.55f; fc.skyHorizon[i] *= 1 - W.dark * 0.5f;   // storms: a dark sky
            fc.sunGlow[i] *= (1 - dim * 0.9f);
        }
        (void)gt;
        const float fl[3] = { 0.55f, 0.6f, 0.85f };
        float flash = weather.flash * atm * settings.flashes;
        for (int i = 0; i < 3; i++) { fc.ambient[i] += flash * fl[i] * 1.2f; fc.skyTop[i] += flash * fl[i] * 0.25f; fc.skyHorizon[i] += flash * fl[i] * 0.3f; }
        exposure *= 1 + dim * 0.15f;
        if (titleWorldOn) {   // (the title's night: the sky comes up with the lantern; the eye doesn't brighten it away)
            for (int i = 0; i < 3; i++) { fc.sunColor[i] *= titleSkyK; fc.ambient[i] *= titleSkyK; fc.skyTop[i] *= titleSkyK; fc.skyHorizon[i] *= titleSkyK; fc.sunGlow[i] *= titleSkyK; }
            nightEyeLimit = 1 + (nightEyeLimit - 1) * std::clamp((titleSkyK - kTitleSkyBefore) / (1 - kTitleSkyBefore), 0.f, 1.f);
        }
        nightAmount = std::max(1 - sstep(-0.25f, 0.0f, h), 1 - atm);   // in space the stars are always out
    }

void App::DrawBolt() {
        uint32_t s = weather.boltSeed; auto rnd = [&]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xFFFFFF) / 16777216.f; };
        V3 origin = weather.boltPos, cam = camPos;
        std::vector<std::pair<V3, V3>> segs; std::vector<float> widths;
        auto bolt = [&](V3 from, V3 to, int n, float jag, float w) {
            V3 prev = from;
            for (int i = 1; i <= n; i++) {
                double t = (double)i / n; V3 p = from + (to - from) * t;
                if (i < n) { p.x += (rnd() - 0.5) * jag; p.z += (rnd() - 0.5) * jag; p.y += (rnd() - 0.5) * jag * 0.3; }
                segs.push_back({ prev, p }); widths.push_back(w); prev = p;
            }
        };
        double top = 185 - origin.y;
        bolt({ (rnd() - 0.5) * 30, top, (rnd() - 0.5) * 30 }, { 0, 0, 0 }, 26, 9, 0.9f);
        size_t mainCount = segs.size();
        for (int b = 0; b < 4; b++) { V3 from = segs[(size_t)(rnd() * (mainCount - 4))].second; V3 to = from + V3{ (rnd() - 0.5) * 70, -(20 + rnd() * 50), (rnd() - 0.5) * 70 }; bolt(from, to, 10, 6, 0.45f); }
        MeshData m;
        for (size_t i = 0; i < segs.size(); i++) {
            V3 a = segs[i].first, c = segs[i].second, dir = normalize(c - a), toCam = normalize((cam - origin) - a), side = normalize(cross(dir, toCam)) * widths[i];
            uint32_t base = (uint32_t)m.v.size();
            V3 q[4] = { a - side, a + side, c + side, c - side };
            for (auto& p : q) m.v.push_back({ (float)p.x, (float)p.y, (float)p.z, 0, 0, 0, 255u, 0u });
            m.i.insert(m.i.end(), { base, base + 1, base + 2, base, base + 2, base + 3 });
        }
        Upload(m, vbBolt, ibBolt, nBolt);
        double a = weather.boltAge; float bright = (a < 0.07 || (a > 0.14 && a < 0.24)) ? 60.f : 18.f;
        bright *= (float)std::max(0.0, 1 - a / 0.45);
        ChunkCB cc{ { (float)(origin.x - cam.x), (float)(origin.y - cam.y), (float)(origin.z - cam.z), bright } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
        ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->RSSetState(rsNoCull.Get());
        ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0); ctx->PSSetShader(psBolt.Get(), nullptr, 0);
        UINT stride = sizeof(Vtx), off = 0; ctx->IASetVertexBuffers(0, 1, vbBolt.GetAddressOf(), &stride, &off); ctx->IASetIndexBuffer(ibBolt.Get(), DXGI_FORMAT_R32_UINT, 0);
        ctx->DrawIndexed(nBolt, 0, 0);
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
    }

void App::CpuMark(const char* step) {   // from here on, the processor's time goes to `step`
        g_where = step ? step : "the end of a frame"; if (frameMarks.size() < 600) frameMarks.push_back({ step, std::chrono::steady_clock::now() });
        if (!cpuT.rec) return;
        auto now = std::chrono::steady_clock::now();
        if (cpuT.cur) cpuT.acc[cpuT.cur] += std::chrono::duration<double, std::milli>(now - cpuT.t).count();
        cpuT.cur = step; cpuT.t = now;
    }

void App::CpuBegin() {
        cpuT.rec = GpuOn(); if (!cpuT.rec) { cpuT.had = false; return; }
        auto now = std::chrono::steady_clock::now(); cpuT.acc.clear();
        if (cpuT.had) cpuT.acc["window messages"] = std::chrono::duration<double, std::milli>(now - cpuT.lastEnd).count();
        cpuT.frameStart = now; cpuT.t = now; cpuT.cur = "sound and music";
    }

void App::CpuEnd() {
        if (!cpuT.rec) return;
        CpuMark(nullptr); cpuT.rec = false;
        auto now = std::chrono::steady_clock::now(); double tot = 0;
        for (auto& kv : cpuT.ms) kv.second *= 0.9;
        for (auto& kv : cpuT.acc) { cpuT.ms[kv.first] += kv.second * 0.1; tot += kv.second; }
        cpuT.total = cpuT.had ? cpuT.total * 0.9 + tot * 0.1 : tot;
        cpuT.lastEnd = now; cpuT.had = true;
    }

void App::GpuBegin() {
        gpuT.rec = false;
        if (!GpuOn()) return;
        if (!gpuT.made) {
            D3D11_QUERY_DESC qd{}; qd.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
            for (int f = 0; f < GpuTimer::F; f++) { if (FAILED(dev->CreateQuery(&qd, &gpuT.dis[f]))) return; }
            qd.Query = D3D11_QUERY_TIMESTAMP;
            for (int f = 0; f < GpuTimer::F; f++) for (int k = 0; k < GpuTimer::N; k++) if (FAILED(dev->CreateQuery(&qd, &gpuT.ts[f][k]))) return;
            gpuT.made = true;
        }
        int f = gpuT.cur;
        if (gpuT.live[f]) { if (++gpuT.age[f] < 30) return; gpuT.live[f] = false; }   // (still waiting for that one's numbers; given up after a while)
        ctx->Begin(gpuT.dis[f].Get()); gpuT.n[f] = 0; gpuT.rec = true;
    }

void App::GpuMark(const char* step) {   // from here on, the time goes to `step` (until the next mark), on both
        CpuMark(step);
        if (!gpuT.rec) return;
        int f = gpuT.cur; if (gpuT.n[f] >= GpuTimer::N) return;
        ctx->End(gpuT.ts[f][gpuT.n[f]].Get()); gpuT.name[f][gpuT.n[f]++] = step;
    }

void App::GpuEnd() {
        if (!GpuOn()) { gpuT.rec = false; return; }
        if (gpuT.rec) {   // this frame's marks are sent: wait for their numbers, the next slot records
            int f = gpuT.cur;
            if (gpuT.n[f] < GpuTimer::N) { ctx->End(gpuT.ts[f][gpuT.n[f]].Get()); gpuT.name[f][gpuT.n[f]++] = "end"; }
            ctx->End(gpuT.dis[f].Get()); gpuT.live[f] = true; gpuT.age[f] = 0; gpuT.rec = false;
            gpuT.cur = (f + 1) % GpuTimer::F;
        }
        for (int k = 0; k < GpuTimer::F; k++) {   // any finished frame: its numbers (eased, so they can be read)
            if (!gpuT.live[k]) continue;
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{};
            if (ctx->GetData(gpuT.dis[k].Get(), &dj, sizeof dj, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) continue;
            std::vector<UINT64> t(gpuT.n[k], 0); bool ok = true;
            for (int i = 0; i < gpuT.n[k] && ok; i++) ok = ctx->GetData(gpuT.ts[k][i].Get(), &t[i], sizeof(UINT64), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK;
            if (!ok) continue;
            gpuT.live[k] = false; if (dj.Disjoint || dj.Frequency == 0 || gpuT.n[k] < 2) continue;
            std::map<std::string, double> now;
            for (int i = 0; i + 1 < gpuT.n[k]; i++) if (t[i + 1] >= t[i]) now[gpuT.name[k][i]] += double(t[i + 1] - t[i]) * 1000.0 / double(dj.Frequency);
            double tot = t[gpuT.n[k] - 1] >= t[0] ? double(t[gpuT.n[k] - 1] - t[0]) * 1000.0 / double(dj.Frequency) : 0;
            if (tot > gpuWorst.ms || uiClock - gpuWorst.at > 2.5) {   // the slowest frame of the last few seconds, kept to read
                gpuWorst.ms = tot; gpuWorst.at = uiClock; gpuWorst.top.clear();
                for (auto& kv : now) gpuWorst.top.push_back({ kv.second, kv.first });
                std::sort(gpuWorst.top.rbegin(), gpuWorst.top.rend());
            }
            if (bench.on && bench.cost) { if (bench.measuring) { bench.gAcc += tot; bench.gN++; } }
            else if (bench.on && bench.t > 0.5) { bench.gms.push_back((float)tot); for (auto& kv : now) bench.gpuSum[kv.first] += kv.second; }
            if (perfCheck) { now["whole frame"] = tot; perfGpu.push_back(now); }
            for (auto& kv : gpuT.ms) kv.second *= 0.9;
            for (auto& kv : now) gpuT.ms[kv.first] += kv.second * 0.1;
            gpuT.total = gpuT.total * 0.9 + tot * 0.1;
        }
    }

float App::DrawTimeList(ImDrawList* dl, ImVec2 topRight, const char* title, const std::map<std::string, double>& ms, double total) {   // one list: its steps' milliseconds, the slowest first; returns where it ends
        std::vector<std::pair<double, std::string>> v; for (auto& kv : ms) if (kv.second > 0.02) v.push_back({ kv.second, kv.first });
        std::sort(v.rbegin(), v.rend());
        float lh = ImGui::GetTextLineHeight() + 2, w = 300 * settings.uiScale, y = topRight.y;
        int rows = std::min<int>((int)v.size(), 14);
        dl->AddRectFilled(ImVec2(topRight.x - w - 6, y - 3), ImVec2(topRight.x + 6, y + lh * (rows + 1) + 3), IM_COL32(0, 0, 0, 150), 4);
        char b[128]; snprintf(b, sizeof b, "%s  %.2f ms", title, total);
        dl->AddText(ImVec2(topRight.x - w, y), IM_COL32(200, 220, 235, 230), b); y += lh;
        double most = v.empty() ? 1 : std::max(0.5, v[0].first);
        for (int i = 0; i < rows; i++) {
            float k = (float)(v[i].first / most);
            dl->AddRectFilled(ImVec2(topRight.x - w, y + 2), ImVec2(topRight.x - w + w * 0.3f * k, y + lh - 3), v[i].first > 4 ? IM_COL32(255, 110, 90, 150) : v[i].first > 1.5 ? IM_COL32(255, 210, 100, 140) : IM_COL32(110, 230, 160, 120));
            snprintf(b, sizeof b, "%6.2f  %s", v[i].first, v[i].second.c_str());
            dl->AddText(ImVec2(topRight.x - w * 0.68f, y), IM_COL32(235, 240, 245, 235), b); y += lh;
        }
        return y + 12;
    }

void App::DrawGpuTimes(ImDrawList* dl, ImVec2 topRight) {   // under the FPS counter: where the time goes
        float y = topRight.y;
        if (!gpuT.ms.empty()) y = DrawTimeList(dl, ImVec2(topRight.x, y), "graphics card", gpuT.ms, gpuT.total);
        if (!cpuT.ms.empty()) DrawTimeList(dl, ImVec2(topRight.x, y), "processor", cpuT.ms, cpuT.total);
    }

UINT App::InstAlloc() {
        UINT i; if (!instFree.empty()) { i = instFree.back(); instFree.pop_back(); } else i = instNext++;
        if (instCpu.size() < (size_t)instNext * 4) instCpu.resize(std::max<size_t>((size_t)instNext * 4, instCpu.size() * 2));
        instCpu[(size_t)i * 4 + 3] = 1;   // (a fresh slot: fully shown - not a fade left by whoever had it before)
        return i;
    }

void App::InstSet(UINT i, double x, double y, double z) {   // (its origin from the anchor; only this one is sent)
        float* o = &instCpu[(size_t)i * 4]; o[0] = (float)(x - instAnchor.x); o[1] = (float)(y - instAnchor.y); o[2] = (float)(z - instAnchor.z); if (o[3] < 0.5f) o[3] = 1;   // (w: kept - it may be fading)
        instLo = std::min(instLo, i); instHi = std::max(instHi, i + 1);
    }

void App::InstW(UINT i, float w) { instCpu[(size_t)i * 4 + 3] = w; instLo = std::min(instLo, i); instHi = std::max(instHi, i + 1); }

double App::FadeClock() const {
        static const auto t0 = std::chrono::steady_clock::now();
        return std::fmod(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), 50000.0);
    }

void App::UpdateFades() {
        const double now = FadeClock(), F = FADE_TIME;
        auto age = [&](double t0) { double a = now - t0; if (a < -1) a += 50000; return a; };
        auto flip = [&](bool& shown, bool& fading, double& t0, bool want) {   // start going the other way (mid-fade: from where it is, no jump)
            if (shown == want) return;
            double a = fading ? std::min(F, std::max(0.0, age(t0))) : F;
            shown = want; fading = true; t0 = now - (F - a); if (t0 < 0) t0 += 50000;
        };
        auto wOf = [&](bool shown, bool fading, double t0) -> float { return fading ? (float)(shown ? 2 + t0 : 100000 + t0) : 1.f; };
        const I3 cc = chunkOf(ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z));
        // the chunks: shown unless a far copy stands in for them. All of them only when the far copies were chosen again (what they cover
        // changed); otherwise only the new ones and those mid-fade (all of them every frame was ~0.3 ms at render distance 16)
        auto doChunk = [&](const I3 c, GpuChunk& g) {
            bool want = !(lodK && lodCovered.count({ floorDiv(c.x, 2), floorDiv(c.y, 2), floorDiv(c.z, 2) }));
            if (g.fadeNew) {   // (just meshed for the first time: right around you at once - building never fades - further out it fades in)
                g.fadeNew = false; g.fadeShown = want;
                bool nearMe = std::max({ std::abs(c.x - cc.x), std::abs(c.y - cc.y), std::abs(c.z - cc.z) }) <= 2;
                g.fading = want && !nearMe && !loadingOn && !noFades; g.fadeT0 = now;
            } else { flip(g.fadeShown, g.fading, g.fadeT0, want); if (noFades) g.fading = false; }
            if (g.fading && age(g.fadeT0) >= F) g.fading = false;
            g.fadeGone = !g.fadeShown && !g.fading;
            float w = wOf(g.fadeShown, g.fading, g.fadeT0); if (instCpu[(size_t)g.inst * 4 + 3] != w) InstW(g.inst, w);
            if (g.fading) chunkFading.push_back(c);
        };
        std::vector<I3> was; was.swap(chunkFading);
        if (lodDrawGen != chunkFadeGen) { chunkFadeGen = lodDrawGen; for (auto& kv : gpu) doChunk(kv.first, kv.second); chunkFadeNew.clear(); }
        else {
            for (const I3& c : was) { auto it = gpu.find(c); if (it != gpu.end()) doChunk(c, it->second); }
            for (const I3& c : chunkFadeNew) { auto it = gpu.find(c); if (it != gpu.end() && it->second.fadeNew) doChunk(c, it->second); }
            chunkFadeNew.clear();
        }
        auto find = [&](const LodDraw& d) -> LodGroup* { auto it = lodGroups[d.k].find(d.g); return it == lodGroups[d.k].end() ? nullptr : &it->second; };
        if (lodDrawGen != lodFadeGen) {   // the far copies chosen again: what came, what went
            lodFadeGen = lodDrawGen;
            for (const LodDraw& d : lodShownList) if (LodGroup* lg = find(d)) lg->inSel = false;
            for (const LodDraw& d : lodDraw) if (LodGroup* lg = find(d)) lg->inSel = true;
            for (const LodDraw& d : lodShownList) if (LodGroup* lg = find(d)) if (!lg->inSel && lg->fadeShown) { flip(lg->fadeShown, lg->fading, lg->fadeT0, false); if (loadingOn || noFades) lg->fading = false; lodFading.push_back(d); }
            for (const LodDraw& d : lodDraw) if (LodGroup* lg = find(d)) if (!lg->fadeShown) { flip(lg->fadeShown, lg->fading, lg->fadeT0, true); if (loadingOn || noFades) lg->fading = false; lodFading.push_back(d); }
            lodShownList = lodDraw;
        }
        for (size_t i = 0; i < lodFading.size();) {   // the ones in the middle of a fade
            LodGroup* lg = find(lodFading[i]);
            if (lg && lg->fading && age(lg->fadeT0) >= F) lg->fading = false;
            if (lg) { float w = wOf(lg->fadeShown, lg->fading, lg->fadeT0); if (instCpu[(size_t)lg->inst * 4 + 3] != w) InstW(lg->inst, w); }
            if (!lg || !lg->fading) { lodFading[i] = lodFading.back(); lodFading.pop_back(); } else i++;
        }
    }

void App::UploadChunkOrigins() {   // each chunk's and far group's origin, from a fixed anchor near you (the anchor -> camera step goes in ChunkCB):
        // sent only for the ones that came (each keeps its place), all of them only when you move far from the anchor - not every frame
        V3 da = camPos - instAnchor;
        if (!instAnchorOk || std::fabs(da.x) > 1024 || std::fabs(da.y) > 1024 || std::fabs(da.z) > 1024) {
            instAnchor = { std::floor(camPos.x / 256) * 256, std::floor(camPos.y / 256) * 256, std::floor(camPos.z / 256) * 256 }; instAnchorOk = true;
            for (auto& kv : gpu) InstSet(kv.second.inst, kv.first.x * (double)CS, kv.first.y * (double)CS, kv.first.z * (double)CS);
            for (int k = 1; k <= 3; k++) { double sz = (double)(CS << k); for (auto& kv : lodGroups[k]) InstSet(kv.second.inst, kv.first.x * sz, kv.first.y * sz, kv.first.z * sz); }
            instAll = true;
        }
        instOff[0] = (float)(instAnchor.x - camPos.x); instOff[1] = (float)(instAnchor.y - camPos.y); instOff[2] = (float)(instAnchor.z - camPos.z);
        if (!instBuf || instNext > instCap) {
            instCap = std::max<UINT>(instNext * 3 / 2, 8192); instBuf.Reset(); instAll = true;
            D3D11_BUFFER_DESC d{}; d.ByteWidth = instCap * 16; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            HR(dev->CreateBuffer(&d, nullptr, &instBuf));
        }
        if (instAll) { instLo = 0; instHi = instNext; instAll = false; }
        if (instLo < instHi) {
            D3D11_BOX bx{ instLo * 16, 0, 0, instHi * 16, 1, 1 };
            ctx->UpdateSubresource(instBuf.Get(), 0, &bx, &instCpu[(size_t)instLo * 4], 0, 0);
        }
        instLo = UINT_MAX; instHi = 0;
    }

void App::SwapEyeMemory() {
        for (int k = 0; k < 2; k++) { std::swap(giHistTex[k], eye2.tex[k]); std::swap(giHistRTV[k], eye2.rtv[k]); std::swap(giHistSRV[k], eye2.srv[k]); }
        std::swap(giCur, eye2.cur); std::swap(giHistOk, eye2.ok); std::swap(histVPPrev, eye2.vpPrev); std::swap(histCamPrev, eye2.camPrev);
        for (int k = 0; k < 2; k++) std::swap(primeHist[k], eye2.pHist[k]);
        std::swap(primeCur, eye2.pCur); std::swap(primeOk, eye2.pOk); std::swap(primePrevCam, eye2.pPrevCam); std::swap(primeFrame, eye2.pFrame); std::swap(primeLastOut, eye2.pLastOut);
        std::swap(primePrevZ, eye2.pZ); std::swap(primePrevZSRV, eye2.pZSRV); std::swap(primePrevZOk, eye2.pZOk);
    }

void App::EnsureEye2() {   // (the same size as the first eye's; the PrimeScaler's memory makes itself)
        if (!giHistTex[0]) return;
        D3D11_TEXTURE2D_DESC gd; giHistTex[0]->GetDesc(&gd);
        if (eye2.tex[0]) { D3D11_TEXTURE2D_DESC ed; eye2.tex[0]->GetDesc(&ed); if (ed.Width == gd.Width && ed.Height == gd.Height) return; }
        for (int k = 0; k < 2; k++) { eye2.tex[k].Reset(); eye2.rtv[k].Reset(); eye2.srv[k].Reset(); HR(dev->CreateTexture2D(&gd, nullptr, &eye2.tex[k])); HR(dev->CreateRenderTargetView(eye2.tex[k].Get(), nullptr, &eye2.rtv[k])); HR(dev->CreateShaderResourceView(eye2.tex[k].Get(), nullptr, &eye2.srv[k])); }
        eye2.ok = false;
    }

void App::RenderWorld(ID3D11RenderTargetView* outScreen) {
        if (vrEye == 1) EnsureEye2();
        bool eyeSwap = vrEye == 1; if (eyeSwap) SwapEyeMemory();
        struct EyeBack { App& a; bool on; ~EyeBack() { if (on) a.SwapEyeMemory(); } } eyeBack{ *this, eyeSwap };
        // render scale: drawn at the world's own size into a picture of that size, fitted to the screen at the end (the HUD over it at the screen's size)
        bool temporal = PrimeOn() && upSrc.rtv && upSrc.w == std::max(16, sceneW) && upSrc.h == std::max(16, sceneH);
        bool scaledNow = (Scaled() || temporal) && upSrc.rtv; int dispW = rw, dispH = rh;
        SetTextureSharpness(temporal && sceneW < rw ? std::log2((float)sceneW / std::max(1, rw)) : 0.f);
        struct SizeBack { App& a; int w, h; bool on; ~SizeBack() { if (on) { a.rw = w; a.rh = h; } } } sizeBack{ *this, dispW, dispH, scaledNow };
        if (scaledNow) { rw = sceneW; rh = sceneH; }
        ID3D11RenderTargetView* out = scaledNow ? upSrc.rtv.Get() : outScreen;
        aspect = (float)rw / rh; camPos = player.eye();
        V3 f = player.forward();
        const bool helmetView = false;   // (no visor: a third-person game - its glass, drops and looks are off)
        if (playMode && !player.flying) { if (mechOn) MechCamera(camPos, f, std::clamp((double)ImGui::GetIO().DeltaTime, 0.0, 0.1)); else HeroCamera(camPos, f); }   // the hero, seen from behind
        float finFov = settings.fov; if (playMode && !player.flying) FinisherCamera(camPos, f, finFov);   // (a finisher: Lorey's camera)
        if (playMode && camShake > 0.001f && settings.screenShake > 0) {   // event cards, breaking things: the view shakes
            double k = std::min(1.5, (double)camShake) * settings.screenShake, tt = animTime;
            camPos += V3{ std::sin(tt * 53.1) * 0.09 * k, std::sin(tt * 61.7 + 1.3) * 0.07 * k, std::sin(tt * 47.3 + 2.1) * 0.09 * k };
            f = normalize(f + V3{ std::sin(tt * 37.9) * 0.025 * k, std::sin(tt * 43.3 + 0.7) * 0.025 * k, std::sin(tt * 31.1 + 1.9) * 0.025 * k });
        }
        V3 upv{ 0, 1, 0 };
        float fovNow = finFov;
        if (cookBake.on) {   // taking a room's reflection picture: this side of the cube, a square of 90 degrees in the middle
            static const V3 F6[6] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } }, U6[6] = { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 0, -1 }, { 0, 0, 1 }, { 0, 1, 0 }, { 0, 1, 0 } };
            int fc6 = std::clamp(cookBake.face, 0, 5); f = F6[fc6]; upv = U6[fc6];
            fovNow = aspect >= 1 ? 90.f : (float)(2 * std::atan(1.0 / aspect) * 180 / 3.14159265358979);
        }
        V3 r = normalize(cross(upv, f)), u = cross(f, r);
        if (vrEye >= 0) { camPos += r * ((vrEye == 0 ? -0.5 : 0.5) * vrIpd); fovNow = VR_SETS[vrSet].fov; }   // (VR benchmark: this eye - half the eyes' distance to its side, the headset's view angle)
        float farZ = (LodReach() + 2) * CS * 1.5f;   // (far copies: much further)
        float foeFar = 0; if (playMode) for (const auto& kv : foeMechs) if (kv.second.pic.ok) foeFar = std::max(foeFar, (float)length(kv.second.m.feet - camPos)); farZ = std::max(farZ, foeFar + 64);   // (an enemy is never too far to be seen)
        view = XMMatrixLookToLH(XMVectorZero(), XMVectorSet((float)f.x, (float)f.y, (float)f.z, 0), XMVectorSet((float)upv.x, (float)upv.y, (float)upv.z, 0));   // camera at the origin
        proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(fovNow), aspect, 0.05f, farZ);
        XMMATRIX vp = view * proj;
        FrameCB fc{}; XMStoreFloat4x4(&fc.viewProj, vp);
        {   // bounce light's memory: the frame before's view, and how far the camera moved since
            histVPNow = vp; XMStoreFloat4x4(&fc.histVP, histVPPrev);
            fc.histCam[0] = (float)(camPos.x - histCamPrev.x); fc.histCam[1] = (float)(camPos.y - histCamPrev.y); fc.histCam[2] = (float)(camPos.z - histCamPrev.z);
            double moved = std::sqrt(fc.histCam[0] * fc.histCam[0] + fc.histCam[1] * fc.histCam[1] + fc.histCam[2] * fc.histCam[2]);
            fc.histCam[3] = giHistOk && moved < 8 ? 1.f : 0.f;   // (a jump across the world: start again)
            fc.aa[2] = (float)(++frameNo % 64);
        }
        jitM = XMMatrixIdentity(); jitX = jitY = 0;
        if (temporal) {   // PrimeScaler: this frame's fraction-of-a-pixel shift (16 spots, spread evenly)
            uint32_t spots = sceneW * 2 < rw ? 32 : 16;   // (below 50%: each drawn pixel covers more screen pixels, so more spots)
            uint32_t k = (vrEye >= 0 ? frameNo / 2 : frameNo) % spots + 1;   // (VR: each eye goes through all the spots)
            jitX = Halton(k, 2) - 0.5f; jitY = Halton(k, 3) - 0.5f;
            jitM = XMMatrixTranslation(2 * jitX / rw, -2 * jitY / rh, 0); vp = vp * jitM; XMStoreFloat4x4(&fc.viewProj, vp);
        }
        SkyParams(fc, settings.timeOfDay);
        float fogEnd = LodReach() * CS * 0.95f;
        fc.fogRange[3] = foeFar > fogEnd * 0.6f ? 0.6f : 0.f;   // (an enemy out in the haze: it stays thin enough to see him)
        cullFar = fogEnd + 32;   // objects past the fog are not drawn (a little extra: tall ones still cast their shadows inward)
        fc.fogRange[0] = fogEnd * 0.45f; fc.fogRange[1] = fogEnd; fc.fogRange[2] = exposure * std::clamp(settings.brightness, 0.3f, 2.5f);
        camFwdNow = f; fc.camF[0] = (float)f.x; fc.camF[1] = (float)f.y; fc.camF[2] = (float)f.z; fc.camR[0] = (float)r.x; fc.camR[1] = (float)r.y; fc.camR[2] = (float)r.z;
        fc.camU[0] = (float)u.x; fc.camU[1] = (float)u.y; fc.camU[2] = (float)u.z; fc.proj[0] = std::tan(XMConvertToRadians(vrEye >= 0 || finCamW > 0 ? fovNow : settings.fov) * 0.5f); fc.proj[1] = aspect;

        GpuMark("setup: block and object copies for rays");
        // ---- shadow map: the world seen from the sun, around the camera
        int wantShadow = settings.shadowQuality <= 0 ? 0 : std::clamp(settings.shadowRes, 512, 8192);
        if (wantShadow != shadowWant) { shadowWant = wantShadow; MakeShadowMap(wantShadow); }   // (shadowSize: what the card had room for)
        bool shadows = shadowSize > 0 && fc.sunDir[3] > 0;
        XMMATRIX svp = XMMatrixIdentity(); XMMATRIX cvp[CASCADES]; bool cascUpd[CASCADES] = { false, false, false, false }, cascRedo[CASCADES] = { false, false, false, false }, cascSwap[CASCADES] = { false, false, false, false };   // cascRedo: its kept still part drawn again
        if (!shadows) { for (bool& v : cascValid) v = false; for (bool& o : cascStaticOk) o = false; }
        if (vrEye != 1) shadowTick++;   // (once a frame - in VR the first eye's: the staggered maps keep their rhythm)
        {   // something hidden or shown by an event, or broken: the kept maps keep still things' shadows - drawn again
            uint64_t h = evHidden.size() * 1000003ull + brkGone.size(); for (uint32_t id : evHidden) h += id * 0x9E3779B97F4A7C15ull; for (uint32_t id : brkGone) h += (id + 7) * 0xC2B2AE3D27D4EB4Full;
            if (h != cascHidSig) { cascHidSig = h; for (bool& o : cascStaticOk) o = false; }
        }
        if (shadows) {   // four cascades around the camera: sharp near you, coarser farther out (blended where they meet)
            float reach = (float)sunMapReach(std::clamp(settings.shadowDistance, 24.f, 512.f), settings.renderDistance, CS);   // (only blocks throw shadows, no far copies: farther out the maps would be empty, and all of them coarser)
            const bool slices = cascNext && cascStatic && !noFades && vrEye < 0 && !cookBake.on && info.lightStyle != LightStyle::Hunters; if (!slices && !cookBake.on) sunBuild.on = false; std::vector<SunMapState> sunMaps(CASCADES);
            const float split[CASCADES] = { 0.08f, 0.2f, 0.45f, 1.0f };
            FrameCB mapSun = fc; if (bench.driver && bench.on) { SkyParams(mapSun, drv.maps); }   // (the driver test: the maps' sun apart from the light's)
            V3 L{ mapSun.sunDir[0], mapSun.sunDir[1], mapSun.sunDir[2] }, up = std::fabs(L.y) > 0.99 ? V3{ 0, 0, 1 } : V3{ 0, 1, 0 };
            V3 zx = L * -1.0, xx = normalize(cross(up, zx)), yx = cross(zx, xx);
            {   // how far outside a map things may still shadow into it: about how long a tall tree's (24 blocks) shadow is at this sun - 16 blocks at
                // midday, the full margin with a low sun (64 everywhere drew ~93 blocks around you into the nearest map every frame)
                float sinE = std::clamp((float)L.y, 0.05f, 1.f), tanE = sinE / std::sqrt(std::max(1e-4f, 1 - sinE * sinE));
                sunCasterMargin = std::clamp(24.f / tanE, 16.f, SUN_CASTER_MARGIN);
            }
            XMMATRIX lv = XMMatrixLookToLH(XMVectorSet((float)L.x * 300, (float)L.y * 300, (float)L.z * 300, 1), XMVectorSet((float)zx.x, (float)zx.y, (float)zx.z, 0), XMVectorSet((float)up.x, (float)up.y, (float)up.z, 0));
            const V3 anchor{ std::floor(camPos.x / 64) * 64, std::floor(camPos.y / 64) * 64, std::floor(camPos.z / 64) * 64 }; double px = dot(camPos - anchor, xx), py = dot(camPos - anchor, yx);   // (the maps' pixels held fast near you: as the sun turns they turn about here, not about the world's far middle)
            for (int c = 0; c < CASCADES; c++) {
                float R = std::max(10.f, reach * split[c]);
                double texel = 2.0 * R / shadowSize;   // keep each map's pixels fixed to the world: no shimmering
                float mx = (float)(px - std::floor(px / texel) * texel), my = (float)(py - std::floor(py / texel) * texel);
                cvp[c] = lv * XMMatrixTranslation(mx, my, 0) * XMMatrixOrthographicLH(2 * R, 2 * R, 1, 600);
                // staggered: the nearest map every frame, the next every 2nd, then every 4th and 8th (never two far ones in one frame). An older
                // map stays right: it remembers where the camera was when it was drawn. Drawn now anyway: moved far, the sun moved, sizes changed
                static const int period[CASCADES] = { 1, 2, 4, 8 }, phase[CASCADES] = { 0, 0, 1, 3 };
                if (sunBuild.on && sunBuild.c == c) {   // the slices are all in: from this frame on it is the map (copied over below)
                    if (sunBuild.R != R || sunBuild.size != shadowSize || !cascStaticOk[c]) sunBuild.on = false;
                    else if (sunBuild.ready && slices) { cascVPs[c] = sunBuild.vp; cascCam[c] = sunBuild.cam; cascSun[c] = sunBuild.sun; cascAdd[c] = std::move(sunBuild.add); if (sunBuild.edited) cascEdit[c] = true; else cascEdit[c] = false; cascFullAt[c] = shadowTick; cascSwap[c] = true; sunBuild.on = false; sunSwaps++; }
                }
                V3 mvd = camPos - cascCam[c]; double moved = std::sqrt(mvd.x * mvd.x + mvd.y * mvd.y + mvd.z * mvd.z);
                const double sunCos = cascSun[c].x * L.x + cascSun[c].y * L.y + cascSun[c].z * L.z; bool sunMoved = sunCos < (slices ? 0.99978 : 0.999994);   // (with slices: only when it jumped - the clock was turned)
                sunMaps[c] = { cascStaticOk[c] && cascValid[c], length(cross(cascSun[c], L)), moved, R, texel };   // (0.2 degrees: small steps, the shadows creep instead of jumping; every ~4 s in a 2-hour day)
                bool shareEye = vrEye == 1 && cascValid[c] && cascSize == shadowSize && cascR0[c] == R && !sunMoved;   // (VR: the second eye sees the first eye's maps - drawn once)
                bool mustMove = !cascValid[c] || cascSize != shadowSize || cascR0[c] != R || moved > R * 0.2;   // (the map itself: drawn again where you are now)
                bool timer = noFades || (int)(shadowTick % (uint64_t)period[c]) == phase[c];   // (pictures: every map on time - a far map's new chunks wait for its beat, up to 8 frames)
                if (!cascStatic) {   // (no room for kept maps: all of each map on its beat)
                    cascUpd[c] = !shareEye && (mustMove || sunMoved || timer); cascRedo[c] = cascUpd[c];
                } else {   // every map's blocks kept (the near one too: it was drawn whole every frame) - drawn whole again only when you moved far, the sun moved or
                           // blocks changed in it; chunks that only came or got new light are drawn on top at its beat; on each beat, what moves
                    auto inMap = [&](const V3& p) { V3 d = p - cascCam[c]; double ax = dot(d, xx), ay = dot(d, yx);   // (and near enough to cast into it: see SUN_CASTER_MARGIN)
                        return std::fabs(ax) < R + CS * 1.5 && std::fabs(ay) < R + CS * 1.5 && d.x * d.x + d.y * d.y + d.z * d.z < (R + sunCasterMargin + CS) * (R + sunCasterMargin + CS); };
                    auto mid = [](const I3& q) { return V3{ (q.x + 0.5) * CS, (q.y + 0.5) * CS, (q.z + 0.5) * CS }; };
                    for (const I3& q : meshesAdded) if (inMap(mid(q))) cascAdd[c].push_back(q);
                    for (const I3& q : meshesEdited) if (inMap(mid(q))) { cascAdd[c].push_back(q); cascEdit[c] = true; }   // (what it gained shows at once; what it lost, when drawn whole)
                    if (sunBuild.on && sunBuild.c == c) {   // (what came or changed since its slices began)
                        auto inNext = [&](const V3& p) { V3 d = p - sunBuild.cam; const double far_ = R + sunBuild.margin + CS; return dot(d, d) < far_ * far_; };
                        for (const I3& q : meshesAdded) if (inNext(mid(q))) sunBuild.add.push_back(q);
                        for (const I3& q : meshesEdited) if (inNext(mid(q))) { sunBuild.add.push_back(q); sunBuild.edited = true; }
                    }
                    static const uint64_t fullGap[CASCADES] = { 0, 24, 48, 96 };   // (blocks taken away out there: their old shadow stays at most ~0.25 / 0.5 / 1 s)
                    bool whole = !cascStaticOk[c] || meshesChanged.size() >= 512 || cascAdd[c].size() > 256;   // (a whole new world around you: all of it)
                    bool soon = (sunMoved || (cascEdit[c] && shadowTick - cascFullAt[c] >= fullGap[c])) && timer;   // (on its own beat: two far maps are never drawn whole in one frame)
                    cascRedo[c] = !shareEye && (mustMove || whole || soon);
                    cascUpd[c] = !shareEye && (cascRedo[c] || timer || cascSwap[c]); if (cascRedo[c]) { cascSwap[c] = false; if (sunBuild.on && sunBuild.c == c) sunBuild.on = false; }
                    if (cascRedo[c]) { cascAdd[c].clear(); cascEdit[c] = false; cascFullAt[c] = shadowTick; }
                }
                if (cascRedo[c]) { XMStoreFloat4x4(&cascVPs[c], cvp[c]); cascCam[c] = camPos; cascR0[c] = R; cascSun[c] = L; cascValid[c] = true; }
                V3 dc = camPos - cascCam[c];
                XMMATRIX now = XMMatrixTranslation((float)dc.x, (float)dc.y, (float)dc.z) * XMLoadFloat4x4(&cascVPs[c]);   // (today's camera-relative position -> that map)
                XMStoreFloat4x4(&fc.cascVP[c], now); fc.cascR[c] = R; fc.cascTexel[c] = (float)texel;
                if (c == CASCADES - 1) svp = now;
                cvp[c] = now;   // (drawn with the map's own placing: moving things on a kept map land where its blocks are)
            }
            cascSize = shadowSize;
            if (slices && !sunBuild.on) if (const int c = sunMapNext(sunMaps); c >= 0 && !cascRedo[c] && !cascSwap[c]) {   // the next one to draw: as seen from where you are now
                const float R = sunMaps[c].reach; const double texel = sunMaps[c].texel; const float mx = (float)(px - std::floor(px / texel) * texel), my = (float)(py - std::floor(py / texel) * texel);
                sunBuild = SunBuild{}; SunBuild& b = sunBuild; b.on = b.fresh = true; b.c = c; b.cam = camPos; b.sun = L; b.R = R; b.margin = sunCasterMargin; b.size = shadowSize; const XMMATRIX m = lv * XMMatrixTranslation(mx, my, 0) * XMMatrixOrthographicLH(2 * R, 2 * R, 1, 600); XMStoreFloat4x4(&b.vp, m);
                const double far_ = R + b.margin + CS;
                for (const auto& kv : gpu) { const GpuChunk& g = kv.second; if (!g.nO && !g.nC) continue; const V3 o{ kv.first.x * (double)CS - camPos.x, kv.first.y * (double)CS - camPos.y, kv.first.z * (double)CS - camPos.z }, mid = o + V3{ 8, 8, 8 }; if (dot(mid, mid) > far_ * far_ || !BoxVisible(m, (float)o.x, (float)o.y, (float)o.z, (float)CS)) continue; if (g.nO) b.list.push_back({ kv.first, 0 }); if (g.nC) b.list.push_back({ kv.first, 1 }); }
                std::stable_sort(b.list.begin(), b.list.end(), [](const auto& a, const auto& z) { return a.second < z.second; });
            }
            if (shotDir.size() && !cascLogged) { cascLogged = true; char b[160]; snprintf(b, sizeof b, "shadow cascades: %.0f / %.0f / %.0f / %.0f blocks, near pixel %.3f blocks", fc.cascR[0], fc.cascR[1], fc.cascR[2], fc.cascR[3], fc.cascTexel[0]); Log(b); }
            fc.shadowInfo[0] = 1.f / shadowSize; fc.shadowInfo[1] = fc.cascR[CASCADES - 1]; fc.shadowInfo[2] = fc.cascTexel[0] * 1.5f; fc.shadowInfo[3] = 1.6f;
            fc.shadow2[0] = (float)std::clamp(settings.shadowSoft, 0, 2); fc.shadow2[1] = std::clamp(settings.shadowSoftness, 0.1f, 4.f);
            if (info.lightStyle == LightStyle::UE) { fc.shadow2[0] = 2; fc.shadow2[1] = std::max(fc.shadow2[1], 1.2f); }   // UE: shadows soft like real sunlight
            fc.surf[0] = std::clamp(settings.bumps, 0.f, 3.f); fc.surf[1] = std::clamp(settings.coat, 0.f, 3.f); fc.surf[2] = settings.materials ? 1.f : 0.f;
        } else fc.sunDir[3] = 0;
        XMStoreFloat4x4(&fc.shadowVP, svp);
        // volumetrics: where the camera is (wrapped, the cloud noise repeats every 14400 blocks), cloud cover, fog for this hour
        const double wrapP = 14400.0;
        // (centred: -7200 .. +7200 - wrapped from 0 up, stepping over x or z = 0 jumped the shader's world from 0 to 14400:
        //  the clouds repeat every 14400 blocks, but the grass blades, water and puddles don't, and they jumped to another spot of their patterns)
        fc.camPos[0] = (float)(camPos.x - std::round(camPos.x / wrapP) * wrapP); fc.camPos[1] = (float)camPos.y; fc.camPos[2] = (float)(camPos.z - std::round(camPos.z / wrapP) * wrapP);
        float hr = settings.timeOfDay, morning = std::exp(-std::pow((hr - 6.8f) / 1.5f, 2.f)), evening = std::exp(-std::pow((hr - 20.f) / 2.f, 2.f));
        const WeatherLook W = EffWeather(); const EnvLook& E = envState.now;
        {   // rain where you are: open sky above you (no roof within 48 blocks)
            bool open = true; int cx = (int)std::floor(camPos.x), cy = (int)std::floor(camPos.y), cz = (int)std::floor(camPos.z);
            for (int y = cy + 2; y < cy + 48 && open; y++) { BlockId b = world->get(cx, y, cz); if (b != AIR && b != UNKNOWN && world->reg.get(b).render == Render::Opaque) open = false; }
            reflRain = open ? std::clamp(W.rain, 0.f, 1.f) : 0.f;
        }
        fc.volume[0] = settings.cloudCover <= 0 ? 0.f : std::min(1.f, W.cover * settings.cloudCover / 0.5f);
        fc.volume[1] = settings.groundFog * ((0.002f + 0.009f * morning + 0.003f * evening) * W.fog + 0.004f * (W.rain + W.snow)) * E.atmosphere;
        {   // the fog in the hills
            const HillFog& H = info.hillFog; const float k = settings.groundFog <= 0 || world->liquidAt(camPos) ? 0.f : H.now(hr, std::max(W.rain, W.snow), weather.wetness, W.fog) * E.atmosphere;
            fc.hill[0] = (0.06f * k * k + 0.014f * k) * H.denser(); fc.hill[1] = H.low; fc.hill[2] = std::max(H.high, H.low + 2); fc.hill[3] = std::clamp(H.cover, 0.f, 1.f);
            const double P = H.period(), way = cloudTime * 0.9 * H.drift / P; fc.hill2[0] = (float)(1 / P); fc.hill2[1] = (float)std::fmod(way, 1.0); fc.hill2[2] = (float)std::fmod(way * 0.4, 1.0); fc.hill2[3] = H.billows();
        }
        fc.env[0] = E.atmosphere; fc.env[1] = E.shimmer; fc.env[2] = 0; fc.env[3] = E.haze * std::max(0.f, settings.groundFog);
        fc.envPart[0] = E.particleKind; fc.envPart[1] = E.particleAmount; fc.envPart[2] = (float)world->liquidAt(camPos);   // under water / in lava
        for (int i = 0; i < 3; i++) fc.envPartColor[i] = E.particleColor[i];
        fc.volume[2] = (float)std::fmod(cloudTime, 4800.0); fc.volume[3] = settings.cloudShadows ? 1.f : 0.f;
        {   // the camera's speed, smoothed (rain slants toward you when you run); a jump (teleport, a new world) counts as standing still
            double dtc = precipTime - rainCamT; V3 mv = camPos - rainCamLast;
            if (rainCamT >= 0 && dtc > 1e-4) {
                V3 v = mv * (1 / dtc); if (v.x * v.x + v.y * v.y + v.z * v.z > 60 * 60) v = V3{ 0, 0, 0 };
                double k = 1 - std::exp(-dtc * 8); rainCamVel = rainCamVel + (v - rainCamVel) * k;
            }
            if (dtc > 1e-4 || rainCamT < 0) { rainCamLast = camPos; rainCamT = precipTime; }
            fc.rainX[0] = (float)rainCamVel.x; fc.rainX[1] = (float)rainCamVel.y; fc.rainX[2] = (float)rainCamVel.z; fc.rainX[3] = gustNow;
        }
        fc.precip[0] = (float)precipTime; fc.precip[1] = (float)std::fmod(precipWindX, 3600.0); fc.precip[2] = (float)std::fmod(precipWindZ, 3600.0);   // (3600: a whole number of every box's widths at every wind push: no jump)
        fc.depth[0] = 0.05f; fc.depth[1] = farZ; fc.depth[2] = (float)rw; fc.depth[3] = (float)rh;
        fc.clipPlane[3] = 1;   // nothing cut away (except while drawing a mirror's view)
        CpuMark("setup: mirrors and probes");
        lastMirror = settings.reflections > 0 && !settings.reflectWater ? world->nearestMirror(camPos, f, 48) : MirrorPlane{};   // (where the camera looks - a cutscene's too, not the player's)
        fc.planar[0] = 0;
        {   // the least light in closed spaces (true darkness), and how big the reflections are traced
            float ml = info.trueDark ? std::clamp(info.minLight, 0.f, 1.f) : 0.f; V3 mc = Linear(info.minLightColor);
            fc.aa[0] = settings.antiAlias >= 2 ? 12.f : 8.f; fc.aa[1] = settings.antiAlias >= 2 ? 1.f : 0.85f;
            fc.aa[3] = (float)(settings.pixelShadows == 16 || settings.pixelShadows == 32 ? settings.pixelShadows : 0);   // pixelated shadows
            probesOn = settings.rayTracing && settings.probes > 0 && voxReady;
            if (probesOn) {   // light probes: the grid around you, in whole probe steps (so they stay put in the world as you move)
                int S = settings.probes >= 2 ? 2 : 4; EnsureProbes(S);
                int bx = (int)std::floor(camPos.x / S) - 16, by = (int)std::floor(camPos.y / S) - 8, bz = (int)std::floor(camPos.z / S) - 16;
                auto md = [](int a, int m) { return ((a % m) + m) % m; };
                int K = settings.probes >= 2 ? 24 : 32;   // (frames for a full round: bounce light changes slowly - and each probe blends in its new rays softly anyway)
                fc.probeO[0] = (float)(bx * (double)S - camPos.x); fc.probeO[1] = (float)(by * (double)S - camPos.y); fc.probeO[2] = (float)(bz * (double)S - camPos.z); fc.probeO[3] = (float)S;
                fc.probeB[0] = (float)bx; fc.probeB[1] = (float)by; fc.probeB[2] = (float)bz;
                fc.probeM[0] = (float)md(bx, 32); fc.probeM[1] = (float)md(by, 16); fc.probeM[2] = (float)md(bz, 32); fc.probeM[3] = (float)(frameNo % K);
                fc.probeP[0] = 1; fc.probeP[1] = settings.probes >= 2 ? 8.f : 6.f; fc.probeP[2] = (float)K; fc.probeP[3] = settings.probes >= 2 ? 32.f : 44.f;
            }
            fc.minLight[0] = (float)mc.x * ml * 0.45f; fc.minLight[1] = (float)mc.y * ml * 0.45f; fc.minLight[2] = (float)mc.z * ml * 0.45f; fc.minLight[3] = ReflScale();
        }
        if (!lastMirror.valid && settings.reflections > 0 && settings.planarFloors) { lastMirror = FloorMirror(); fc.planar[0] = lastMirror.valid ? 1.f : 0.f; }
        ScreenRect mirrorRect; bool mirrorCut = false;   // a lake: where on the screen it can show. Only that much of the mirrored world is drawn - nothing when no water is in view
        if (fc.planar[0] > 0.5f && floorWater && mirrorNarrow) {
            XMFLOAT4X4 v4; XMStoreFloat4x4(&v4, vp); const double h = lastMirror.coord;
            for (auto& kv : gpu) {
                const I3& c = kv.first; if (!kv.second.nW || kv.second.fadeGone || h < c.y * (double)CS - 0.3 || h > (c.y + 1) * (double)CS + 0.3 || hizHiddenChunks.count(c)) continue;
                const float x = (float)(c.x * (double)CS - camPos.x), z = (float)(c.z * (double)CS - camPos.z), y = (float)(h - camPos.y);
                mirrorRect.addSquare(&v4._11, x - 0.5f, z - 0.5f, (float)CS + 1, y - 0.25f); mirrorRect.addSquare(&v4._11, x - 0.5f, z - 0.5f, (float)CS + 1, y + 0.25f); if (mirrorRect.whole()) break;
            }
            mirrorRect.widen(0.11f); mirrorCut = mirrorRect.any && !mirrorRect.whole(); if (!mirrorRect.any) { lastMirror = MirrorPlane{}; fc.planar[0] = 0; }
        }
        fc.planar[2] = reflRain > 0.3f ? 0.5f : 1.f;   // the mirror view's size (of its half-size picture): a quarter in the rain - the ripples blur it anyway   // no mirror block: the shiny floor or water near you
        if (lastMirror.valid) {
            float n[3] = { 0, 0, 0 }; n[lastMirror.axis] = (float)lastMirror.sign;
            double camA = lastMirror.axis == 0 ? camPos.x : lastMirror.axis == 1 ? camPos.y : camPos.z;
            for (int i = 0; i < 3; i++) fc.mirror[i] = n[i];
            fc.mirror[3] = (float)(-(lastMirror.coord - camA) * lastMirror.sign);   // plane in camera-relative space: dot(n, p) + w = 0
        }
        fc.refl[3] = lastMirror.valid ? 1.f : 0.f;
        CpuMark("setup: block and object copies for rays");
        fc.ao[0] = settings.ambientOcclusion > 0 ? 1.f : 0.f; fc.ao[1] = settings.ambientOcclusion >= 2 ? 3.0f : 2.0f;
        fc.ao[2] = std::clamp(settings.aoStrength, 0.f, 3.f) * (info.lightStyle == LightStyle::UE ? 1.4f : 1.f); fc.ao[3] = settings.ambientOcclusion >= 2 ? 20.f : 12.f;   // (UE: deeper corners)
        fc.refl[0] = settings.reflections <= 0 ? 0.f : settings.reflectWater ? 0.75f : 1.f;   // (0.75: only water)
        fc.refl[1] = settings.reflections >= 2 ? 48.f : 28.f; fc.refl[2] = settings.reflections >= 2 ? 160.f : 72.f;
        {   // in the rain: the rays reach half as far (ripples blur them, the rain hides what's far) - and never past the fog
            float rk = 1 - 0.5f * reflRain; fc.refl[1] = std::max(16.f, fc.refl[1] * rk); fc.refl[2] = std::min(fc.refl[2] * rk, fc.fogRange[1]); }
        fc.extra[0] = nightAmount * (1 - W.cover * 0.8f); fc.extra[1] = std::min(0.9f, 0.15f * std::max(0.f, settings.bloom) * std::max(0.f, lookState.now.bloom) * BloomNorm() * (info.lightStyle == LightStyle::Hunters ? 0.5f : 1.f)); fc.extra[2] = settings.swaying ? 0.5f + W.wind : 0.f; fc.extra[3] = 1;   // (PRIME's big glow comes from glowing things shining brighter - more of this blurs the whole picture grey)
        // "what is above" map: only needed while it rains/snows or surfaces are wet/snowy
        bool skyMap = W.rain > 0.01f || W.snow > 0.01f || weather.wetness > 0.01f || weather.snowCover > 0.01f || (E.particleKind > 7.5f && E.particleAmount > 0.01f);   // (the dark zones' squares rise from the ground: they need it too)
        XMMATRIX skyvp = XMMatrixIdentity(); bool skyRender = false;
        if (skyMap) {   // (redrawn every 4 frames or after moving 8 blocks; in between the last one, shifted to the camera - what's above barely changes)
            V3 dm = camPos - skyCam; skyAge++;
            if (skyAge >= 4 || std::fabs(dm.x) > 8 || std::fabs(dm.z) > 8 || std::fabs(dm.y) > 32 || !meshesEdited.empty()) {
                const float R = 64; double texel = 2.0 * R / 512, px = camPos.x, pz = camPos.z;
                float mx = (float)(px - std::floor(px / texel) * texel), mz = (float)(pz - std::floor(pz / texel) * texel);
                skyBase = XMMatrixLookToLH(XMVectorSet(0, 300, 0, 1), XMVectorSet(0, -1, 0, 0), XMVectorSet(0, 0, 1, 0)) * XMMatrixTranslation(mx, mz, 0) * XMMatrixOrthographicLH(2 * R, 2 * R, 1, 700);
                skyCam = camPos; skyAge = 0; skyRender = true; dm = { 0, 0, 0 };
            }
            skyvp = XMMatrixTranslation((float)dm.x, (float)dm.y, (float)dm.z) * skyBase;
        } else skyAge = 1000;
        XMStoreFloat4x4(&fc.skyVP, skyvp);
        // the water map (water's tops from above, 128 x 128 blocks around you): caustics under and above the water, light shafts under it
        bool underWater = fc.envPart[2] > 0.5f && fc.envPart[2] < 1.5f;
        bool waterMap = settings.waterCaustics > 0 || settings.waterFoam || (settings.waterShafts && underWater);
        XMMATRIX watervp = XMMatrixIdentity(); bool waterRender = false;
        if (waterMap) {   // (the same: every 4 frames or after moving)
            V3 dm = camPos - waterCam; waterAge++;
            if (waterAge >= 4 || std::fabs(dm.x) > 8 || std::fabs(dm.z) > 8 || std::fabs(dm.y) > 32 || !meshesEdited.empty()) {
                const float R = 64; double texel = 2.0 * R / 512, px = camPos.x, pz = camPos.z;
                float mx = (float)(px - std::floor(px / texel) * texel), mz = (float)(pz - std::floor(pz / texel) * texel);
                waterBase = XMMatrixLookToLH(XMVectorSet(0, 300, 0, 1), XMVectorSet(0, -1, 0, 0), XMVectorSet(0, 0, 1, 0)) * XMMatrixTranslation(mx, mz, 0) * XMMatrixOrthographicLH(2 * R, 2 * R, 1, 700);
                waterCam = camPos; waterAge = 0; waterRender = true; dm = { 0, 0, 0 };
            }
            watervp = XMMatrixTranslation((float)dm.x, (float)dm.y, (float)dm.z) * waterBase;
        } else waterAge = 1000;
        XMStoreFloat4x4(&fc.waterVP, watervp);
        fc.water[0] = (float)settings.waterCaustics; fc.water[1] = settings.waterCausticsAbove ? 1.f : 0.f; fc.water[2] = waterMap ? 1.f : 0.f; fc.water[3] = settings.waterShafts ? 1.f : 0.f;
        for (int i = 0; i < 4; i++) { fc.visFx[i] = 0; fc.visFx2[i] = 0; fc.visSplat[i] = 0; }   // (no visor glass)
        fc.water2[0] = settings.waterFoam ? 1.f : 0.f; fc.water2[1] = settings.visorDrops && helmetView ? visorWet : 0.f; fc.water2[2] = settings.causticStrength; fc.water2[3] = settings.visorDrops && helmetView ? visorRain : 0.f;
        bool occRender = false;
        if (info.trueDark) {   // the roofs map: redrawn every few frames or after moving; in between it is shifted to the camera
            V3 dm = camPos - occCam; occAge++;
            if (occAge >= 4 || std::fabs(dm.x) > 24 || std::fabs(dm.z) > 24 || std::fabs(dm.y) > 48) {
                const float R = 128; double texel = 2.0 * R / 1024, px = camPos.x, pz = camPos.z;
                float mx = (float)(px - std::floor(px / texel) * texel), mz = (float)(pz - std::floor(pz / texel) * texel);
                occBase = XMMatrixLookToLH(XMVectorSet(0, 300, 0, 1), XMVectorSet(0, -1, 0, 0), XMVectorSet(0, 0, 1, 0)) * XMMatrixTranslation(mx, mz, 0) * XMMatrixOrthographicLH(2 * R, 2 * R, 1, 700);
                occCam = camPos; occAge = 0; occRender = true; dm = { 0, 0, 0 };
            }
            XMStoreFloat4x4(&fc.occVP, XMMatrixTranslation((float)dm.x, (float)dm.y, (float)dm.z) * occBase);
            fc.occ[0] = 1; fc.occ[1] = camOpen;
        } else { fc.occ[0] = 0; fc.occ[1] = 1; occAge = 1000; }
        fc.occ[2] = std::max(0.f, settings.godrays);   // (z: the light shafts' strength)
        {   // the look's air
            const ColorLook& lk = lookState.now; float atm = std::max(0.15f, envState.now.atmosphere);
            fc.lookFog[0] = std::max(0.f, lk.fog) * atm; fc.lookFog[1] = lk.fogHeight; fc.lookFog[2] = std::max(0.f, lk.fogThin); fc.lookFog[3] = std::max(0.f, lk.lightFog) * (settings.lightFog ? 1.f : 0.f);
            for (int k = 0; k < 3; k++) fc.lookFogCol[k] = std::pow(((lk.fogColor >> (16 - 8 * k)) & 255) / 255.f, 2.2f);
            fc.lookFogCol[3] = std::max(0.f, lk.fogGlow);
            fc.gi[0] = settings.bounce > 0 ? std::max(0.f, lk.bounce) : 0.f; fc.gi[1] = settings.bounce >= 2 ? 6.f : 4.f;
            fc.skyVol[0] = (float)(skyVolOrigin.x - camPos.x); fc.skyVol[1] = (float)(skyVolOrigin.y - camPos.y); fc.skyVol[2] = (float)(skyVolOrigin.z - camPos.z);
            fc.skyVol[3] = info.trueDark && skyVolValid ? 1.f : 0.f;
            {   // reflection rays' blocks
                auto md = [](int a, int m) { return ((a % m) + m) % m; };
                fc.voxO[0] = (float)(voxC0.x * (double)CS - camPos.x); fc.voxO[1] = (float)(voxC0.y * (double)CS - camPos.y); fc.voxO[2] = (float)(voxC0.z * (double)CS - camPos.z);
                fc.voxO[3] = std::min((settings.reflections >= 2 ? 300.f : 190.f) * (1 - 0.5f * reflRain), std::max(64.f, fc.fogRange[1]));   // (the rain and the fog: see above)
                fc.voxM[0] = (float)md(voxC0.x * CS, VCX * CS); fc.voxM[1] = (float)md(voxC0.y * CS, VCY * CS); fc.voxM[2] = (float)md(voxC0.z * CS, VCZ * CS);
                fc.voxM[3] = voxReady ? (float)(1 + (settings.rayTracing && settings.rtReflect ? 2 : 0) + (settings.rayTracing && settings.rtShadows ? 4 : 0)) : 0.f;   // what may step through it: 1 the copy is there, 2 reflections, 4 lamp shadows
            CpuMark("setup: object copies for rays");
            if (settings.rtObjects) UpdateObjectVoxels(); else objVoxCount = 0;
            CpuMark("setup: block and object copies for rays");
            fc.planar[1] = (float)objVoxCount;
            for (int k = 0; k < 8; k++) { fc.splash[k][3] = -1; if (k < (int)splashes.size()) { V3 r = splashes[k].pos - camPos; fc.splash[k][0] = (float)r.x; fc.splash[k][1] = (float)r.y; fc.splash[k][2] = (float)r.z; fc.splash[k][3] = splashes[k].t; } }
            }
        }
        fc.weather[0] = W.rain; fc.weather[1] = W.snow; fc.weather[2] = W.dark; fc.weather[3] = weather.wetness * E.atmosphere;
        fc.blocks[0] = settings.connectTextures ? 1.f : 0.f; fc.blocks[1] = settings.grassDistance; fc.blocks[2] = (float)FadeClock(); fc.blocks[3] = (float)GlowTime();   // connected textures, grass blades, the glow animations' clock
        fc.wet2[2] = (float)(int)info.lightStyle;   // the lighting style (block.hlsl lightStyle())
        fc.wet2[0] = weather.puddles * E.atmosphere * (E.cold > 0.5f ? 0.f : 1.f); fc.wet2[1] = std::clamp((weather.wetness - 0.15f) * 1.4f, 0.f, 1.f) * E.atmosphere * (E.cold > 0.5f ? 0.f : 1.f);
        fc.weather2[0] = weather.snowCover * E.atmosphere; fc.weather2[1] = weather.flash * E.atmosphere * settings.flashes; fc.weather2[2] = W.wind; fc.weather2[3] = skyMap ? 1.f : 0.f;
        SetFrame(fc); UploadFlickers();   // (flickering lamp blocks: how bright each is now)
        BindFrame();
        { ID3D11ShaderResourceView* vx[5] = { texArray.Get(), voxReady ? voxSRV.Get() : nullptr, voxReady ? voxPalSRV.Get() : nullptr, brickSRV.Get(), objVoxSRV.Get() }; ctx->PSSetShaderResources(29, 5, vx);
          ID3D11ShaderResourceView* ve = voxReady ? voxEmptySRV.Get() : nullptr; ctx->PSSetShaderResources(57, 1, &ve); }   // reflection rays' blocks and objects (57: where they are all empty)
        CpuMark("setup: choosing far copies");
        LodSelect();   // far copies: which groups (and which chunks they stand in for)
        CpuMark("setup: fading far copies and chunks");
        UpdateFades(); // ... and who fades in or out because of it
        CpuMark("setup: hidden-things check");
        HizCull();     // what is hidden behind other things (the depth of a frame or two before)
        CpuMark("setup: cooked world (portals)");
        CookFrame(vp, fc);   // the cooked world: rooms seen through the portals, rooms' reflection pictures, baked lamp light
        CpuMark("setup: light lists");
        PrepareLights(fc);   // light objects, strips, glowing emitters, shots, glowing blocks (for objects) - sorted into clusters
        CpuMark("setup: chunk positions");
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        UploadChunkOrigins();
        bool fadePS = false;   // (the depth pass: the fading pixel shader is on right now)
        static std::vector<std::pair<float, std::remove_reference_t<decltype(*gpu.begin())>*>> viewOrder; bool viewSorted = false, seenReady = false, mirrorReady = false;
        bool objOnly = false; size_t objLo = 0, objHi = (size_t)-1;   // (a slice of one of the sun's maps: only these objects, no blocks)
        auto drawChunks = [&](const XMMATRIX& m, int pass, bool counting, bool cave = false) {   // cave: the camera's own view (cave culling applies)
            if (sunMarks) GpuMark(sunBlocksMark);
            UnbindModelMat();   // (the world's blocks: no model's material left over)
            {   // the world's chunks: their origins from one list (slot 1), so a chunk is one draw - no constant buffer to fill each time
                ChunkCB id{ { instOff[0], instOff[1], instOff[2], 1 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &id, 0, 0);   // (w 1: the world's blocks - their lamp light is baked in)
                UINT st = 16, of = 0; ctx->IASetVertexBuffers(1, 1, instBuf.GetAddressOf(), &st, &of);
            }
            if ((cave || mirrorCullAxis >= 0) && !viewSorted) {   // the camera's view: the nearest first, so what they hide is thrown out early (leaves above all) - put in order once a frame
                viewSorted = true; viewOrder.clear(); viewOrder.reserve(gpu.size());
                for (auto& kv : gpu) { double x = (kv.first.x + 0.5) * CS - camPos.x, y = (kv.first.y + 0.5) * CS - camPos.y, z = (kv.first.z + 0.5) * CS - camPos.z; if (kv.second.nO || kv.second.nC || kv.second.nW) viewOrder.push_back({ (float)(x * x + y * y + z * z), &kv }); }
                std::sort(viewOrder.begin(), viewOrder.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            }
            // the camera's and the mirror's view leave out what is turned away from them (the card would, but only after working out every corner);
            // the eye comes from the view itself: a mirror's is the mirrored one. Shadows need all sides
            float eye[3] = {}; bool byFacing = facingOn && pass != 2 && shadowPart == 0 && (cave || mirrorCullAxis >= 0);
            if (byFacing) { XMFLOAT4X4 em; XMStoreFloat4x4(&em, m); byFacing = eyeOf(&em._11, eye); }
            static const FaceSort unsorted;
            auto drawSides = [&](const FaceSort& s, UINT n, float ox, float oy, float oz, float size, UINT inst) {
                FaceRange r[2]{ { 0, n }, {} }; int k = 1;
                if (byFacing && s.on) { const float e[3] = { eye[0] - ox, eye[1] - oy, eye[2] - oz }; k = facingRanges(s, facingSides(s, e, size, fc.extra[2]), r); }
                if (perfCheck && cave) { PerfRec q{ ox, oy, oz, size, { eye[0], eye[1], eye[2] }, {}, fc.extra[2], s.have, 0, (int)s.at[0], (int)n, 0, s.on, s.sways }; const float e[3] = { eye[0] - ox, eye[1] - oy, eye[2] - oz }; q.sides = facingSides(s, e, size, fc.extra[2]); for (int f = 0; f < 6; f++) q.edge[f] = s.edge[f]; for (int i = 0; i < k; i++) q.sent += (int)r[i].count; perfRec.push_back(q); }
                for (int i = 0; i < k; i++) { ctx->DrawIndexedInstanced(r[i].count, 1, r[i].first, 0, inst); if (cave) { triView += r[i].count / 3; viewDraws++; } else if (sunMarks) triSun += r[i].count / 3; else if (mirrorCullAxis >= 0) triMirror += r[i].count / 3; }
                if (facingRest && byFacing && s.on) { FaceRange o[6]; const float e[3] = { eye[0] - ox, eye[1] - oy, eye[2] - oz }; const int kr = leftOutRanges(s, facingSides(s, e, size, fc.extra[2]), o);
                    for (int i = 0; i < kr; i++) { ctx->DrawIndexedInstanced(o[i].count, 1, o[i].first, 0, inst); if (cave) { triView += o[i].count / 3; viewDraws++; } else if (mirrorCullAxis >= 0) triMirror += o[i].count / 3; } }
            };
            // the camera's view, once a frame: what shows, where, which sides of it - then each pass only goes down the list
            struct Seen { const GpuChunk* g; const LodGroup* l; UINT inst; bool fades; uint8_t kO, kC; FaceRange rO[2], rC[2]; };
            static std::vector<Seen> seen;
            const bool listed = cave && oneList && shadowPart == 0;
            if (listed && !seenReady) {
                seenReady = true; seen.clear(); float e0[3] = {}; XMFLOAT4X4 em; XMStoreFloat4x4(&em, m); const bool sides = facingOn && eyeOf(&em._11, e0);
                auto pick = [&](const FaceSort& s, UINT n, float ox, float oy, float oz, float size, FaceRange r[2]) -> uint8_t {
                    if (!n) return 0; r[0] = { 0, n }; if (!sides || !s.on) return 1;
                    const float e[3] = { e0[0] - ox, e0[1] - oy, e0[2] - oz }; return (uint8_t)facingRanges(s, facingSides(s, e, size, fc.extra[2]), r); };
                for (auto& vo : viewOrder) {
                    const I3 c = vo.second->first; const GpuChunk& g = vo.second->second;
                    if (caveOn && !CaveIn(c)) { caveHidden += g.nO > 0; continue; }
                    if (cookCullOn && !CookChunkSeen(c)) { cookHidden += g.nO > 0; continue; }
                    if (g.fadeGone || hizHiddenChunks.count(c)) continue;
                    const float ox = (float)(c.x * (double)CS - camPos.x), oy = (float)(c.y * (double)CS - camPos.y), oz = (float)(c.z * (double)CS - camPos.z);
                    if (!BoxVisible(m, ox, oy, oz, (float)CS)) continue;
                    Seen s{ &g, nullptr, g.inst, instCpu[(size_t)g.inst * 4 + 3] > 1.5f, 0, 0, {}, {} }; s.kO = pick(g.sortO, g.nO, ox, oy, oz, (float)CS, s.rO); s.kC = pick(g.sortC, g.nC, ox, oy, oz, (float)CS, s.rC); seen.push_back(s); drawnChunks += g.nO > 0;
                }
                auto far_ = [&](const LodDraw& d, bool goingOnly) {
                    auto it = lodGroups[d.k].find(d.g); if (it == lodGroups[d.k].end() || !it->second.n) return; const LodGroup& l = it->second;
                    if (goingOnly && (l.fadeShown || !l.fading)) return;   // (the fading list: only the ones going out)
                    const double sz = (double)(CS << d.k); const float ox = (float)(d.g.x * sz - camPos.x), oy = (float)(d.g.y * sz - camPos.y), oz = (float)(d.g.z * sz - camPos.z);
                    if (!BoxVisible(m, ox, oy, oz, (float)sz)) return;
                    Seen s{ nullptr, &l, l.inst, instCpu[(size_t)l.inst * 4 + 3] > 1.5f, 0, 0, {}, {} }; s.kO = pick(l.sort, l.n, ox, oy, oz, (float)sz, s.rO); seen.push_back(s); lodDrawn++;
                };
                if (lodK) { for (const LodDraw& d : lodDraw) far_(d, false); for (const LodDraw& d : lodFading) far_(d, true); }
            }
            if (listed) for (const Seen& s : seen) {
                const int k = pass == 0 ? s.kO : pass == 1 ? s.kC : s.g && s.g->nW ? 1 : 0; if (!k) continue;
                if (fadeDepthPass && pass == 0 && s.fades != fadePS) { fadePS = s.fades; ctx->PSSetShader(fadePS ? psFadeDepth.Get() : nullptr, nullptr, 0); }   // (the depth pass: a fading chunk leaves out its faded pixels)
                const UINT stride = sizeof(Vtx), off = 0;
                ctx->IASetVertexBuffers(0, 1, s.l ? s.l->vb.GetAddressOf() : pass == 0 ? s.g->vbO.GetAddressOf() : pass == 1 ? s.g->vbC.GetAddressOf() : s.g->vbW.GetAddressOf(), &stride, &off);
                ctx->IASetIndexBuffer(s.l ? s.l->ib.Get() : pass == 0 ? s.g->ibO.Get() : pass == 1 ? s.g->ibC.Get() : s.g->ibW.Get(), s.l ? s.l->ix : pass == 0 ? s.g->ixO : pass == 1 ? s.g->ixC : DXGI_FORMAT_R32_UINT, 0);
                const FaceRange whole{ 0, s.g ? s.g->nW : 0 }; const FaceRange* r = pass == 0 ? s.rO : pass == 1 ? s.rC : &whole;
                for (int i = 0; i < k; i++) { ctx->DrawIndexedInstanced(r[i].count, 1, r[i].first, 0, s.inst); triView += r[i].count / 3; viewDraws++; }
            }
            // the mirror's view: the chunks worked out once too, for its three passes
            struct MSeen { const GpuChunk* g; float ox, oy, oz; }; static std::vector<MSeen> mseen; const bool mirrored = mirrorCullAxis >= 0 && !cave && oneList && shadowPart == 0 && !objOnly;
            if (mirrored && !mirrorReady) {
                mirrorReady = true; mseen.clear();
                for (auto& vo : viewOrder) {
                    const I3 c = vo.second->first; const GpuChunk& g = vo.second->second; if ((!g.nO && !g.nC) || (mirrorFar && g.fadeGone)) continue;
                    const float ox = (float)(c.x * (double)CS - camPos.x), oy = (float)(c.y * (double)CS - camPos.y), oz = (float)(c.z * (double)CS - camPos.z);
                    if (drawMaxDist > 0 && (ox + 8) * (ox + 8) + (oy + 8) * (oy + 8) + (oz + 8) * (oz + 8) > drawMaxDist * drawMaxDist) continue;
                    if (BehindMirror(ox, oy, oz, (float)CS) || !BoxVisible(m, ox, oy, oz, (float)CS)) continue; mseen.push_back({ &g, ox, oy, oz });
                }
            }
            if (mirrored) for (const MSeen& s : mseen) {
                const GpuChunk& g = *s.g; const UINT n = pass == 0 ? g.nO : g.nC; if (!n) continue;
                if (fadeDepthPass && pass == 0) { const bool f = instCpu[(size_t)g.inst * 4 + 3] > 1.5f; if (f != fadePS) { fadePS = f; ctx->PSSetShader(f ? psFadeDepth.Get() : nullptr, nullptr, 0); } }
                const UINT stride = sizeof(Vtx), off = 0; ctx->IASetVertexBuffers(0, 1, pass == 0 ? g.vbO.GetAddressOf() : g.vbC.GetAddressOf(), &stride, &off); ctx->IASetIndexBuffer(pass == 0 ? g.ibO.Get() : g.ibC.Get(), pass == 0 ? g.ixO : g.ixC, 0);
                drawSides(pass == 0 ? g.sortO : g.sortC, n, s.ox, s.oy, s.oz, (float)CS, g.inst);
            }
            auto any = gpu.begin();
            if (shadowPart != 2 && !objOnly && !listed && !mirrored) for (size_t vi = 0; cave ? vi < viewOrder.size() : any != gpu.end(); vi++) {
                auto& kv = cave ? *viewOrder[vi].second : *any; if (!cave) ++any;
                const GpuChunk& g = kv.second; UINT n = pass == 0 ? g.nO : pass == 1 ? g.nC : g.nW; if (!n) continue;
                if (cave && caveOn && !CaveIn(kv.first)) { if (counting) caveHidden++; continue; }
                if (cave && cookCullOn && !CookChunkSeen(kv.first)) { if (counting) cookHidden++; continue; }
                if (cave && hizHiddenChunks.count(kv.first)) continue;   // (hidden behind other things)
                if ((cave || mirrorFar) && g.fadeGone) continue;   // (a far copy stands in for it - once it has faded out: UpdateFades)   // (the cooked world: a room you can't see through any door)
                // chunk origin relative to the camera, computed in double: no jitter however far you go
                float ox = (float)(kv.first.x * (double)CS - camPos.x), oy = (float)(kv.first.y * (double)CS - camPos.y), oz = (float)(kv.first.z * (double)CS - camPos.z);
                if (drawMaxDist > 0 && (ox + 8) * (ox + 8) + (oy + 8) * (oy + 8) + (oz + 8) * (oz + 8) > drawMaxDist * drawMaxDist) continue;
                if (!BoxVisible(m, ox, oy, oz, (float)CS) || BehindMirror(ox, oy, oz, (float)CS)) continue;
                if (fadeDepthPass && pass == 0) { bool f = instCpu[(size_t)g.inst * 4 + 3] > 1.5f; if (f != fadePS) { fadePS = f; ctx->PSSetShader(f ? psFadeDepth.Get() : nullptr, nullptr, 0); } }   // (the depth pass: a fading chunk leaves out its faded pixels)
                UINT stride = sizeof(Vtx), off = 0;
                ctx->IASetVertexBuffers(0, 1, pass == 0 ? g.vbO.GetAddressOf() : pass == 1 ? g.vbC.GetAddressOf() : g.vbW.GetAddressOf(), &stride, &off);
                ctx->IASetIndexBuffer(pass == 0 ? g.ibO.Get() : pass == 1 ? g.ibC.Get() : g.ibW.Get(), pass == 0 ? g.ixO : pass == 1 ? g.ixC : DXGI_FORMAT_R32_UINT, 0);
                drawSides(pass == 0 ? g.sortO : pass == 1 ? g.sortC : unsorted, n, ox, oy, oz, (float)CS, g.inst); if (counting) drawnChunks += pass == 0;
            }
            if ((cave || mirrorFar) && pass == 0 && lodK && shadowPart != 2 && !listed) {   // the far copies (the camera's view; a lake's mirror view if set)
                auto drawGroup = [&](const LodDraw& d, bool goingOnly) {
                    auto it = lodGroups[d.k].find(d.g); if (it == lodGroups[d.k].end() || !it->second.n) return;
                    if (goingOnly && (it->second.fadeShown || !it->second.fading)) return;   // (the fading list: only the ones going out - the rest are in lodDraw)
                    double sz = (double)(CS << d.k);
                    float ox = (float)(d.g.x * sz - camPos.x), oy = (float)(d.g.y * sz - camPos.y), oz = (float)(d.g.z * sz - camPos.z);
                    if (!BoxVisible(m, ox, oy, oz, (float)sz) || BehindMirror(ox, oy, oz, (float)sz)) return;
                    if (fadeDepthPass) { bool f = instCpu[(size_t)it->second.inst * 4 + 3] > 1.5f; if (f != fadePS) { fadePS = f; ctx->PSSetShader(f ? psFadeDepth.Get() : nullptr, nullptr, 0); } }
                    UINT stride = sizeof(Vtx), off = 0;
                    ctx->IASetVertexBuffers(0, 1, it->second.vb.GetAddressOf(), &stride, &off); ctx->IASetIndexBuffer(it->second.ib.Get(), it->second.ix, 0);
                    drawSides(it->second.sort, it->second.n, ox, oy, oz, (float)sz, it->second.inst); if (counting) lodDrawn++;
                };
                for (const LodDraw& d : lodDraw) drawGroup(d, false);
                for (const LodDraw& d : lodFading) drawGroup(d, true);
            }
            if (fadePS) { fadePS = false; ctx->PSSetShader(nullptr, nullptr, 0); }
            { ID3D11Buffer* nb = nullptr; UINT st = 16, of = 0; ctx->IASetVertexBuffers(1, 1, &nb, &st, &of); }   // (objects next: their own ChunkCB)
            { XMFLOAT4X4 mm; XMStoreFloat4x4(&mm, m); std::memcpy(cullVP, &mm, sizeof cullVP); cullOn = true; cullCount = counting; cullCave = cave && caveOn; }
            if (sunMarks) GpuMark("shadows: sun - models");
            for (size_t oi = objLo; oi < std::min(objects.size(), objHi); oi++) {   // objects: same shaders, turned and sized; platforms where they are on their path
                if ((int)oi == movingObj) continue;
                const WorldObject& o = objects[oi];
                if (isZoneKind(o.kind) || Gone(o)) continue;   // zones: invisible (the editor shows their box)
                if (o.kind == ObjKind::Spot && (playMode || plainView)) continue;   // NPC spots: editor only
                if (shadowPart) { bool moves = playMode && (o.kind == ObjKind::Platform || o.kind == ObjKind::Contraption || o.kind == ObjKind::Pickup || o.kind == ObjKind::Door || o.kind == ObjKind::Chest || o.kind == ObjKind::Lever || o.kind == ObjKind::Button || o.kind == ObjKind::Plate || o.kind == ObjKind::Beacon || o.brk.on || o.phys.mode == 1); if (moves != (shadowPart == 2)) continue; }   // (the editor: everything stands still - what you change gets its shadows drawn again: TrackEditorChanges)   // (a lamp's baked map: what stays; its copy: what moves)
                if (lightShadowPass && (o.kind == ObjKind::Light || o.kind == ObjKind::Particles)) continue;   // a lamp's bulb never shadows its own light
                if (lightShadowPass && AroundLight(o)) continue;
                if ((o.kind == ObjKind::Light || o.kind == ObjKind::Particles || o.kind == ObjKind::Ambient) && (playMode || plainView) && IsBuiltin(o.model)) continue;   // the bulb / nozzle: editor only
                if (o.kind == ObjKind::Mech && mechBook.find(o.mech.mech)) continue;   // (DrawFoes)
                if (o.kind == ObjKind::Enemy && playMode) continue;   // (they walk about: DrawEnemies)
                if (o.kind == ObjKind::Dummy && playMode) { DrawDummy(o, pass); continue; }   // (posed, wobbling, knocked over)
                if (o.kind == ObjKind::Pickup) {   // pickups turn and bob; gone once taken
                    if (playMode && inv.has(o.id)) continue;
                    if (o.pickup.byHand) { DrawObject(o, pass); continue; }   // (something to bend down for: it lies there)
                    WorldObject at = o; at.yaw += animTime * 90; at.pos.y += 0.12 + 0.1 * std::sin(animTime * 2.5 + o.id); DrawObject(at, pass); continue;
                }
                if (o.kind == ObjKind::Contraption) { DrawObject(PlacedNow(o), pass); continue; }
                if (o.kind != ObjKind::Platform) {
                    if (playMode && o.brk.on) { auto br = breakRt.find(o.id); if (br != breakRt.end() && br->second.shake > 0) {   // hit: it shakes a moment
                        WorldObject at = o; double k = br->second.shake * 0.09, t = animTime * 61; at.pos = at.pos + V3{ std::sin(t * 1.3) * k, std::sin(t * 1.7 + 1) * k * 0.5, std::cos(t * 1.1) * k }; DrawObject(at, pass); continue; } }
                    DrawObject(o, pass); continue; }
                for (const V3& off : PlatformOffsets(o)) { WorldObject at = o; at.pos = o.pos + off; DrawObject(at, pass); }
            }
            if (sunMarks && shadowPart != 1) GpuMark("shadows: sun - body, cables, debris");
            if (shadowPart != 1) { DrawDebris(pass, camPos); DrawBody(pass, camPos, cave && shadowPart == 0); DrawNpcs(pass, camPos); DrawEnemies(pass, camPos); DrawCables(pass, camPos); }
            cullOn = false; cullCount = false; cullCave = false;
        };
        auto drawChunkList = [&](const XMMATRIX& m, int pass, const std::vector<I3>& list) {   // only these chunks (the sun's kept maps: what came since they were drawn)
            UnbindModelMat();
            { ChunkCB id{ { instOff[0], instOff[1], instOff[2], 1 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &id, 0, 0); UINT st = 16, of = 0; ctx->IASetVertexBuffers(1, 1, instBuf.GetAddressOf(), &st, &of); }
            for (const I3& q : list) {
                auto it = gpu.find(q); if (it == gpu.end()) continue;
                const GpuChunk& g = it->second; UINT n = pass == 0 ? g.nO : g.nC; if (!n) continue;
                float ox = (float)(q.x * (double)CS - camPos.x), oy = (float)(q.y * (double)CS - camPos.y), oz = (float)(q.z * (double)CS - camPos.z);
                if (!BoxVisible(m, ox, oy, oz, (float)CS)) continue;
                UINT stride = sizeof(Vtx), off = 0;
                ctx->IASetVertexBuffers(0, 1, pass == 0 ? g.vbO.GetAddressOf() : g.vbC.GetAddressOf(), &stride, &off);
                ctx->IASetIndexBuffer(pass == 0 ? g.ibO.Get() : g.ibC.Get(), pass == 0 ? g.ixO : g.ixC, 0);
                ctx->DrawIndexedInstanced(n, 1, 0, 0, g.inst); triSun += n / 3;
            }
            { ID3D11Buffer* nb = nullptr; UINT st = 16, of = 0; ctx->IASetVertexBuffers(1, 1, &nb, &st, &of); }
        };
        ID3D11ShaderResourceView* none[5] = {};
        ctx->PSSetShaderResources(0, 5, none);
        GpuMark("shadows: sun");
        if (shadows) {   // each cascade from the sun (only what is inside it gets drawn)
            sunMarks = true;
            D3D11_VIEWPORT sv{ 0, 0, (float)shadowSize, (float)shadowSize, 0, 1 }; ctx->RSSetViewports(1, &sv);
            ctx->RSSetState(rsShadow.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsShadow.Get(), nullptr, 0);
            ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
            for (int c = 0; c < CASCADES; c++) {
                if (!cascUpd[c]) continue;   // (kept from a frame before)
                sunBlocksMark = c == 0 ? "shadows: sun - blocks, near map" : "shadows: sun - blocks, far maps";
                FrameCB cf = fc; XMStoreFloat4x4(&cf.shadowVP, cvp[c]); SetFrame(cf);
                drawMaxDist = fc.cascR[c] + sunCasterMargin + CS;   // (only chunks near enough to cast into this map: with a low sun it reached the whole render distance - every forest out there, and every new chunk at the edge drew it again)
                ID3D11PixelShader* cut = c >= 2 ? nullptr : psShadowCut.Get();   // (far maps: leaves and glass shadow whole - their holes are smaller than a pixel there)
                if (info.lightStyle == LightStyle::Hunters) {   // HUNTERS: only characters (what moves) cast the sun's shadow - the blocks never do
                    ctx->OMSetRenderTargets(0, nullptr, cascDSV[c].Get()); ctx->ClearDepthStencilView(cascDSV[c].Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
                    shadowPart = 2; ctx->PSSetShader(nullptr, nullptr, 0); drawChunks(cvp[c], 0, false); ctx->PSSetShader(cut, nullptr, 0); drawChunks(cvp[c], 1, false);
                    shadowPart = 0; cascStaticOk[c] = false; cascDrawn++; continue;
                }
                if (cascStatic) {   // the kept still part (drawn again only when needed), copied in, what moves on top
                    if (cascSwap[c]) { ctx->OMSetRenderTargets(0, nullptr, nullptr); GpuMark("shadows: sun - next map in place"); ctx->CopySubresourceRegion(cascStatic.Get(), (UINT)c, 0, 0, 0, cascNext.Get(), 0, nullptr); }
                    if (cascRedo[c]) { sunWhole++;
                        ctx->OMSetRenderTargets(0, nullptr, cascStaticDSV[c].Get()); ctx->ClearDepthStencilView(cascStaticDSV[c].Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
                        shadowPart = 1; ctx->PSSetShader(nullptr, nullptr, 0); drawChunks(cvp[c], 0, false); ctx->PSSetShader(cut, nullptr, 0); drawChunks(cvp[c], 1, false);
                        cascStaticOk[c] = true; cascDrawn++;
                    } else if (!cascAdd[c].empty()) {   // only what came since: drawn on top of the kept part (nothing of it was there before)
                        std::vector<I3>& add = cascAdd[c]; std::sort(add.begin(), add.end(), [](const I3& a, const I3& b) { return a.x != b.x ? a.x < b.x : a.y != b.y ? a.y < b.y : a.z < b.z; });
                        add.erase(std::unique(add.begin(), add.end(), [](const I3& a, const I3& b) { return a == b; }), add.end());
                        GpuMark("shadows: sun - new chunks into kept maps");
                        ctx->OMSetRenderTargets(0, nullptr, cascStaticDSV[c].Get());
                        ctx->PSSetShader(nullptr, nullptr, 0); drawChunkList(cvp[c], 0, add); ctx->PSSetShader(cut, nullptr, 0); drawChunkList(cvp[c], 1, add);
                    }
                    cascAdd[c].clear();
                    ctx->OMSetRenderTargets(0, nullptr, nullptr);
                    GpuMark("shadows: sun - copying kept maps");
                    ctx->CopySubresourceRegion(shadowTex.Get(), (UINT)c, 0, 0, 0, cascStatic.Get(), (UINT)c, nullptr);
                    ctx->OMSetRenderTargets(0, nullptr, cascDSV[c].Get());
                    shadowPart = 2; ctx->PSSetShader(nullptr, nullptr, 0); drawChunks(cvp[c], 0, false); ctx->PSSetShader(cut, nullptr, 0); drawChunks(cvp[c], 1, false);
                    shadowPart = 0; continue;
                }
                ctx->OMSetRenderTargets(0, nullptr, cascDSV[c].Get()); ctx->ClearDepthStencilView(cascDSV[c].Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
                ctx->PSSetShader(nullptr, nullptr, 0); drawChunks(cvp[c], 0, false);
                ctx->PSSetShader(cut, nullptr, 0); drawChunks(cvp[c], 1, false);
                cascDrawn++;
            }
            if (sunBuild.on && !sunBuild.ready && cascNext && !cookBake.on) {   // the next map: a slice of it
                SunBuild& b = sunBuild; GpuMark("shadows: sun - next map, a slice"); const uint64_t tri0 = triSun; const V3 dc = camPos - b.cam; const XMMATRIX m = XMMatrixTranslation((float)dc.x, (float)dc.y, (float)dc.z) * XMLoadFloat4x4(&b.vp);
                FrameCB cf = fc; XMStoreFloat4x4(&cf.shadowVP, m); SetFrame(cf); ctx->OMSetRenderTargets(0, nullptr, cascNextDSV.Get()); if (b.fresh) { ctx->ClearDepthStencilView(cascNextDSV.Get(), D3D11_CLEAR_DEPTH, 1.f, 0); b.fresh = false; }
                ID3D11PixelShader* cut = b.c >= 2 ? nullptr : psShadowCut.Get(); int left = 90; std::vector<I3> part;
                while (b.at < b.list.size() && left > 0 && triSun - tri0 < 220000) { const int pass = b.list[b.at].second; part.clear(); while (b.at < b.list.size() && b.list[b.at].second == pass && left > 0 && part.size() < 16) { part.push_back(b.list[b.at++].first); left--; } ctx->PSSetShader(pass ? cut : nullptr, nullptr, 0); drawChunkList(m, pass, part); }
                if (b.at >= b.list.size() && left > 0) {   // then the things that stand still
                    shadowPart = 1; objOnly = true; objLo = b.obj; objHi = b.obj + 64; ctx->PSSetShader(b.objPass ? cut : nullptr, nullptr, 0); drawChunks(m, b.objPass, false); objOnly = false; objLo = 0; objHi = (size_t)-1; shadowPart = 0;
                    if ((b.obj += 64) >= objects.size()) { b.obj = 0; if (++b.objPass > 1) b.ready = true; }
                }
                sunSliceMost = std::max(sunSliceMost, triSun - tri0);
            }
            SetFrame(fc);
            sunMarks = false; drawMaxDist = 0;
        }
        {   // shadows of the few lights that cast them (a cube each, spotlights one view)
            ID3D11ShaderResourceView* n1[1] = {}; ctx->PSSetShaderResources(22, 1, n1);
            GpuMark("shadows: lamps");
            if (!casters.empty()) {
                int facesNow = 0; for (const ShadowCaster& sc : casters) if (sc.render) facesNow += (sc.type == 1 ? 1 : 6) * (sc.redoStatic ? 2 : 1);
                for (const ShadowCaster& sc : casters) if (sc.render) lshFacesDrawn += sc.type == 1 ? 1 : 6;
                auto lshT0 = std::chrono::steady_clock::now();
                D3D11_VIEWPORT sv{ 0, 0, (float)lshRes, (float)lshRes, 0, 1 }; ctx->RSSetViewports(1, &sv);
                ctx->RSSetState(rsLightShadow.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsShadow.Get(), nullptr, 0);
                ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
                lightShadowPass = true;
                for (const ShadowCaster& sc : casters) if (sc.render) for (int f = 0; f < (sc.type == 1 ? 1 : 6); f++) {
                    lightShadowOwner = sc.owner; lightShadowAt = sc.at;
                    int sl = sc.slot * 6 + f; XMMATRIX m = XMLoadFloat4x4(&lshVP[sl]);
                    FrameCB cf = fc; cf.shadowVP = lshVP[sl]; SetFrame(cf);
                    if (sc.redoStatic) {   // its blocks (and what never moves), baked
                        ctx->OMSetRenderTargets(0, nullptr, lshStaticDSV[sl].Get()); ctx->ClearDepthStencilView(lshStaticDSV[sl].Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
                        shadowPart = 1;
                        ctx->PSSetShader(nullptr, nullptr, 0); drawChunks(m, 0, false);
                        ctx->PSSetShader(psShadowCut.Get(), nullptr, 0); drawChunks(m, 1, false);
                        lshStaticBaked++;
                    }
                    ctx->OMSetRenderTargets(0, nullptr, nullptr);
                    ctx->CopySubresourceRegion(lshTex.Get(), (UINT)sl, 0, 0, 0, lshStatic.Get(), (UINT)sl, nullptr);   // the baked map, then what moves on top
                    ctx->OMSetRenderTargets(0, nullptr, lshDSV[sl].Get());
                    if (info.lightStyle != LightStyle::Prime) {   // (PRIME: only the baked blocks)
                        shadowPart = 2;
                        ctx->PSSetShader(nullptr, nullptr, 0); drawChunks(m, 0, false);
                        ctx->PSSetShader(psShadowCut.Get(), nullptr, 0); drawChunks(m, 1, false);
                        shadowPart = 0;
                    }
                }
                lightShadowPass = false; lightShadowOwner = 0;
                SetFrame(fc);
                if (facesNow >= 4) {   // what a side costs here (the processor): the next frames' budget
                    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - lshT0).count() / facesNow;
                    lshMsPerFace = lshMsPerFace <= 0 ? ms : lshMsPerFace * 0.9 + ms * 0.1;
                }
            }
            ctx->OMSetRenderTargets(0, nullptr, nullptr);
            ID3D11ShaderResourceView* ls = lshSRV.Get(); ctx->PSSetShaderResources(22, 1, &ls);
        }
        GpuMark("roofs map");
        if (occRender) {   // the roofs map: opaque things seen from straight above (true darkness)
            ID3D11ShaderResourceView* n1[1] = {}; ctx->PSSetShaderResources(18, 1, n1);
            FrameCB cf = fc; XMStoreFloat4x4(&cf.skyVP, occBase); SetFrame(cf);
            ctx->OMSetRenderTargets(0, nullptr, occDSV.Get()); ctx->ClearDepthStencilView(occDSV.Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
            D3D11_VIEWPORT sv{ 0, 0, 1024, 1024, 0, 1 }; ctx->RSSetViewports(1, &sv);
            ctx->RSSetState(rsShadow.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsSkyMap.Get(), nullptr, 0);
            ctx->PSSetShader(nullptr, nullptr, 0); lightShadowPass = true; drawChunks(occBase, 0, false); lightShadowPass = false;
            ctx->OMSetRenderTargets(0, nullptr, nullptr);
            SetFrame(fc);
        }
        { ID3D11ShaderResourceView* oc = info.trueDark ? occSRV.Get() : nullptr; ctx->PSSetShaderResources(18, 1, &oc);
          ID3D11ShaderResourceView* sv = info.trueDark && skyVolValid ? skyVolSRV.Get() : nullptr; ctx->PSSetShaderResources(26, 1, &sv);
          if (sampSkyVol) ctx->PSSetSamplers(4, 1, sampSkyVol.GetAddressOf()); }

        if (skyMap && skyRender) {
            ctx->OMSetRenderTargets(0, nullptr, skyMapDSV.Get()); ctx->ClearDepthStencilView(skyMapDSV.Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
            D3D11_VIEWPORT sv{ 0, 0, 512, 512, 0, 1 }; ctx->RSSetViewports(1, &sv);
            ctx->RSSetState(rsShadow.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsSkyMap.Get(), nullptr, 0);
            ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
            ctx->PSSetShader(nullptr, nullptr, 0); drawChunks(skyvp, 0, false);
            ctx->PSSetShader(psShadowCut.Get(), nullptr, 0); drawChunks(skyvp, 1, false);
            ctx->PSSetShader(nullptr, nullptr, 0); drawChunks(skyvp, 2, false);   // water too: rain lands on it (and not on the lake's floor)
            ctx->PSSetShaderResources(0, 1, none);
        }
        {   // the water map: only the water's tops, from straight above (the world's own shaders read it at t43)
            ID3D11ShaderResourceView* n1[1] = {}; ctx->PSSetShaderResources(43, 1, n1);
            if (waterMap && waterRender) {
                ctx->OMSetRenderTargets(0, nullptr, waterMapDSV.Get()); ctx->ClearDepthStencilView(waterMapDSV.Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
                D3D11_VIEWPORT sv{ 0, 0, 512, 512, 0, 1 }; ctx->RSSetViewports(1, &sv);
                ctx->RSSetState(rsShadow.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsWaterMap.Get(), nullptr, 0);
                ctx->PSSetShader(nullptr, nullptr, 0); drawChunks(watervp, 2, false);
                ctx->OMSetRenderTargets(0, nullptr, nullptr);
            }
            if (waterMap) ctx->PSSetShaderResources(43, 1, waterMapSRV.GetAddressOf());   // (kept from the last time it was drawn)
        }

        GpuMark("mirror view");
        // ---- a mirror in view: draw the world once more, reflected in its plane (half size, only what is in front of the mirror)
        if (lastMirror.valid) {
            FrameCB mc = fc;
            float* n = fc.mirror; float w = fc.mirror[3];
            XMMATRIX R(1 - 2 * n[0] * n[0], -2 * n[0] * n[1], -2 * n[0] * n[2], 0,
                       -2 * n[1] * n[0], 1 - 2 * n[1] * n[1], -2 * n[1] * n[2], 0,
                       -2 * n[2] * n[0], -2 * n[2] * n[1], 1 - 2 * n[2] * n[2], 0,
                       -2 * w * n[0], -2 * w * n[1], -2 * w * n[2], 1);   // points mirrored in the plane
            XMMATRIX mvp = R * vp; XMStoreFloat4x4(&mc.viewProj, mvp);
            auto refl3 = [&](float v[4]) { float d = v[0] * n[0] + v[1] * n[1] + v[2] * n[2]; for (int i = 0; i < 3; i++) v[i] -= 2 * d * n[i]; };
            refl3(mc.camF); refl3(mc.camR); refl3(mc.camU);                // the sky seen in the mirror
            for (int i = 0; i < 4; i++) mc.clipPlane[i] = fc.mirror[i];    // nothing behind the mirror
            mc.refl[3] = 0;
            mc.wet2[0] = 0; mc.weather[0] = 0;   // (no puddles or drop rings in it: the floor that would have them is the mirror itself)
            SetFrame(mc);
            SetClusterMode(false, 0, std::min(frameLightCount, 16));   // the clusters fit the camera's view, not the mirror's: the nearest lights instead (16: a half-size, blurred reflection - the far ones don't show in it)
            const float black[4] = { 0, 0, 0, 1 };
            ctx->OMSetRenderTargets(1, mirRTV.GetAddressOf(), mirDSV.Get()); ctx->ClearRenderTargetView(mirRTV.Get(), black); ctx->ClearDepthStencilView(mirDSV.Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
            D3D11_VIEWPORT mv{ 0, 0, (float)std::max(1, (int)(rw / 2 * fc.planar[2])), (float)std::max(1, (int)(rh / 2 * fc.planar[2])), 0, 1 }; ctx->RSSetViewports(1, &mv);
            ctx->RSSetState(rsNoCull.Get()); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->IASetInputLayout(nullptr);
            ctx->PSSetShaderResources(3, 1, noiseSRV.GetAddressOf()); ctx->PSSetSamplers(2, 1, sampLinear.GetAddressOf());
            ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psSky.Get(), nullptr, 0); ctx->Draw(3, 0);
            ctx->RSSetState(rsCullFront.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0);
            ID3D11ShaderResourceView* ms[5] = { texArray.Get(), shadows ? shadowSRV.Get() : nullptr, nullptr, noiseSRV.Get(), skyMap ? skyMapSRV.Get() : nullptr }; ctx->PSSetShaderResources(0, 5, ms); BindMaterials();
            ID3D11SamplerState* mss[3] = { sampBlocks.Get(), sampShadow.Get(), sampLinear.Get() }; ctx->PSSetSamplers(0, 3, mss);
            {   // (the mirror: this many chunks around - at the render distance or more, all that is drawn, and the far land too if set)
                bool all = settings.reflectChunks >= settings.renderDistance;
                drawMaxDist = all ? 0.f : settings.reflectChunks * (float)CS; mirrorFar = all && settings.reflectFar;
                if (fc.planar[0] > 0.5f && reflRain > 0.3f) {   // wet ground in the rain: its picture is blurred by the ripples and the rain hides the far land - 6 chunks, no far copies
                    drawMaxDist = drawMaxDist > 0 ? std::min(drawMaxDist, 96.f) : 96.f; mirrorFar = false; }
            }
            mirrorCullAxis = lastMirror.axis; mirrorCullSign = (float)lastMirror.sign; mirrorCullW = fc.mirror[3];   // (what's behind the mirror: not drawn at all)
            if (mirrorCut) {   // only where the lake shows
                XMFLOAT4X4 a, b; XMStoreFloat4x4(&a, mvp); mirrorRect.narrow(&a._11, &b._11); mvp = XMLoadFloat4x4(&b);
                if (!rsCullFrontCut) { D3D11_RASTERIZER_DESC rd{}; rsCullFront->GetDesc(&rd); rd.ScissorEnable = TRUE; HR(dev->CreateRasterizerState(&rd, &rsCullFrontCut)); }
                D3D11_RECT sr{ (LONG)std::floor((mirrorRect.x0 * 0.5f + 0.5f) * mv.Width), (LONG)std::floor((0.5f - mirrorRect.y1 * 0.5f) * mv.Height), (LONG)std::ceil((mirrorRect.x1 * 0.5f + 0.5f) * mv.Width), (LONG)std::ceil((0.5f - mirrorRect.y0 * 0.5f) * mv.Height) };
                ctx->RSSetScissorRects(1, &sr); ctx->RSSetState(rsCullFrontCut.Get());
            }
            mirrorReady = false;
            ctx->PSSetShader(nullptr, nullptr, 0); fadeDepthPass = true; drawChunks(mvp, 0, false); fadeDepthPass = false;   // its depth first (cheap), so the lighting runs once a pixel - not for every wall behind it (as the main view does)
            ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0);
            ctx->PSSetShader(psOpaque.Get(), nullptr, 0); drawChunks(mvp, 0, false);
            ctx->OMSetDepthStencilState(dsOn.Get(), 0);
            ctx->PSSetShader(psCutout.Get(), nullptr, 0); drawChunks(mvp, 1, false);
            drawMaxDist = 0; mirrorFar = false; mirrorCullAxis = -1;
            ctx->PSSetShaderResources(0, 5, none);
            SetFrame(fc);
            SetClusterMode(true, 0, std::min(frameLightCount, 32));
        }

        GpuMark("sky");
        // ---- the world, into the HDR picture
        const float black[4] = { 0, 0, 0, 1 };
        ctx->OMSetRenderTargets(1, hdrRTV.GetAddressOf(), dsv.Get()); ctx->ClearRenderTargetView(hdrRTV.Get(), black); ctx->ClearDepthStencilView(dsv.Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
        D3D11_VIEWPORT v{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &v);
        ctx->RSSetState(rsNoCull.Get());
        ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->IASetInputLayout(nullptr);
        ctx->PSSetShaderResources(3, 1, noiseSRV.GetAddressOf()); ctx->PSSetSamplers(2, 1, sampLinear.GetAddressOf());
        ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psSky.Get(), nullptr, 0); ctx->Draw(3, 0);
        ctx->RSSetState(rsCull.Get());
        { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(39, 1, &n1); }
        GpuMark("light probes");
        if (probesOn) {   // light probes: this frame's turn traces its rays through the blocks (the rest keep what they knew)
            int nx = 1 - probeCur;
            ctx->OMSetRenderTargets(1, probeRTV[nx].GetAddressOf(), nullptr);
            D3D11_VIEWPORT pv{ 0, 0, 32.f * 6, 16.f * 32, 0, 1 }; ctx->RSSetViewports(1, &pv);
            ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->RSSetState(rsNoCull.Get()); ctx->IASetInputLayout(nullptr); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
            ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psProbeUpdate.Get(), nullptr, 0);
            { ID3D11ShaderResourceView* s5[5] = { texArray.Get(), shadows ? shadowSRV.Get() : nullptr, nullptr, noiseSRV.Get(), skyMap ? skyMapSRV.Get() : nullptr }; ctx->PSSetShaderResources(0, 5, s5); BindMaterials(); }
            ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf());
            { ID3D11SamplerState* sp3[3] = { sampBlocks.Get(), sampShadow.Get(), sampLinear.Get() }; ctx->PSSetSamplers(0, 3, sp3); }
            { ID3D11ShaderResourceView* pr[2] = { probeSRV[probeCur].Get(), probeSRV[probeCur].Get() }; ctx->PSSetShaderResources(38, 2, pr); }
            ctx->Draw(3, 0);
            { ID3D11ShaderResourceView* n2[2] = {}; ctx->PSSetShaderResources(38, 2, n2); }
            probeCur = nx;
            ctx->RSSetViewports(1, &v); ctx->RSSetState(rsCull.Get());
        }
        { ID3D11ShaderResourceView* pb = probesOn ? probeSRV[probeCur].Get() : nullptr; ctx->PSSetShaderResources(39, 1, &pb); }   // (the world reads the probes)
        GpuMark("blocks and models");
        { const float zero[4] = { 0, 0, 0, 0 }; ctx->ClearRenderTargetView(surfRTV.Get(), zero); ctx->ClearRenderTargetView(indRTV.Get(), zero); ctx->ClearRenderTargetView(albRTV.Get(), zero);
          ID3D11RenderTargetView* four[4] = { hdrRTV.Get(), surfRTV.Get(), indRTV.Get(), albRTV.Get() }; ctx->OMSetRenderTargets(4, four, dsv.Get()); }   // blocks also note direction + shininess, and their sky light
        ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0);
        ID3D11ShaderResourceView* srvs[5] = { texArray.Get(), shadows ? shadowSRV.Get() : nullptr, nullptr, noiseSRV.Get(), skyMap ? skyMapSRV.Get() : nullptr }; ctx->PSSetShaderResources(0, 5, srvs); BindMaterials();
        ID3D11SamplerState* samps[3] = { sampBlocks.Get(), sampShadow.Get(), sampLinear.Get() }; ctx->PSSetSamplers(0, 3, samps);
        drawnChunks = 0; partsDrawn = partsCulled = 0; caveHidden = 0; cookHidden = 0; lodDrawn = 0;
        UpdateCaveCulling(vp);
        {   // the depth of everything solid first (no colour: cheap), so the heavy lighting runs once per pixel, not once for every wall behind it
            ID3D11RenderTargetView* four[4] = { hdrRTV.Get(), surfRTV.Get(), indRTV.Get(), albRTV.Get() };
            ctx->OMSetRenderTargets(0, nullptr, dsv.Get()); ctx->PSSetShader(nullptr, nullptr, 0); if (perfSplit) GpuMark("blocks 1: solid depth"); fadeDepthPass = true; drawChunks(vp, 0, false, true); fadeDepthPass = false;
            if (settings.hideHidden) {   // that depth made small, for hiding what is behind things a frame or two from now
                if (perfSplit) GpuMark("blocks 2: depth made small"); ctx->OMSetRenderTargets(0, nullptr, nullptr); HizBuild(vp);
                ctx->RSSetViewports(1, &v); ctx->RSSetState(rsCull.Get()); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0);
            } else hizHave = false;
            ctx->OMSetRenderTargets(0, nullptr, dsv.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->PSSetShader(psCutoutDepth.Get(), nullptr, 0); if (perfSplit) GpuMark("blocks 3: leaf depth"); drawChunks(vp, 1, false, true);   // leaves too: only their holes (after the hiding map: it stays as it was)
            if (CockpitOn()) DrawCockpit(fc, true);
            ctx->OMSetRenderTargets(4, four, dsv.Get()); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0);
        }
        GpuMark("grass blades"); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->VSSetShader(vsBlock.Get(), nullptr, 0);
        DrawGrass(vp);   // on the grass tops near you: before the blocks' lighting (they write their own depth), so the ground they cover isn't lit for nothing
        GpuMark("blocks and models"); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0);
        ctx->PSSetShader(psOpaque.Get(), nullptr, 0); if (perfSplit) GpuMark("blocks 4: solid light"); drawChunks(vp, 0, true, true);
        ctx->OMSetDepthStencilState(dsOn.Get(), 0);
        partsDrawnShown = partsDrawn; partsCulledShown = partsCulled; caveHiddenShown = caveHidden; cookHiddenShown = cookHidden; lodDrawnShown = lodDrawn; hizHiddenShown = hizHidden; cascDrawnShown = cascDrawn; cascDrawn = 0; triViewShown = triView; triSunShown = triSun; triView = 0; triSun = 0; lshFacesShown = lshFacesDrawn; lshFacesDrawn = 0;
        ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0);   // (their depth is already there: each leaf pixel lit once - the nearest)
        ctx->PSSetShader(psCutout.Get(), nullptr, 0); if (perfSplit) GpuMark("blocks 5: leaf light"); drawChunks(vp, 1, false, true);
        ctx->OMSetDepthStencilState(dsOn.Get(), 0);

        GpuMark("ambient occlusion");
        // ---- ambient occlusion: soft shade where things are close together (half size, then a careful blur that takes away sky light)
        ctx->PSSetShaderResources(0, 5, none);
        if (settings.ambientOcclusion > 0) {
            ctx->OMSetRenderTargets(1, aoRTV.GetAddressOf(), nullptr);
            ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->IASetInputLayout(nullptr); ctx->RSSetState(rsNoCull.Get()); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
            D3D11_VIEWPORT hv{ 0, 0, (float)lowW, (float)lowH, 0, 1 }; ctx->RSSetViewports(1, &hv);
            ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psAO.Get(), nullptr, 0);
            { ID3D11ShaderResourceView* r6[6] = { nullptr, nullptr, depthSRV.Get(), nullptr, nullptr, surfSRV.Get() }; ctx->PSSetShaderResources(0, 6, r6); }
            ctx->Draw(3, 0);
            ctx->OMSetRenderTargets(1, aoRTV2.GetAddressOf(), nullptr); ctx->PSSetShader(psAOBlur.Get(), nullptr, 0);   // blurred while small (cheap), not at full size
            { ID3D11ShaderResourceView* a1 = aoSRV.Get(); ctx->PSSetShaderResources(8, 1, &a1); }
            ctx->Draw(3, 0);
            { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(8, 1, &n1); }
            ctx->RSSetViewports(1, &v);
            ctx->OMSetRenderTargets(1, hdrRTV.GetAddressOf(), nullptr); ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF);
            ctx->PSSetShader(psAOApply.Get(), nullptr, 0);
            { ID3D11ShaderResourceView* r9[9] = { nullptr, nullptr, depthSRV.Get(), nullptr, nullptr, nullptr, nullptr, indSRV.Get(), aoSRV2.Get() }; ctx->PSSetShaderResources(0, 9, r9); }
            ctx->Draw(3, 0);
            { ID3D11ShaderResourceView* n9[9] = {}; ctx->PSSetShaderResources(0, 9, n9); }
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        }
        GpuMark("bounce light");
        // ---- bounce light: lit and glowing surfaces light the ones near them (half size, then blurred and added)
        if (fc.gi[0] > 0.001f) {
            ctx->OMSetRenderTargets(1, giRTV.GetAddressOf(), nullptr);
            ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->IASetInputLayout(nullptr); ctx->RSSetState(rsNoCull.Get()); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
            D3D11_VIEWPORT hv{ 0, 0, (float)lowW, (float)lowH, 0, 1 }; ctx->RSSetViewports(1, &hv);
            ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psGI.Get(), nullptr, 0);
            { ID3D11ShaderResourceView* r6[6] = { hdrSRV.Get(), nullptr, depthSRV.Get(), nullptr, nullptr, surfSRV.Get() }; ctx->PSSetShaderResources(0, 6, r6); }
            ctx->Draw(3, 0);
            { ID3D11ShaderResourceView* n6[6] = {}; ctx->PSSetShaderResources(0, 6, n6); }
            {   // the de-noiser: this frame blended into the memory of the frames before (followed as the camera moves)
                int nx = 1 - giCur;
                ctx->OMSetRenderTargets(1, giHistRTV[nx].GetAddressOf(), nullptr); ctx->PSSetShader(psGITemp.Get(), nullptr, 0); ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf());
                { ID3D11ShaderResourceView* d1 = depthSRV.Get(); ctx->PSSetShaderResources(2, 1, &d1); ID3D11ShaderResourceView* h2[2] = { giSRV.Get(), giHistSRV[giCur].Get() }; ctx->PSSetShaderResources(36, 2, h2); }
                ctx->Draw(3, 0);
                { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(2, 1, &n1); ID3D11ShaderResourceView* n2[2] = {}; ctx->PSSetShaderResources(36, 2, n2); }
                giCur = nx; giHistOk = true;
            }
            ctx->RSSetViewports(1, &v);
            ctx->OMSetRenderTargets(1, hdrRTV.GetAddressOf(), nullptr); ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF);
            ctx->PSSetShader(psGIApply.Get(), nullptr, 0); ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf());
            { ID3D11ShaderResourceView* d1 = depthSRV.Get(); ctx->PSSetShaderResources(2, 1, &d1); ID3D11ShaderResourceView* s5 = surfSRV.Get(); ctx->PSSetShaderResources(5, 1, &s5);
              ID3D11ShaderResourceView* g2[2] = { giHistSRV[giCur].Get(), albSRV.Get() }; ctx->PSSetShaderResources(24, 2, g2); }
            ctx->Draw(3, 0);
            { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(2, 1, &n1); ctx->PSSetShaderResources(5, 1, &n1); ID3D11ShaderResourceView* n2[2] = {}; ctx->PSSetShaderResources(24, 2, n2); }
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        } else giHistOk = false;   // (off: the memory starts fresh when it comes back)
        histVPPrev = histVPNow; histCamPrev = camPos;
        GpuMark("reflections");
        // ---- reflections: shiny pixels look for what they mirror in the picture (depth must not be a target while read)
        ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), nullptr);
        ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->IASetInputLayout(nullptr); ctx->RSSetState(rsNoCull.Get());
        ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psReflect.Get(), nullptr, 0);
        { ID3D11ShaderResourceView* r7[7] = { hdrSRV.Get(), shadows ? shadowSRV.Get() : nullptr, depthSRV.Get(), nullptr, skyMap ? skyMapSRV.Get() : nullptr, surfSRV.Get(), lastMirror.valid ? mirSRV.Get() : nullptr }; ctx->PSSetShaderResources(0, 7, r7);
          ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); BindMaterials(); }
        ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf());
        if (float rs = ReflScale(); settings.reflections > 0 && !settings.reflectWater) {   // the rays traced into their own picture (smaller, if set), then laid over the full one, blurred as rough as each surface is
            int lw = std::max(1, (int)std::lround(rw * rs)), lh = std::max(1, (int)std::lround(rh * rs)); EnsureReflLow(lw, lh);
            // reusing them: half the pixels traced (a checkerboard, swapped each frame), the rest from the frame before. Not for the VR benchmark (two
            // eyes, one memory), a room's reflection picture or the checked pictures (each must be exact on its own)
            bool reuse = settings.reflectReuse && psReflTemp && vrEye < 0 && !cookBake.on && !noFades;
            {   double moved = std::sqrt((double)fc.histCam[0] * fc.histCam[0] + (double)fc.histCam[1] * fc.histCam[1] + (double)fc.histCam[2] * fc.histCam[2]);
                ChunkCB rc{ { reuse && reflHistOk && moved < 8 ? 1.f : 0.f, (float)(frameNo & 1), reuse ? 1.f : 0.f, (float)lw } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &rc, 0, 0); }
            const float clr[4] = { 0, 0, 0, 0 }; ctx->OMSetRenderTargets(1, reflLowRTV.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(reflLowRTV.Get(), clr);
            D3D11_VIEWPORT sv{ 0, 0, (float)(reuse ? (lw + 1) / 2 : lw), (float)lh, 0, 1 }; ctx->RSSetViewports(1, &sv);   // (reused: the traced half packed into half the width)
            ctx->PSSetShaderResources(25, 1, albSRV.GetAddressOf());   // (how rough each surface is: how far its rays go)
            ctx->Draw(3, 0);
            ID3D11ShaderResourceView* reflSrc = reflLowSRV.Get();
            if (reuse) {   // the untraced half filled in (and this frame's result kept for the next)
                int nx = 1 - reflHistCur;
                ID3D11RenderTargetView* two[2] = { reflHistRTV[nx].Get(), reflHistZRTV[nx].Get() }; ctx->OMSetRenderTargets(2, two, nullptr);
                GpuMark("reflections: filling in"); sv.Width = (float)lw; ctx->RSSetViewports(1, &sv);
                ctx->PSSetShader(psReflTemp.Get(), nullptr, 0);
                ctx->PSSetShaderResources(34, 1, reflLowSRV.GetAddressOf());
                ID3D11ShaderResourceView* h2[2] = { reflHistSRV[reflHistCur].Get(), reflHistZSRV[reflHistCur].Get() }; ctx->PSSetShaderResources(58, 2, h2);
                ctx->Draw(3, 0);
                ID3D11ShaderResourceView* n2[2] = {}; ctx->PSSetShaderResources(58, 2, n2);
                ID3D11ShaderResourceView* n34 = nullptr; ctx->PSSetShaderResources(34, 1, &n34);
                ctx->OMSetRenderTargets(0, nullptr, nullptr);
                reflHistCur = nx; reflHistOk = true; reflSrc = reflHistSRV[nx].Get();
            } else reflHistOk = false;
            GpuMark("reflections: laid over");
            D3D11_VIEWPORT fv{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &fv);
            ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), nullptr); ctx->PSSetShader(psReflComp.Get(), nullptr, 0);
            ctx->PSSetShaderResources(34, 1, &reflSrc); ctx->PSSetShaderResources(25, 1, albSRV.GetAddressOf());
            ctx->Draw(3, 0);
            ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(34, 1, &n1); ctx->PSSetShaderResources(25, 1, &n1);
        } else { reflHistOk = false; ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->CopyResource(reflTex.Get(), hdrTex.Get()); }   // reflections off: the picture as it is (no rays)
        { ID3D11ShaderResourceView* n7[7] = {}; ctx->PSSetShaderResources(0, 7, n7); }
        // everything after this draws over the reflected picture, still depth-tested against the world
        ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), dsv.Get()); ctx->RSSetState(rsCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0);
        ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 5, srvs);
        GpuMark("water");
        // ---- water: drawn over the finished world; it reads a copy of the depth (to know how deep it is) and writes its own
        {
            bool anyWater = false; for (auto& kv : gpu) if (kv.second.nW) { anyWater = true; break; }
            waterNow = anyWater && depthCopyDSV;
            if (anyWater) {
                ctx->OMSetRenderTargets(0, nullptr, nullptr);
                ctx->CopyResource(depthCopy.Get(), depthTex.Get());
                ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), dsv.Get());
                ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsNoCull.Get());
                ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0); ctx->PSSetShader(psWater.Get(), nullptr, 0);
                ID3D11ShaderResourceView* ws[5] = { hdrSRV.Get(), shadows ? shadowSRV.Get() : nullptr, depthCopySRV.Get(), noiseSRV.Get(), skyMap ? skyMapSRV.Get() : nullptr }; ctx->PSSetShaderResources(0, 5, ws);
                { ID3D11ShaderResourceView* mv = lastMirror.valid ? mirSRV.Get() : nullptr; ctx->PSSetShaderResources(6, 1, &mv); }
                ID3D11SamplerState* wss[4] = { sampBlocks.Get(), sampShadow.Get(), sampLinear.Get(), sampClamp.Get() }; ctx->PSSetSamplers(0, 4, wss);
                drawChunks(vp, 2, false, true);
                ctx->PSSetShaderResources(0, 5, none); ctx->RSSetState(rsCull.Get());
                ctx->PSSetShaderResources(0, 5, srvs);
            }
        }

        {   // ---- the previews (a build mode's shape, the next block, the object you are placing): after the water, tested against the world
            // without it, so water in front never hides them (inside the water or behind it, from above or from under the water)
            ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), waterNow ? depthCopyDSV.Get() : dsv.Get()); ctx->RSSetState(rsCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0);
            ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0); ctx->PSSetShaderResources(0, 5, srvs);
            BindFrame();
            if (bStage > 0 && !bGhost.empty() && !playMode && Playing()) {   // build modes: the whole shape, see-through (red: what breaks)
                ctx->OMSetBlendState(bsAlpha.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->PSSetShader(psGhost.Get(), nullptr, 0); ctx->RSSetState(rsGhostBias.Get());
                for (const GhostChunk& g : bGhost) {
                    if (!g.n) continue;
                    ChunkCB cc{ { (float)(g.c.x * (double)CS - camPos.x), (float)(g.c.y * (double)CS - camPos.y), (float)(g.c.z * (double)CS - camPos.z), bBreak ? 2.f : 0.f } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                    UINT stride = sizeof(Vtx), off = 0; ctx->IASetVertexBuffers(0, 1, g.vb.GetAddressOf(), &stride, &off); ctx->IASetIndexBuffer(g.ib.Get(), DXGI_FORMAT_R32_UINT, 0);
                    ctx->DrawIndexed(g.n, 0, 0);
                }
                ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
            }
            if (settings.blockPreview && Playing() && targetValid && bStage == 0) {   // see-through preview of the next block
                if (ghostKey != targetValue) {
                    ghostKey = targetValue;
                    MeshInput in; in.pos = { 0, 0, 0 }; in.blocks.assign(PAD * PAD * PAD, AIR); in.blocks[padIdx(0, 0, 0)] = targetValue;
                    ChunkMesh cm; buildMesh(reg, in, cm);
                    MeshData all = cm.opaque; uint32_t base = (uint32_t)all.v.size();
                    all.v.insert(all.v.end(), cm.cutout.v.begin(), cm.cutout.v.end()); for (uint32_t i : cm.cutout.i) all.i.push_back(base + i);
                    Upload(all, vbGhost, ibGhost, nGhost);
                }
                if (nGhost) {
                    ChunkCB cc{ { (float)(tx - camPos.x), (float)(ty - camPos.y), (float)(tz - camPos.z), 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                    ctx->OMSetBlendState(bsAlpha.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->PSSetShader(psGhost.Get(), nullptr, 0);
                    UINT stride = sizeof(Vtx), off = 0; ctx->IASetVertexBuffers(0, 1, vbGhost.GetAddressOf(), &stride, &off); ctx->IASetIndexBuffer(ibGhost.Get(), DXGI_FORMAT_R32_UINT, 0);
                    ctx->DrawIndexed(nGhost, 0, 0);
                    ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0);
                }
            }
            if (toolMode && toolSel == 2 && !placing.empty() && !playMode) {   // the object you are placing, see-through
                WorldObject o; o.scale = placeScale;
                if (PlacePose(o)) {
                    ctx->OMSetBlendState(bsAlpha.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->PSSetShader(psGhost.Get(), nullptr, 0);
                    DrawObject(o, 0); DrawObject(o, 1);
                    ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0);
                }
            }
            ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), dsv.Get());
        }

        GpuMark("rain, snow");
        // ---- rain or snow, then lightning
        if ((W.rain > 0.02f || W.snow > 0.02f) && !noDrops) {
            ctx->OMSetBlendState(bsAlpha.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->RSSetState(rsNoCull.Get());
            ctx->IASetInputLayout(nullptr); ctx->PSSetShader(psRain.Get(), nullptr, 0);
            if (skyMap) ctx->VSSetShaderResources(4, 1, skyMapSRV.GetAddressOf());   // the drops look up where they land
            ctx->VSSetShader(vsRainFar.Get(), nullptr, 0); ctx->Draw(6 * 9000, 0);     // far out: fills the distance
            ctx->VSSetShader(vsRain.Get(), nullptr, 0); ctx->Draw(12 * 16000, 0);      // near: they land, splash and ripple
            { ID3D11ShaderResourceView* n1[1] = {}; ctx->VSSetShaderResources(4, 1, n1); }
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
        }
        if (skyMap && fc.wet2[1] > 0.01f && vsDrips) {   // drips off roofs and ledges while it is wet
            ctx->OMSetBlendState(bsAlpha.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->RSSetState(rsNoCull.Get());
            ctx->IASetInputLayout(nullptr); ctx->PSSetShader(psRain.Get(), nullptr, 0);
            ctx->VSSetShaderResources(4, 1, skyMapSRV.GetAddressOf());
            ctx->VSSetShader(vsDrips.Get(), nullptr, 0); ctx->Draw(6 * 6000, 0);
            { ID3D11ShaderResourceView* n1[1] = {}; ctx->VSSetShaderResources(4, 1, n1); }
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
        }
        if (weather.boltAge < 0.45 && E.atmosphere > 0.5f) DrawBolt();

        if (CockpitOn()) {
            GpuMark("cockpit"); DrawCockpit(fc, false); ctx->PSSetShaderResources(0, 5, srvs); ctx->PSSetSamplers(0, 3, samps);
        }
        if (cookBake.on && cookBake.grab) GrabProbeFace();   // (a room's reflection picture: without the fog)
        GpuMark("clouds, fog");
        // ---- clouds and ground fog over the picture (needs the depth: unbind it as a target first)
        ctx->PSSetShaderResources(0, 4, none);
        fogGridNow = settings.fogGrid && psFogGrid;
        if (fogGridNow) {   // the fog grid first: the sun's shadow for its light shafts
            ID3D11ShaderResourceView* sh = shadows ? shadowSRV.Get() : nullptr; ctx->PSSetShaderResources(1, 1, &sh); ctx->PSSetShaderResources(3, 1, noiseSRV.GetAddressOf());   // (and the noise: the hill fog's shapes)
            RenderFogGrid();
            ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(1, 1, &n1); ctx->PSSetShaderResources(3, 1, &n1);
            ctx->RSSetViewports(1, &v);
        } else fogHistOk = false;
        if (!fogGridNow) { cookCB.fogG[3] = 0; UploadCookCB(); }   // (the picture: the old way)
        ctx->OMSetRenderTargets(1, volLowRTV.GetAddressOf(), nullptr);   // what the air adds and lets through: on the smaller picture
        ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->IASetInputLayout(nullptr); ctx->RSSetState(rsNoCull.Get()); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        { D3D11_VIEWPORT lv{ 0, 0, (float)lowW, (float)lowH, 0, 1 }; ctx->RSSetViewports(1, &lv); }
        ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psVolumeLow.Get(), nullptr, 0);
        { ID3D11ShaderResourceView* v4[4] = { reflSRV.Get(), shadows ? shadowSRV.Get() : nullptr, depthSRV.Get(), noiseSRV.Get() }; ctx->PSSetShaderResources(0, 4, v4); }
        if (fogGridNow) { FrameCB f2 = fc; f2.lookFog[3] = 0; SetFrame(f2); }   // (the grid has the lights' glow already)
        ctx->Draw(3, 0);
        if (fc.hill[0] > 0 && psHillFog) { ctx->OMSetBlendState(bsAir.Get(), nullptr, 0xFFFFFFFF); ctx->PSSetShader(psHillFog.Get(), nullptr, 0); ctx->Draw(3, 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); }   // the fog in the hills, in front of the clouds
        if (fogGridNow) SetFrame(fc);
        ctx->RSSetViewports(1, &v);
        ctx->OMSetRenderTargets(1, volRTV.GetAddressOf(), nullptr); ctx->PSSetShader(psVolume.Get(), nullptr, 0);   // the picture through it, full size
        { ID3D11ShaderResourceView* vl = volLowSRV.Get(); ctx->PSSetShaderResources(41, 1, &vl); }
        ctx->Draw(3, 0);
        { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(41, 1, &n1); }

        GpuMark("depth of field"); DrawFocus(); ctx->RSSetViewports(1, &v);   // (before sparks and blades' light: they write no depth, so what is behind them would make them soft)
        GpuMark("particles, effects");
        // ---- glowing effects after the clouds and fog: they do not write depth, so the clouds (far away) would cover them
        ctx->PSSetShaderResources(0, 4, none);
        ctx->OMSetRenderTargets(1, volRTV.GetAddressOf(), waterNow ? depthCopyDSV.Get() : dsv.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());   // (water in front never hides them)
        ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 5, srvs); ctx->PSSetSamplers(0, 3, samps);
        BindFrame();
        DrawParticles();
        if (E.particleKind > 0.5f && E.particleAmount > 0.01f) {   // dust, embers, spores or ice sparkles floating in the air
            ctx->OMSetBlendState(bsAlpha.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->RSSetState(rsNoCull.Get());
            ctx->IASetInputLayout(nullptr); ctx->VSSetShader(vsDust.Get(), nullptr, 0); ctx->PSSetShader(psRain.Get(), nullptr, 0);
            if (skyMap) ctx->VSSetShaderResources(4, 1, skyMapSRV.GetAddressOf());   // (the dark zones' squares start on the ground: where it is)
            ctx->Draw(6 * 14000, 0);
            { ID3D11ShaderResourceView* n1[1] = {}; ctx->VSSetShaderResources(4, 1, n1); }
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
        }
        ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->PSSetShaderResources(0, 5, none);
        // back to full-screen drawing for bloom and the final picture (they only set their pixel shaders)
        ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->RSSetState(rsNoCull.Get());
        ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->VSSetShader(vsSky.Get(), nullptr, 0);
        { D3D11_VIEWPORT fv{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &fv); }

        GpuMark("motion blur");
        {   // ---- motion blur: the picture smeared along how the camera moved it (into the other full picture, then the two swap names)
            V3 jd = camPos - blurPrevCam; bool jumped = std::sqrt(jd.x * jd.x + jd.y * jd.y + jd.z * jd.z) > 4; blurPrevCam = camPos;
            if (dot(camFwdNow, blurPrevFwd) < 0.9) jumped = true;   // (a cut to another view: nothing to smear)
            blurPrevFwd = camFwdNow;
            const bool inCut = false;   // (cutscenes come back with their new editor)
            if (settings.motionBlur > 0.01f && !jumped && !paused && vrEye < 0 && !inCut) {   // (never in VR: it makes people feel sick)
                float k = (float)std::clamp(settings.motionBlur * (1.0 / 60) / std::max(frameDt, 1e-3), 0.0, 4.0);   // (the same smear at any frame rate: a sixtieth of a second at most)
                ChunkCB cc{ { k, playMode ? 0.0021f : 0.f, 0.06f, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                BindFrame(false);
                ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), nullptr); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
                ctx->RSSetState(rsNoCull.Get()); ctx->IASetInputLayout(nullptr); ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psMotionBlur.Get(), nullptr, 0);
                { ID3D11ShaderResourceView* s3[3] = { volSRV.Get(), nullptr, depthSRV.Get() }; ctx->PSSetShaderResources(0, 3, s3); }
                ctx->Draw(3, 0);
                { ID3D11ShaderResourceView* n3[3] = {}; ctx->PSSetShaderResources(0, 3, n3); }
                std::swap(volTex, reflTex); std::swap(volRTV, reflRTV); std::swap(volSRV, reflSRV);
            }
        }
        GpuMark("bloom");
        // ---- bloom: shrink the picture step by step, then add the blurry copies back up
        ctx->PSSetShaderResources(0, 4, none);
        bool bloom = settings.bloom > 0 && !bloomLv.empty();
        ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf());
        if (bloom) {
            ctx->PSSetShader(psBloomDown.Get(), nullptr, 0);
            for (size_t i = 0; i < bloomLv.size(); i++) {
                ID3D11ShaderResourceView* src = i == 0 ? volSRV.Get() : bloomLv[i - 1].srv.Get();
                float sw = i == 0 ? (float)rw : (float)bloomLv[i - 1].w, sh2 = i == 0 ? (float)rh : (float)bloomLv[i - 1].h;
                ChunkCB cc{ { 1 / sw, 1 / sh2, 1, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                ctx->OMSetRenderTargets(1, bloomLv[i].rtv.GetAddressOf(), nullptr);
                D3D11_VIEWPORT bv{ 0, 0, (float)bloomLv[i].w, (float)bloomLv[i].h, 0, 1 }; ctx->RSSetViewports(1, &bv);
                ctx->PSSetShaderResources(0, 1, &src); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 1, none);
            }
            ctx->PSSetShader(psBloomUp.Get(), nullptr, 0); ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF);
            const float spread = std::clamp(lookState.now.bloomSize, 0.3f, 2.5f);   // the look: wider glow = the blurrier levels count more
            for (size_t i = bloomLv.size() - 1; i > 0; i--) {
                ChunkCB cc{ { 1.f / bloomLv[i].w, 1.f / bloomLv[i].h, spread, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                ctx->OMSetRenderTargets(1, bloomLv[i - 1].rtv.GetAddressOf(), nullptr);
                D3D11_VIEWPORT bv{ 0, 0, (float)bloomLv[i - 1].w, (float)bloomLv[i - 1].h, 0, 1 }; ctx->RSSetViewports(1, &bv);
                ID3D11ShaderResourceView* src = bloomLv[i].srv.Get(); ctx->PSSetShaderResources(0, 1, &src); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 1, none);
            }
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
            D3D11_VIEWPORT fv{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &fv);
        }

        GpuMark("eye adaptation");
        // ---- the colour look, and the eye adapting to how bright the picture is
        const ColorLook& lk = lookState.now; bool adaptOn = settings.eyeAdapt && lk.adapt > 0.001f;
        {
            LookCB lc{}; auto lin = [](uint32_t c, float* o) { for (int k = 0; k < 3; k++) o[k] = std::pow(((c >> (16 - 8 * k)) & 255) / 255.f, 2.2f); };
            lc.k0[0] = (float)(int)lk.curve; if (info.lightStyle == LightStyle::UE && lc.k0[0] < 0.5f) lc.k0[0] = 1; lc.k0[1] = lk.exposure; lc.k0[2] = lk.contrast; lc.k0[3] = lk.saturation;   // (UE: the film curve, unless the look picks its own)
            lc.k1[0] = lk.warmth; lc.k1[1] = settings.filmFx ? lk.fringes : 0; lc.k1[2] = settings.filmFx ? lk.grain : 0; lc.k1[3] = lk.vignette;
            lin(lk.shadows, lc.shadow); lc.shadow[3] = lk.shadowsAmount; lin(lk.highlights, lc.high); lc.high[3] = lk.highlightsAmount;
            lc.adapt[0] = adaptOn ? lk.adapt : 0; lc.adapt[1] = std::min(ImGui::GetIO().DeltaTime, 0.1f); lc.adapt[2] = std::max(0.05f, lk.adaptSpeed); lc.adapt[3] = nightEyeLimit;
            for (int k = 0; k < 4; k++) { lc.death[k] = 0; lc.deathCol[k] = 0; }   // (no visor death sequence)
            {   // the sun's lens flare: where it is on screen (in front of you, above the horizon, by day, not under water)
                float d[3] = { fc.sunDir[0], fc.sunDir[1], fc.sunDir[2] };
                float z = d[0] * fc.camF[0] + d[1] * fc.camF[1] + d[2] * fc.camF[2];
                float strength = settings.lensFlares ? std::max(0.f, lk.flare) : 0.f;
                strength *= std::clamp((d[1] + 0.03f) * 12, 0.f, 1.f) * (1 - nightAmount) * (fc.envPart[2] > 0.5f ? 0.f : 1.f);
                {   // is anything between you and the sun? (blocks, shut doors) - the picture can't tell when the sun is off screen
                    float want = 1; V3 sd{ d[0], d[1], d[2] }; Hit hh;
                    if (world && (world->raycast(camPos, sd, 384, hh) || world->sightBlocked(camPos, sd, 384) < 384)) want = 0;
                    sunSeen += (want - sunSeen) * std::min(1.f, ImGui::GetIO().DeltaTime * 10);
                    strength *= sunSeen;
                }
                if (z > 0.05f && strength > 0) {
                    float x = (d[0] * fc.camR[0] + d[1] * fc.camR[1] + d[2] * fc.camR[2]) / (z * fc.proj[0] * fc.proj[1]), y = (d[0] * fc.camU[0] + d[1] * fc.camU[1] + d[2] * fc.camU[2]) / (z * fc.proj[0]);
                    float edge = std::clamp(1.6f - std::max(std::fabs(x), std::fabs(y)), 0.f, 1.f);
                    lc.flare[0] = x; lc.flare[1] = y; lc.flare[2] = strength * edge;
                    float m = std::max({ fc.sunColor[0], fc.sunColor[1], fc.sunColor[2], 1e-3f }); for (int k = 0; k < 3; k++) lc.flareCol[k] = fc.sunColor[k] / m;
                }
            }
            DarkZoneStep(ImGui::GetIO().DeltaTime); DarkZoneCB(lc); ZoneCB(lc);   // (the dark zones: in the final picture)
            ctx->UpdateSubresource(cbLook.Get(), 0, nullptr, &lc, 0, 0); ctx->PSSetConstantBuffers(10, 1, cbLook.GetAddressOf());
        }
        if (adaptOn) {
            ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psLumLog.Get(), nullptr, 0);
            ctx->OMSetRenderTargets(1, lumRTV.GetAddressOf(), nullptr); D3D11_VIEWPORT lv{ 0, 0, 256, 256, 0, 1 }; ctx->RSSetViewports(1, &lv);
            { ID3D11ShaderResourceView* h[3] = { volSRV.Get(), nullptr, depthSRV.Get() }; ctx->PSSetShaderResources(0, 3, h); } ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 3, none);
            ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->GenerateMips(lumSRV.Get());
            int nx = 1 - adaptCur; ctx->PSSetShader(psAdapt.Get(), nullptr, 0);
            ctx->OMSetRenderTargets(1, adaptRTV[nx].GetAddressOf(), nullptr); D3D11_VIEWPORT av{ 0, 0, 1, 1, 0, 1 }; ctx->RSSetViewports(1, &av);
            { ID3D11ShaderResourceView* a[2] = { adaptSRV[adaptCur].Get(), lumSRV.Get() }; ctx->PSSetShaderResources(16, 2, a); } ctx->Draw(3, 0);
            { ID3D11ShaderResourceView* n2[2] = { nullptr, nullptr }; ctx->PSSetShaderResources(16, 2, n2); }
            adaptCur = nx; D3D11_VIEWPORT fv{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &fv);
        }

        GpuMark("final picture, anti-aliasing");
        // ---- final picture: exposure + filmic curve into the window (or the editor's viewport picture); paused: first into a picture to blur
        bool blurOn = blurAmt > 0.005f && blurSrc.rtv && blurLv.size() == 4;
        ID3D11RenderTargetView* finalTgt = blurOn ? blurSrc.rtv.Get() : out;
        bool aaOn = !temporal && settings.antiAlias > 0 && aaSrc.rtv && aaSrc.w == rw && aaSrc.h == rh;   // (PrimeScaler smooths the edges itself)   // anti-aliasing: first into a picture, then smoothed into where it goes
        { ID3D11RenderTargetView* tgt = aaOn ? aaSrc.rtv.Get() : finalTgt; ctx->OMSetRenderTargets(1, &tgt, nullptr); }
        ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psPost.Get(), nullptr, 0);
        {   // the picture's look over the world (what was the visor's): plain - nothing tinted, outlined or lined
            VisorCB vc{};
            for (int k = 0; k < 4; k++) vc.tint[k] = 1; vc.tint[3] = 0; vc.grade[0] = vc.grade[1] = vc.grade[2] = 1; vc.grade[3] = 0;
            if (wheelAmt > 0) { vc.grade[0] = 1 - wheelAmt; vc.grade[2] = 1 - 0.25f * wheelAmt; vc.grade[3] = 0.8f * wheelAmt; }   // (the magic wheel: the world grey, darker, darker at the edges)
            vc.lines[1] = 240; vc.edge[0] = vc.edge[1] = vc.edge[2] = 1; vc.misc[1] = (float)std::fmod(uiClock, 1000.0);
            vc.hud[0] = vc.hud[1] = -1;
            ctx->UpdateSubresource(cbVisor.Get(), 0, nullptr, &vc, 0, 0); ctx->PSSetConstantBuffers(6, 1, cbVisor.GetAddressOf());
        }
        { ID3D11ShaderResourceView* pv[3] = { volSRV.Get(), bloom ? bloomLv[0].srv.Get() : nullptr, depthSRV.Get() }; ctx->PSSetShaderResources(0, 3, pv); ctx->PSSetShaderResources(3, 1, noiseSRV.GetAddressOf()); }   // (the noise: the fog on the ground, in front of the zones)
        { ID3D11ShaderResourceView* s5 = surfSRV.Get(); ctx->PSSetShaderResources(5, 1, &s5); }   // (the dark zones' outlines: the surfaces' directions)
        { ID3D11ShaderResourceView* ms = nullptr; ctx->PSSetShaderResources(11, 1, &ms); }
        { ID3D11ShaderResourceView* ex = adaptOn ? adaptSRV[adaptCur].Get() : nullptr; ctx->PSSetShaderResources(16, 1, &ex); }
        { ID3D11ShaderResourceView* face = nullptr; ctx->PSSetShaderResources(54, 1, &face); ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf()); }
        ctx->Draw(3, 0);
        { ID3D11ShaderResourceView* nx = nullptr; ctx->PSSetShaderResources(16, 1, &nx); ctx->PSSetShaderResources(54, 1, &nx); }
        ctx->PSSetShaderResources(0, 4, none); { ID3D11ShaderResourceView* nm = nullptr; ctx->PSSetShaderResources(11, 1, &nm); ctx->PSSetShaderResources(5, 1, &nm); }
        if (aaOn) {   // smooth the jagged edges
            ctx->OMSetRenderTargets(1, &finalTgt, nullptr); ctx->PSSetShader(psAA.Get(), nullptr, 0); ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf());
            ctx->PSSetShaderResources(35, 1, aaSrc.srv.GetAddressOf()); ctx->PSSetShaderResources(2, 1, depthSRV.GetAddressOf()); ctx->Draw(3, 0);
            ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(35, 1, &n1); ctx->PSSetShaderResources(2, 1, &n1);
            ctx->PSSetShader(psPost.Get(), nullptr, 0);
        }
        if (blurOn) {   // the menu blur: shrink four times, grow back (each step softer), then over the window - the helmet's parts stay sharp
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf());
            ctx->PSSetShader(psBloomDown.Get(), nullptr, 0);
            for (int i = 0; i < 4; i++) {
                const BloomLevel& srcL = i == 0 ? blurSrc : blurLv[i - 1];
                ChunkCB cc{ { 1.f / srcL.w, 1.f / srcL.h, 1, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                ctx->OMSetRenderTargets(1, blurLv[i].rtv.GetAddressOf(), nullptr); D3D11_VIEWPORT bv{ 0, 0, (float)blurLv[i].w, (float)blurLv[i].h, 0, 1 }; ctx->RSSetViewports(1, &bv);
                ID3D11ShaderResourceView* sv = srcL.srv.Get(); ctx->PSSetShaderResources(0, 1, &sv); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 1, none);
            }
            ctx->PSSetShader(psBloomUp.Get(), nullptr, 0);
            for (int i = 3; i > 0; i--) {
                ChunkCB cc{ { 1.f / blurLv[i].w, 1.f / blurLv[i].h, 1, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                ctx->OMSetRenderTargets(1, blurLv[i - 1].rtv.GetAddressOf(), nullptr); D3D11_VIEWPORT bv{ 0, 0, (float)blurLv[i - 1].w, (float)blurLv[i - 1].h, 0, 1 }; ctx->RSSetViewports(1, &bv);
                ID3D11ShaderResourceView* sv = blurLv[i].srv.Get(); ctx->PSSetShaderResources(0, 1, &sv); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 1, none);
            }
            D3D11_VIEWPORT fv{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &fv);
            ChunkCB cc{ { std::clamp(blurAmt, 0.f, 1.f), 0, 0, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
            ctx->OMSetRenderTargets(1, &out, nullptr); ctx->PSSetShader(psBlurComp.Get(), nullptr, 0);
            { ID3D11ShaderResourceView* bs[3] = { blurSrc.srv.Get(), blurLv[0].srv.Get(), depthSRV.Get() }; ctx->PSSetShaderResources(0, 3, bs); }
            ctx->Draw(3, 0);
            ctx->PSSetShaderResources(0, 4, none);
        }
        GpuMark("fitting to the screen, HUD");
        if (scaledNow) {   // fitted to the screen: enlarged and sharpened, or (supersampled) averaged down
            rw = dispW; rh = dispH; out = outScreen;
            ctx->OMSetRenderTargets(1, &out, nullptr); D3D11_VIEWPORT fv{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &fv);
            ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->RSSetState(rsNoCull.Get()); ctx->IASetInputLayout(nullptr);
            ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetSamplers(3, 1, sampClamp.GetAddressOf());
            if (temporal) {   // PrimeScaler: this frame and the ones before, into its memory at the screen's size; then sharpened onto the screen
                if (primeHist[0].w != rw || primeHist[0].h != rh || !primeHist[0].rtv) {
                    for (BloomLevel& L : primeHist) {
                        L = BloomLevel{}; L.w = rw; L.h = rh;
                        D3D11_TEXTURE2D_DESC hd{}; hd.Width = (UINT)rw; hd.Height = (UINT)rh; hd.MipLevels = 1; hd.ArraySize = 1; hd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; hd.SampleDesc.Count = 1; hd.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
                        HR(dev->CreateTexture2D(&hd, nullptr, &L.tex)); HR(dev->CreateRenderTargetView(L.tex.Get(), nullptr, &L.rtv)); HR(dev->CreateShaderResourceView(L.tex.Get(), nullptr, &L.srv));
                    }
                    primeOk = false;
                }
                V3 jd = camPos - primePrevCam;
                if (outScreen != primeLastOut || frameNo != primeFrame + (vrEye >= 0 ? 2 : 1) || std::sqrt(jd.x * jd.x + jd.y * jd.y + jd.z * jd.z) > 4) primeOk = false;   // a new view, a skipped frame, a jump: start again
                int nx = 1 - primeCur;
                float lowK = std::clamp(1.f - (float)sceneW / std::max(1, rw) * 2.f, 0.f, 1.f);   // 0 at 50% and above, up to 1 at 0%: below 50% a longer memory and more sharpening
                ChunkCB cc{ { jitX, jitY, primeOk ? 0.f : 1.f, std::clamp(settings.upSharp + lowK * 0.6f, 0.f, 1.f) }, { (float)rw, (float)rh, (float)sceneW, (float)sceneH },
                            { playMode ? 0.0021f : 0.f, sceneW < rw ? 14.f + lowK * 30.f : 9.f, primePrevZOk && primeOk ? 1.f : 0.f, 0 } };
                ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
                BindFrame(false);
                ctx->OMSetRenderTargets(1, primeHist[nx].rtv.GetAddressOf(), nullptr); ctx->PSSetShader(psPrimeScale.Get(), nullptr, 0);
                { ID3D11ShaderResourceView* d1 = depthSRV.Get(); ctx->PSSetShaderResources(2, 1, &d1); ctx->PSSetShaderResources(40, 1, upSrc.srv.GetAddressOf()); ctx->PSSetShaderResources(42, 1, primeHist[primeCur].srv.GetAddressOf());
                  ID3D11ShaderResourceView* pz = primePrevZOk ? primePrevZSRV.Get() : nullptr; ctx->PSSetShaderResources(52, 1, &pz); }
                ctx->Draw(3, 0);
                { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(2, 1, &n1); ctx->PSSetShaderResources(40, 1, &n1); ctx->PSSetShaderResources(42, 1, &n1); ctx->PSSetShaderResources(52, 1, &n1); }
                {   // this frame's depth, for the next frame (where it doesn't match: something moved there)
                    D3D11_TEXTURE2D_DESC dd; depthTex->GetDesc(&dd);
                    D3D11_TEXTURE2D_DESC pd{}; if (primePrevZ) primePrevZ->GetDesc(&pd);
                    if (!primePrevZ || pd.Width != dd.Width || pd.Height != dd.Height) {
                        primePrevZ.Reset(); primePrevZSRV.Reset(); D3D11_TEXTURE2D_DESC nd = dd; nd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                        HR(dev->CreateTexture2D(&nd, nullptr, &primePrevZ));
                        D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_FLOAT; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = 1; HR(dev->CreateShaderResourceView(primePrevZ.Get(), &sv, &primePrevZSRV));
                    }
                    ctx->CopyResource(primePrevZ.Get(), depthTex.Get()); primePrevZOk = true;
                }
                ctx->OMSetRenderTargets(1, &out, nullptr); ctx->PSSetShader(psPrimeSharpen.Get(), nullptr, 0);
                ctx->PSSetShaderResources(42, 1, primeHist[nx].srv.GetAddressOf()); ctx->Draw(3, 0);
                { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(42, 1, &n1); }
                primeCur = nx; primeOk = true; primePrevCam = camPos; primeFrame = frameNo; primeLastOut = outScreen;
            } else {
                ctx->PSSetShader(dsFrame && psUpscalePoint ? psUpscalePoint.Get() : psUpscale.Get(), nullptr, 0);
                ctx->PSSetShaderResources(40, 1, upSrc.srv.GetAddressOf()); ctx->Draw(3, 0);
                ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(40, 1, &n1);
            }
            ctx->RSSetState(rsCull.Get());
        }
    }

bool App::Project(V3 p, ImVec2& out) const {   // world point -> screen (for the block outline)
        V3 rel = p - camPos;
        XMVECTOR c = XMVector4Transform(XMVectorSet((float)rel.x, (float)rel.y, (float)rel.z, 1), view * proj); float w = XMVectorGetW(c);
        if (w < 0.05f) return false;
        out = ImVec2(vx + (XMVectorGetX(c) / w * 0.5f + 0.5f) * rw, vy + (0.5f - XMVectorGetY(c) / w * 0.5f) * rh); return true;
    }

void App::Line3D(ImDrawList* dl, V3 a, V3 b, ImU32 col) {
        // clip against the near plane in camera space, then project
        V3 ra = a - camPos, rb = b - camPos;
        XMVECTOR va = XMVector3TransformCoord(XMVectorSet((float)ra.x, (float)ra.y, (float)ra.z, 1), view), vb = XMVector3TransformCoord(XMVectorSet((float)rb.x, (float)rb.y, (float)rb.z, 1), view);
        float za = XMVectorGetZ(va), zb = XMVectorGetZ(vb), n = 0.06f; if (za < n && zb < n) return;
        if (za < n) va = XMVectorLerp(va, vb, (n - za) / (zb - za)); else if (zb < n) vb = XMVectorLerp(vb, va, (n - zb) / (za - zb));
        auto scr = [&](XMVECTOR v) { XMVECTOR c = XMVector4Transform(XMVectorSetW(v, 1), proj); float w = XMVectorGetW(c); return ImVec2(vx + (XMVectorGetX(c) / w * 0.5f + 0.5f) * rw, vy + (0.5f - XMVectorGetY(c) / w * 0.5f) * rh); };
        dl->AddLine(scr(va), scr(vb), col, 2.f);
    }

// ---------------------------------------------------------------- the dark zones (Lorey's concept: the swallowed lands)
std::vector<EnvZone> App::DarkZonesNow() const {
        std::vector<EnvZone> v; for (const EnvZone& z : info.zones) if (z.dark && !z.gone()) v.push_back(z);
        if (info.environment == "dark") {   // the world's own air: one zone around everything (its middle never reached: the edge's far-seeing fog)
            EnvZone w; w.name = "(the world)"; w.env = "dark"; w.dark = true; w.deep = 1e7f; I3 c{ ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z) };
            w.lo = { c.x - 50000, c.y - 50000, c.z - 50000 }; w.hi = { c.x + 50000, c.y + 50000, c.z + 50000 }; v.push_back(w);
        }
        return v;
    }
void App::BeaconsStep(double dt) {   // a lit beacon's zones lift, from it outward (lit before: they are gone)
        if (!playMode) { if (!beaconLit.empty() || std::any_of(info.zones.begin(), info.zones.end(), [](const EnvZone& z) { return z.front >= 0; })) { beaconLit.clear(); if (shotDir.empty()) for (EnvZone& z : info.zones) z.front = -1; } return; }
        for (EnvZone& z : info.zones) {
            if (!z.beacon) continue; const WorldObject* b = nullptr; for (const WorldObject& o : objects) if (o.id == z.beacon && o.kind == ObjKind::Beacon) b = &o;
            if (!b || !inv.has(z.beacon)) { z.front = -1; continue; }
            auto it = beaconLit.emplace(z.beacon, 1e6).first; z.lift(LightAt(*b), it->second);
        }
        for (auto& kv : beaconLit) kv.second += dt;
    }
void App::DarkZoneStep(double dt) {   // how far he is in one, and how deep (the camera in the editor)
        V3 at = playMode ? player.feet + V3{ 0, 0.9, 0 } : camPos; float in = 0, deep = 0;
        for (const EnvZone& z : DarkZonesNow()) { float d = z.depthAt(at); if (d >= 0) { in = 1; deep = std::max(deep, d); } }
        float k = (float)std::min(1.0, std::max(0.0, dt) * 8);
        heroDarkIn += (in - heroDarkIn) * k; heroDarkDeep += (deep - heroDarkDeep) * (float)std::min(1.0, std::max(0.0, dt) * 2);
        if (in <= 0 && heroDarkIn < 0.01f) heroDarkIn = 0;
    }
bool App::DarkLantern(V3& at) const {   // Wren carries it in the dark zones: at his right hip, a little ahead
        if (shotLantern) { at = shotLanternAt; return true; }
        if (!playMode || heroDarkIn <= 0.01f) return false; if (heroLanternOn) { at = heroLanternMid; return true; }
        V3 f{ std::sin(heroYaw), 0, std::cos(heroYaw) }, r{ f.z, 0, -f.x };
        at = player.feet + V3{ 0, std::max(0.3f, playRules.height) * 0.55, 0 } + f * 0.25 + r * 0.3;
        return true;
    }
void App::DarkZoneCB(LookCB& lc) const {   // the four dark zones nearest the camera, camera-relative, for the final picture
        std::vector<std::pair<double, const EnvZone*>> zs; std::vector<EnvZone> all = DarkZonesNow();
        for (const EnvZone& z : all) {
            double dx = std::max({ (double)z.lo.x - camPos.x, 0.0, camPos.x - (z.hi.x + 1.0) }), dy = std::max({ (double)z.lo.y - camPos.y, 0.0, camPos.y - (z.hi.y + 1.0) }), dz = std::max({ (double)z.lo.z - camPos.z, 0.0, camPos.z - (z.hi.z + 1.0) });
            zs.push_back({ dx * dx + dy * dy + dz * dz, &z });
        }
        std::sort(zs.begin(), zs.end(), [](auto& a, auto& b) { return a.first < b.first; });
        int n = (int)std::min<size_t>(4, zs.size());
        lc.dk0[0] = (float)n; lc.dk0[1] = (float)info.darkOutline; lc.dk0[2] = 2; lc.dk0[3] = (float)std::fmod(animTime, 3600.0);
        for (int i = 0; i < n; i++) {
            const EnvZone& z = *zs[i].second;
            lc.dkLo[i][0] = (float)(z.lo.x - camPos.x); lc.dkLo[i][1] = (float)(z.lo.y - camPos.y); lc.dkLo[i][2] = (float)(z.lo.z - camPos.z); lc.dkLo[i][3] = std::max(1.f, z.deep);
            lc.dkHi[i][0] = (float)(z.hi.x + 1 - camPos.x); lc.dkHi[i][1] = (float)(z.hi.y + 1 - camPos.y); lc.dkHi[i][2] = (float)(z.hi.z + 1 - camPos.z); lc.dkHi[i][3] = 0;
            V3 fr = z.from - camPos; lc.dkFront[i][0] = (float)fr.x; lc.dkFront[i][1] = (float)fr.y; lc.dkFront[i][2] = (float)fr.z; lc.dkFront[i][3] = z.front;
            const int nc = z.drawn() ? (int)std::min<size_t>(z.pts.size(), kZoneCorners) : 0; lc.dkN[i] = (float)nc; double turn = 0; for (int q = 0; q < nc; q++) { const MapPt& p = z.pts[q], & r = z.pts[(q + 1) % nc]; turn += p.x * r.z - p.z * r.x; }
            for (int q = 0; q < nc; q++) { const MapPt& p = z.pts[turn >= 0 ? q : nc - 1 - q]; lc.dkEdge[i * 16 + q / 2][(q & 1) * 2] = (float)(p.x - camPos.x); lc.dkEdge[i * 16 + q / 2][(q & 1) * 2 + 1] = (float)(p.z - camPos.z); }   // (the inside always on the left)
        }
        V3 la; bool lit = DarkLantern(la);
        if (!lit) la = playMode ? player.feet + V3{ 0, 1, 0 } : camPos;
        lc.dkLant[0] = (float)(la.x - camPos.x); lc.dkLant[1] = (float)(la.y - camPos.y); lc.dkLant[2] = (float)(la.z - camPos.z); lc.dkLant[3] = lit ? heroDarkIn : 0;
        std::vector<std::pair<double, const NpcRt*>> sw; if (playMode) for (const NpcRt& r : npcRt) if (r.placed && r.posed && r.dark.on && !r.at.lying) { V3 d = r.pos - camPos; double q = dot(d, d); if (q < 90 * 90) sw.push_back({ q, &r }); }
        std::sort(sw.begin(), sw.end(), [](auto& a, auto& b) { return a.first < b.first; }); const int ns = (int)std::min<size_t>(8, sw.size());
        for (int i = 0; i < ns; i++) { V3 d = sw[i].second->pos - camPos; lc.dkSw[i][0] = (float)d.x; lc.dkSw[i][1] = (float)d.y; lc.dkSw[i][2] = (float)d.z; lc.dkSw[i][3] = (float)sw[i].second->tall; }
        lc.dkCam[2] = (float)ns; lc.dkCam[3] = std::clamp((float)settings.flashes, 0.f, 1.f);   // (the bolts in the wall: as strong as "Flashing lights" allows)
       
        lc.dkCam[0] = heroDarkDeep; lc.dkCam[1] = std::clamp(1 - heroDarkDeep * 1.6f, 0.f, 1.f);   // (deep inside, even the smudge is gone)
    }
