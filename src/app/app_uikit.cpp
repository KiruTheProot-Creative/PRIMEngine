// app_uikit.cpp : part of App (app.h) - the game's dark fantasy look (Lorey's menus, 2026-12-15): ornate bronze frames over a dark
// scratched panel, the nameplates, the round medallion tabs, the Antlered Lantern crest, key caps, bronze bar housings and tips.
// The pictures (frame.png, frame_sel.png, panel.png, plate.png, crest.png) are the game's own art: read from the project's ui folder,
// never in the engine's repository. Without them the shapes are drawn plainly.
#include "app.h"

#include "uikit.h"
using namespace uik;

static void UiWrapCb(const ImDrawList*, const ImDrawCmd*) { g_app->ctx->PSSetSamplers(0, 1, g_app->sampLinear.GetAddressOf()); }   // (tiled, mipmapped)
static void UiSmoothCb(const ImDrawList*, const ImDrawCmd*) { g_app->ctx->PSSetSamplers(0, 1, g_app->sampClamp.GetAddressOf()); }   // (mipmapped: ImGui's own sampler leaves mipmaps out)

void App::UiArtLoad() {   // the project's ui pictures (again when the project changes)
        if (uiArtFor == projectDir) return;
        uiArtFor = projectDir;
        auto load = [&](const char* name, UiTex& t) {   // (the grey copy, name_gray.png, first: the look is grayscale since 2026-12-16)
            t = UiTex{}; int w = 0, h = 0; std::vector<uint8_t> px; std::string n = name, gray = n.substr(0, n.size() - 4) + "_gray.png";
            if (projectDir.empty()) return;
            bool got = false;   // (the ui folder; also where unzipping on Windows puts it: a folder named after the zip around it)
            for (const char* dir : { "/ui/", "/teneram_ui/ui/", "/teneram_ui/" }) if (!got) got = readImage(projectDir + dir + gray, w, h, px) || readImage(projectDir + dir + n, w, h, px);
            if (!got) return;
            if (w <= 0 || h <= 0) return;
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 0; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.Usage = D3D11_USAGE_DEFAULT; d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;   // (mipmapped: the crest is drawn far smaller than its picture)
            ComPtr<ID3D11Texture2D> tx;
            if (FAILED(dev->CreateTexture2D(&d, nullptr, &tx)) || FAILED(dev->CreateShaderResourceView(tx.Get(), nullptr, &t.srv))) { t.srv.Reset(); return; }
            ctx->UpdateSubresource(tx.Get(), 0, nullptr, px.data(), (UINT)w * 4, 0); ctx->GenerateMips(t.srv.Get()); t.w = w; t.h = h;
        };
        load("frame.png", uiFrame); load("frame_sel.png", uiFrameSel); load("panel.png", uiPanel); load("plate.png", uiPlate); load("crest.png", uiCrest); load("hero.png", uiHero);
        if (!projectDir.empty() && (!uiCrest.srv || !uiFrame.srv)) Toast("The game's pictures (crest.png, frame_gray.png ...) aren't in " + projectDir + "\\ui");
    }

void App::UiVGrad(ImDrawList* dl, ImVec2 a, ImVec2 b, uint32_t top, uint32_t mid, uint32_t bottom, float alpha) {   // a vertical gradient through three colours
        float m = (a.y + b.y) * 0.5f;
        dl->AddRectFilledMultiColor(a, ImVec2(b.x, m), col(top, alpha), col(top, alpha), col(mid, alpha), col(mid, alpha));
        dl->AddRectFilledMultiColor(ImVec2(a.x, m), b, col(mid, alpha), col(mid, alpha), col(bottom, alpha), col(bottom, alpha));
    }
void App::UiRadial(ImDrawList* dl, ImVec2 c, float r, uint32_t inner, uint32_t outer, float alpha) {   // a round radial gradient (rings, outside in)
        const int N = 14;
        for (int i = 0; i < N; i++) { float t = (float)i / (N - 1); dl->AddCircleFilled(c, r * (1 - t * 0.86f), mix(outer, inner, t, alpha), 48); }
    }
void App::UiGlow(ImDrawList* dl, ImVec2 c, float r, uint32_t rgb, float alpha) {   // a soft round glow
        for (int i = 0; i < 10; i++) { float t = (float)i / 10; dl->AddCircleFilled(c, r * (1 - t * 0.7f), col(rgb, alpha * 0.1f), 40); }
    }
void App::UiDiamond(ImDrawList* dl, ImVec2 c, float r, ImU32 fill, ImU32 stroke, float th) {
        ImVec2 p[4] = { ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y) };
        if (fill >> 24) dl->AddConvexPolyFilled(p, 4, fill);
        if (stroke >> 24) dl->AddPolyline(p, 4, stroke, ImDrawFlags_Closed, th);
    }

// a big panel: shadow, the dark scratched texture, a heavy inner shadow, the ornate bronze frame (the chosen one: gold, glowing)
void App::UiPanel(ImDrawList* dl, ImVec2 a, ImVec2 b, float s, bool selected) {
        UiArtLoad();
        for (int i = 4; i >= 1; i--) { float e = 8.f * i * s; dl->AddRectFilled(ImVec2(a.x - e * 0.6f, a.y - e * 0.3f + 10 * s), ImVec2(b.x + e * 0.6f, b.y + e + 10 * s), IM_COL32(0, 0, 0, 34), 6 * s * i); }   // (drop shadow)
        if (selected) for (int i = 4; i >= 1; i--) { float e = 10.f * i * s; dl->AddRect(ImVec2(a.x - e, a.y - e), ImVec2(b.x + e, b.y + e), col(pal::line, 0.05f), 0.f, 0, 10 * s); }
        dl->AddRectFilled(a, b, col(pal::panelBack));
        if (uiPanel.srv) {
            float tile = 256 * s;
            dl->AddCallback(UiWrapCb, nullptr);
            dl->AddImage((ImTextureID)(intptr_t)uiPanel.srv.Get(), a, b, ImVec2(0, 0), ImVec2((b.x - a.x) / tile, (b.y - a.y) / tile));
            dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        }
        float e = std::min(70 * s, std::min(b.x - a.x, b.y - a.y) * 0.3f); ImU32 dk = IM_COL32(0, 0, 0, 178), z = IM_COL32(0, 0, 0, 0);   // (the inner shadow)
        dl->AddRectFilledMultiColor(a, ImVec2(b.x, a.y + e), dk, dk, z, z); dl->AddRectFilledMultiColor(ImVec2(a.x, b.y - e), b, z, z, dk, dk);
        dl->AddRectFilledMultiColor(a, ImVec2(a.x + e, b.y), dk, z, z, dk); dl->AddRectFilledMultiColor(ImVec2(b.x - e, a.y), b, z, dk, dk, z);
        UiFrame(dl, a, b, s, selected);
    }
void App::UiFrame(ImDrawList* dl, ImVec2 a, ImVec2 b, float s, bool selected) {   // the frame alone (a 9-slice: 44 px corners of the 132 px picture, drawn 26 px, 9 px outside)
        UiArtLoad();
        const UiTex& t = selected && uiFrameSel.srv ? uiFrameSel : uiFrame;
        float o = 9 * s, c = 26 * s; ImVec2 A(a.x - o, a.y - o), B(b.x + o, b.y + o);
        if (t.srv) {
            float k = 44.f / t.w, k2 = 1 - k; ImTextureID id = (ImTextureID)(intptr_t)t.srv.Get();
            float xs[4] = { A.x, A.x + c, B.x - c, B.x }, ys[4] = { A.y, A.y + c, B.y - c, B.y }, us[4] = { 0, k, k2, 1 };
            dl->AddCallback(UiSmoothCb, nullptr);
            for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) if (!(i == 1 && j == 1)) dl->AddImage(id, ImVec2(xs[i], ys[j]), ImVec2(xs[i + 1], ys[j + 1]), ImVec2(us[i], us[j]), ImVec2(us[i + 1], us[j + 1]));
            dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
            return;
        }
        uint32_t br = selected ? pal::edgeBright : pal::line;   // (no picture: a bronze double line and a diamond in each corner)
        dl->AddRect(ImVec2(A.x + 4 * s, A.y + 4 * s), ImVec2(B.x - 4 * s, B.y - 4 * s), col(br, 0.9f), 0.f, 0, 1.5f * s);
        dl->AddRect(ImVec2(A.x + 9 * s, A.y + 9 * s), ImVec2(B.x - 9 * s, B.y - 9 * s), col(br, 0.45f), 0.f, 0, 1.f * s);
        for (ImVec2 p : { ImVec2(A.x + 6 * s, A.y + 6 * s), ImVec2(B.x - 6 * s, A.y + 6 * s), ImVec2(A.x + 6 * s, B.y - 6 * s), ImVec2(B.x - 6 * s, B.y - 6 * s) }) UiDiamond(dl, p, 6 * s, col(pal::back), col(br), 1.2f * s);
    }

// a nameplate (pointed ends): left edge at x, its middle at y; returns its width
float App::UiPlate(ImDrawList* dl, ImVec2 at, const char* text, float s, float align) {
        UiArtLoad();
        float tw = SpacedWidth(15 * s, text, 0.22f), cap = 28 * s, pad = 12 * s, w = cap * 2 + pad * 2 + tw, h = 40 * s;
        float x0 = std::round(at.x - w * align), y0 = std::round(at.y - h * 0.5f);
        if (uiPlate.srv) {
            ImTextureID id = (ImTextureID)(intptr_t)uiPlate.srv.Get(); float k = 40.f / uiPlate.w; dl->AddCallback(UiSmoothCb, nullptr);
            dl->AddImage(id, ImVec2(x0, y0), ImVec2(x0 + cap, y0 + h), ImVec2(0, 0), ImVec2(k, 1));
            dl->AddImage(id, ImVec2(x0 + cap, y0), ImVec2(x0 + w - cap, y0 + h), ImVec2(k, 0), ImVec2(1 - k, 1));
            dl->AddImage(id, ImVec2(x0 + w - cap, y0), ImVec2(x0 + w, y0 + h), ImVec2(1 - k, 0), ImVec2(1, 1));
            dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        } else {
            ImVec2 p[6] = { ImVec2(x0, y0 + h * 0.5f), ImVec2(x0 + cap * 0.6f, y0 + 4 * s), ImVec2(x0 + w - cap * 0.6f, y0 + 4 * s), ImVec2(x0 + w, y0 + h * 0.5f), ImVec2(x0 + w - cap * 0.6f, y0 + h - 4 * s), ImVec2(x0 + cap * 0.6f, y0 + h - 4 * s) };
            dl->AddConvexPolyFilled(p, 6, col(pal::plateBack)); dl->AddPolyline(p, 6, col(pal::line), ImDrawFlags_Closed, 1.5f * s);
        }
        SpacedText(dl, 15 * s, ImVec2(x0 + w * 0.5f, at.y), col(pal::plateText), text, 0.22f, 0.5f);
        return w;
    }

// the Antlered Lantern (crest.png, tinted); without it, a lantern-ish diamond
void App::UiCrest(ImDrawList* dl, ImVec2 c, float h, ImU32 tint) {
        UiArtLoad();
        if (uiCrest.srv) { float w = h * uiCrest.w / std::max(1, uiCrest.h); dl->AddCallback(UiSmoothCb, nullptr); dl->AddImage((ImTextureID)(intptr_t)uiCrest.srv.Get(), ImVec2(c.x - w * 0.5f, c.y - h * 0.5f), ImVec2(c.x + w * 0.5f, c.y + h * 0.5f), ImVec2(0, 0), ImVec2(1, 1), tint); dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr); return; }
        UiDiamond(dl, c, h * 0.42f, 0, tint, std::max(1.f, h * 0.05f)); UiDiamond(dl, c, h * 0.16f, tint);
    }

// the menu tabs' icons (Lorey's: bag, branching tree, folded map, book, anvil, gear), drawn in a 100 x 100 box
void App::UiIcon(ImDrawList* dl, int icon, ImVec2 c, float size, ImU32 cl, float th) {
        auto P = [&](float x, float y) { return ImVec2(c.x + (x - 50) * size / 100, c.y + (y - 50) * size / 100); };
        auto L = [&](std::initializer_list<float> v, bool closed = false) { std::vector<ImVec2> p; for (auto it = v.begin(); it != v.end(); it += 2) p.push_back(P(*it, *(it + 1))); dl->AddPolyline(p.data(), (int)p.size(), cl, closed ? ImDrawFlags_Closed : 0, th); };
        auto Q = [&](float x0, float y0, float cx, float cy, float x1, float y1) { dl->PathLineTo(P(x0, y0)); dl->PathBezierQuadraticCurveTo(P(cx, cy), P(x1, y1)); dl->PathStroke(cl, 0, th); };
        switch (icon) {
        case 0: Q(40, 30, 40, 22, 50, 22); Q(50, 22, 60, 22, 60, 30); L({ 28, 34, 72, 34, 76, 78, 24, 78 }, true); L({ 38, 48, 62, 48 }); break;   // bag
        case 1: L({ 50, 16, 50, 84 }); for (auto r : { std::array<float, 4>{ 40, 32, 26, 0 }, std::array<float, 4>{ 58, 30, 46, 0 }, std::array<float, 4>{ 74, 36, 66, 0 } }) { L({ 50, r[0], r[1], r[2] }); L({ 50, r[0], 100 - r[1], r[2] }); } break;   // tree
        case 2: L({ 22, 26, 40, 20, 60, 28, 78, 22, 78, 74, 60, 80, 40, 72, 22, 78 }, true); L({ 40, 20, 40, 72 }); L({ 60, 28, 60, 80 }); break;   // map
        case 3: L({ 36, 78, 74, 78, 74, 32 }); Q(74, 32, 74, 22, 64, 22); L({ 64, 22, 26, 22, 26, 68 }); Q(26, 68, 26, 78, 36, 78); L({ 36, 36, 62, 36 }); L({ 36, 48, 62, 48 }); L({ 36, 60, 54, 60 }); break;   // book
        case 4: L({ 24, 70, 76, 70, 70, 60, 30, 60 }, true); L({ 40, 60, 40, 52, 60, 52, 60, 60 }); L({ 58, 22, 74, 38 }); L({ 54, 26, 36, 44, 42, 50, 60, 32 }); break;   // anvil
        default: dl->AddCircle(P(50, 50), 20 * size / 100, cl, 32, th); for (int k = 0; k < 8; k++) { float an = k * 3.14159265f / 4; dl->AddLine(P(50 + std::cos(an) * 26, 50 + std::sin(an) * 26), P(50 + std::cos(an) * 32, 50 + std::sin(an) * 32), cl, th); } break;   // gear
        }
    }
// a round bronze medallion tab (open: bigger, ember inside, glowing)
void App::UiMedallion(ImDrawList* dl, ImVec2 c, bool open, int icon, float s) {
        float r = (open ? 32 : 27) * s;
        if (open) UiGlow(dl, c, r + 22 * s, pal::glow, 0.45f);
        dl->AddCircle(c, r + 4 * s, col(pal::line, 0.35f), 48, 1 * s);
        UiRadial(dl, ImVec2(c.x, c.y - r * 0.1f), r, open ? pal::activeInner : pal::tabInner, open ? pal::activeOuter : pal::tabOuter);
        dl->AddCircle(c, r, open ? col(pal::edgeBright) : col(pal::line, 0.75f), 48, 2 * s);
        UiIcon(dl, icon, c, (open ? 42 : 32) * s, open ? col(pal::iconOpen) : col(pal::icon), (open ? 2.6f : 2.f) * s);
    }
// a key in a thin bronze box; left edge at x, its middle at y; returns its width
float App::UiKeyCap(ImDrawList* dl, ImVec2 at, const char* key, float s, float fontPx) {
        float tw = SpacedWidth(fontPx * s, key, 0.05f), w = std::max(tw + 16 * s, 30 * s), h = (fontPx + 12) * s;
        dl->AddRect(ImVec2(at.x, at.y - h * 0.5f), ImVec2(at.x + w, at.y + h * 0.5f), col(pal::line, 0.5f), 0.f, 0, 1 * s);
        SpacedText(dl, fontPx * s, ImVec2(at.x + w * 0.5f, at.y), col(pal::line), key, 0.05f, 0.5f);
        return w;
    }
// Lorey's bar tip: a dark triangle with a bronze edge and a small gold one inside (14 x 22), its flat side at x, pointing dir
void App::UiBarTip(ImDrawList* dl, float x, float cy, float dir, float s) {
        auto P = [&](float px, float py) { return ImVec2(x + dir * px * s, cy + (py - 11) * s); };
        ImVec2 o[3] = { P(0, 2), P(12, 11), P(0, 20) }, in[3] = { P(2, 8), P(6, 11), P(2, 14) };
        dl->AddConvexPolyFilled(o, 3, col(pal::tipBack)); dl->AddPolyline(o, 3, col(pal::line), ImDrawFlags_Closed, 1.4f * s);
        dl->AddConvexPolyFilled(in, 3, col(pal::line));
    }
// a bar in its iron housing (a..b, the 1 px dark bronze border included): an outer black line and a drop shadow, a near-black inside
// with an inner shadow; the fill a three-step gradient with a light line on top; what was just lost a copper chunk; a shine over the
// top 40 %; tips: 1 a bronze tip after it, 2 on both ends
void App::UiBar(ImDrawList* dl, ImVec2 a, ImVec2 b, float frac, float lagFrac, uint32_t top, uint32_t mid, uint32_t bottom, float s, int tips) {
        frac = std::clamp(frac, 0.f, 1.f); lagFrac = std::clamp(lagFrac, 0.f, 1.f);
        for (int i = 3; i >= 1; i--) { float e = 2.f * i * s; dl->AddRectFilled(ImVec2(a.x - e * 0.5f, a.y + 2 * s - e * 0.3f), ImVec2(b.x + e * 0.5f, b.y + 2 * s + e), IM_COL32(0, 0, 0, 50)); }   // (drop shadow)
        dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), IM_COL32(0, 0, 0, 255), 0.f, 0, 1.f);
        dl->AddRect(a, b, col(pal::metalDark), 0.f, 0, 1.f);
        ImVec2 A(a.x + 1, a.y + 1), B(b.x - 1, b.y - 1); float w = B.x - A.x, h = B.y - A.y;
        dl->AddRectFilledMultiColor(A, B, col(0x050505), col(0x050505), col(0x131313), col(0x131313));
        if (lagFrac > frac + 1e-3f) dl->AddRectFilledMultiColor(ImVec2(A.x + w * frac, A.y), ImVec2(A.x + w * lagFrac, B.y), col(pal::lost0), col(pal::lost0), col(pal::lost1), col(pal::lost1));
        if (frac > 0) {
            ImVec2 fb(A.x + w * frac, B.y); UiVGrad(dl, A, fb, top, mid, bottom);
            dl->AddLine(ImVec2(A.x, A.y + 0.5f), ImVec2(fb.x, A.y + 0.5f), mix(top, 0xFFFFFF, 0.45f, 0.55f), 1);
        }
        float ish = std::min(h, 4 * s); dl->AddRectFilledMultiColor(A, ImVec2(B.x, A.y + ish), IM_COL32(0, 0, 0, frac > 0 ? 60 : 200), IM_COL32(0, 0, 0, frac > 0 ? 60 : 200), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0));   // (inner shadow)
        dl->AddRectFilledMultiColor(A, ImVec2(B.x, A.y + h * 0.4f), IM_COL32(255, 255, 255, 41), IM_COL32(255, 255, 255, 41), IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 0));   // (shine)
        float cy = (a.y + b.y) * 0.5f;
        if (tips >= 1) UiBarTip(dl, b.x, cy, 1, s);
        if (tips >= 2) UiBarTip(dl, a.x, cy, -1, s);
    }

// a bronze ring (rIn..rOut) lit from the top left: Lorey's diagonal gradient #d9bd85 / #7a6038 / #b89a62 / #4a3820
uint32_t App::UiBronzeAt(float t) {
        static const float at[4] = { 0, 0.35f, 0.6f, 1 }; static const uint32_t cs[4] = { pal::ring0, pal::ring1, pal::ring2, pal::ring3 };
        t = std::clamp(t, 0.f, 1.f); int i = 0; while (i < 2 && t > at[i + 1]) i++;
        float k = (t - at[i]) / (at[i + 1] - at[i]); ImU32 c = mix(cs[i], cs[i + 1], k);
        return ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF);
    }
void App::UiRing(ImDrawList* dl, ImVec2 c, float rIn, float rOut, float alpha) {
        const int N = 120; ImVec2 uv = dl->_Data->TexUvWhitePixel;
        dl->PrimReserve(N * 6, N * 2 + 2);
        ImDrawIdx base = (ImDrawIdx)dl->_VtxCurrentIdx;
        for (int i = 0; i <= N; i++) {
            float an = i * 6.2831853f / N, cs = std::cos(an), sn = std::sin(an);
            auto t = [&](float r) { return 0.5f + (cs + sn) * r / (2.f * 1.41421356f * rOut) * 0.95f; };
            dl->PrimWriteVtx(ImVec2(c.x + cs * rIn, c.y + sn * rIn), uv, col(UiBronzeAt(t(rIn)), alpha));
            dl->PrimWriteVtx(ImVec2(c.x + cs * rOut, c.y + sn * rOut), uv, col(UiBronzeAt(t(rOut)), alpha));
        }
        for (int i = 0; i < N; i++) { ImDrawIdx k = (ImDrawIdx)(base + i * 2); dl->PrimWriteIdx(k); dl->PrimWriteIdx((ImDrawIdx)(k + 1)); dl->PrimWriteIdx((ImDrawIdx)(k + 3)); dl->PrimWriteIdx(k); dl->PrimWriteIdx((ImDrawIdx)(k + 3)); dl->PrimWriteIdx((ImDrawIdx)(k + 2)); }
    }
// soft dark edge inside a circle (an inner shadow: blur px wide, from strength at the edge to nothing)
void App::UiInnerShadow(ImDrawList* dl, ImVec2 c, float r, float blur, float strength) {
        for (int i = 0; i < 12; i++) { float t = (i + 0.5f) / 12; dl->AddCircle(c, r - t * blur, IM_COL32(6, 6, 6, (int)(255 * strength * (1 - t) * (1 - t) * 0.35f)), 96, blur / 12 + 1); }
    }
