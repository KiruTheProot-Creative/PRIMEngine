// app_uikit.cpp : part of App (app.h) - the smooth pieces of the game's screens: the title's crest, glows, diamonds, gradients (the frames,
// buttons, bars and slots: app_iron.cpp). The pictures (crest.png, hero.png) are the game's own art: read from the project's ui folder.
#include "app.h"

#include "uikit.h"
using namespace uik;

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
        load("crest.png", uiCrest); load("hero.png", uiHero);
    }

void App::UiGlow(ImDrawList* dl, ImVec2 c, float r, uint32_t rgb, float alpha) {   // a soft round glow
        for (int i = 0; i < 10; i++) { float t = (float)i / 10; dl->AddCircleFilled(c, r * (1 - t * 0.7f), col(rgb, alpha * 0.1f), 40); }
    }
void App::UiDiamond(ImDrawList* dl, ImVec2 c, float r, ImU32 fill, ImU32 stroke, float th) {
        ImVec2 p[4] = { ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y) };
        if (fill >> 24) dl->AddConvexPolyFilled(p, 4, fill);
        if (stroke >> 24) dl->AddPolyline(p, 4, stroke, ImDrawFlags_Closed, th);
    }

// the Antlered Lantern (crest.png, tinted); without it, a lantern-ish diamond
void App::UiCrest(ImDrawList* dl, ImVec2 c, float h, ImU32 tint) {
        UiArtLoad();
        if (uiCrest.srv) { float w = h * uiCrest.w / std::max(1, uiCrest.h); dl->AddCallback(UiSmoothCb, nullptr); dl->AddImage((ImTextureID)(intptr_t)uiCrest.srv.Get(), ImVec2(c.x - w * 0.5f, c.y - h * 0.5f), ImVec2(c.x + w * 0.5f, c.y + h * 0.5f), ImVec2(0, 0), ImVec2(1, 1), tint); dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr); return; }
        UiDiamond(dl, c, h * 0.42f, 0, tint, std::max(1.f, h * 0.05f)); UiDiamond(dl, c, h * 0.16f, tint);
    }
