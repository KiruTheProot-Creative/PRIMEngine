// app_iron.cpp : part of App (app.h) - the stone and iron look of all the game's screens (Lorey, 2026-12-29; it replaced the bronze and
// silver frames): small pictures drawn big, every picture pixel a whole number of screen pixels (3 at 1080p), their edges repeated and
// never stretched (nineslice.h). The pictures are the game's own art: read from the project's ui/iron folder, never in the engine's
// repository. One that is missing is made plainly in code (ironkit.h).
#include "app.h"
#include "uikit.h"
#include "../game/ironkit.h"
#include "../game/nineslice.h"
using namespace uik;

void App::IronLoad() {   // the project's pictures (again when the project changes)
        if (ironFor == projectDir && !ironTex.empty()) return;
        ironFor = projectDir; flowShapes.clear(); ironTex.assign(ironDefs().size(), UiTex{}); int own = 0;
        for (size_t i = 0; i < ironDefs().size(); i++) {
            const IronDef& d = ironDefs()[i]; int w = 0, h = 0; std::vector<uint8_t> px; bool got = false;
            if (!projectDir.empty()) for (const char* dir : { "/ui/iron/", "/stone_iron_ui_kit/ui/iron/", "/ui/stone_iron_ui_kit/ui/iron/", "/ui/codex/" }) if (!got) got = readImage(projectDir + dir + d.name + ".png", w, h, px) && w > 0 && h > 0;
            if (got && w == d.w * 3 && h == d.h * 3) { for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) std::memcpy(&px[((size_t)y * d.w + x) * 4], &px[((size_t)(y * 3 + 1) * w + x * 3 + 1) * 4], 4); w = d.w; h = d.h; }   // (saved at screen size: back to its own dots)
            own += got; if (!got) { px = ironPlain(d); w = d.w; h = d.h; }
            D3D11_TEXTURE2D_DESC t{}; t.Width = (UINT)w; t.Height = (UINT)h; t.MipLevels = 1; t.ArraySize = 1; t.Format = DXGI_FORMAT_R8G8B8A8_UNORM; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA sd{ px.data(), (UINT)w * 4, 0 }; ComPtr<ID3D11Texture2D> tx;
            if (SUCCEEDED(dev->CreateTexture2D(&t, &sd, &tx)) && SUCCEEDED(dev->CreateShaderResourceView(tx.Get(), nullptr, &ironTex[i].srv))) { ironTex[i].w = w; ironTex[i].h = h; }
        }
        LogI("Stone and iron UI: " + std::to_string(own) + " of " + std::to_string(ironDefs().size()) + " pictures from the project's ui/iron folder, the others made plainly");
    }

// ---------------------------------------------------------------- pictures
void App::IronQuads(ImDrawList* dl, int k, const std::vector<SliceQuad>& q, ImU32 tint) {
        if (k < 0 || !ironTex[k].srv || q.empty()) return; const ImTextureID id = (ImTextureID)(intptr_t)ironTex[k].srv.Get();
        dl->AddCallback(PointSampling, nullptr); for (const SliceQuad& r : q) dl->AddImage(id, ImVec2(r.x0, r.y0), ImVec2(r.x1, r.y1), ImVec2(r.u0, r.v0), ImVec2(r.u1, r.v1), tint); dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    }
static void snapBox(ImVec2& a, ImVec2& b, float px) {   // on whole pixels, its size a whole number of big ones
    a.x = std::round(a.x); a.y = std::round(a.y); b.x = a.x + std::max(1.f, std::round((b.x - a.x) / px)) * px; b.y = a.y + std::max(1.f, std::round((b.y - a.y) / px)) * px;
}
void App::IronBox(ImDrawList* dl, const char* name, ImVec2 a, ImVec2 b, float s, ImU32 tint) {   // a nine-slice picture over the box
        IronLoad(); const int k = ironFind(name); if (k < 0) return; const IronDef& d = ironDefs()[k]; const float px = bigPixel(s); snapBox(a, b, px);
        IronQuads(dl, k, nineSlice(ironTex[k].w, ironTex[k].h, d.bx, d.by, a.x, a.y, b.x, b.y, px, d.middle), tint);
    }
void App::IronTile(ImDrawList* dl, const char* name, ImVec2 a, ImVec2 b, float s, ImU32 tint) {   // repeated over the box
        IronLoad(); const int k = ironFind(name); if (k >= 0) IronQuads(dl, k, nineSlice(ironTex[k].w, ironTex[k].h, 0, 0, a.x, a.y, b.x, b.y, bigPixel(s)), tint);
    }
void App::IronPic(ImDrawList* dl, const char* name, ImVec2 a, ImVec2 b, ImU32 tint, bool flipX, bool flipY) {   // the whole picture in the box
        IronLoad(); const float u0 = flipX ? 1.f : 0.f, v0 = flipY ? 1.f : 0.f; IronQuads(dl, ironFind(name), { { std::round(a.x), std::round(a.y), std::round(b.x), std::round(b.y), u0, v0, 1 - u0, 1 - v0 } }, tint);
    }
void App::IronMark(ImDrawList* dl, const char* name, ImVec2 c, float s, ImU32 tint, float k) {   // at its own size (k times), its middle at c
        IronLoad(); const int i = ironFind(name); if (i < 0) return; const float px = bigPixel(s) * k, w = ironTex[i].w * px, h = ironTex[i].h * px; const ImVec2 a(std::round(c.x - w * 0.5f), std::round(c.y - h * 0.5f));
        IronQuads(dl, i, { { a.x, a.y, a.x + w, a.y + h, 0, 0, 1, 1 } }, tint);
    }
void App::IronTurned(ImDrawList* dl, const char* name, ImVec2 c, float s, float turn, ImU32 tint) {   // the same, turned (radians, clockwise)
        IronLoad(); const int i = ironFind(name); if (i < 0 || !ironTex[i].srv) return; const float px = bigPixel(s), w = ironTex[i].w * px * 0.5f, h = ironTex[i].h * px * 0.5f, cs = std::cos(turn), sn = std::sin(turn);
        auto P = [&](float x, float y) { return ImVec2(c.x + x * cs - y * sn, c.y + x * sn + y * cs); };
        dl->AddCallback(PointSampling, nullptr); dl->AddImageQuad((ImTextureID)(intptr_t)ironTex[i].srv.Get(), P(-w, -h), P(w, -h), P(w, h), P(-w, h), ImVec2(0, 0), ImVec2(1, 0), ImVec2(1, 1), ImVec2(0, 1), tint); dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    }

// ---------------------------------------------------------------- text
static bool lowerAZ(char c) { return c >= 'a' && c <= 'z'; }
static const float kSmallCap = 0.80f;   // small capitals: this share of the size
float App::UiCapsWidth(float size, const char* t) {
        float w = 0; std::string run; bool low = false; auto flush = [&]() { if (!run.empty()) w += SpacedWidth(low ? size * kSmallCap : size, run.c_str(), 0); run.clear(); };
        for (const char* p = t; *p; p++) { const bool l = lowerAZ(*p); if (l != low) { flush(); low = l; } run += l ? (char)(*p - 32) : *p; } flush(); return w;
    }
float App::UiCaps(ImDrawList* dl, float size, ImVec2 at, ImU32 c, const char* t, float align) {   // small capitals, on one line of writing; returns how wide
        const float all = UiCapsWidth(size, t); float x = at.x - all * align; std::string run; bool low = false; ImFont* f = fontGame ? fontGame : ImGui::GetFont();
        const float drop = (f->GetFontBaked(size)->Ascent - f->GetFontBaked(size * kSmallCap)->Ascent) - size * (1 - kSmallCap) * 0.5f;   // (both sizes stand on the same line)
        auto flush = [&]() { if (run.empty()) return; const float z = low ? size * kSmallCap : size; SpacedText(dl, z, ImVec2(x, at.y + (low ? drop : 0)), c, run.c_str(), 0, 0); x += SpacedWidth(z, run.c_str(), 0); run.clear(); };
        for (const char* p = t; *p; p++) { const bool l = lowerAZ(*p); if (l != low) { flush(); low = l; } run += l ? (char)(*p - 32) : *p; } flush(); return all;
    }
void App::UiHudText(ImDrawList* dl, float size, ImVec2 at, uint32_t rgb, const char* t, float align, float s, bool caps, float alpha) {   // over the world: a hard black shadow, no box
        const float o = bigPixel(s) * 0.7f; for (int i = 0; i < 2; i++) { const ImVec2 p = i ? at : ImVec2(at.x + o, at.y + o); const ImU32 c = i ? col(rgb, alpha) : col(0x000000, alpha); if (caps) UiCaps(dl, size, p, c, t, align); else SpacedText(dl, size, p, c, t, 0, align); }
    }
std::vector<std::string> App::UiWrap(const std::string& text, float size, float width) {
        std::vector<std::string> out; std::istringstream ps(text); std::string para;
        while (std::getline(ps, para)) { std::istringstream ws(para); std::string w, line; while (ws >> w) { const std::string t = line.empty() ? w : line + " " + w; if (!line.empty() && SpacedWidth(size, t.c_str(), 0) > width) { out.push_back(line); line = w; } else line = t; } out.push_back(line); }
        return out;
    }

// ---------------------------------------------------------------- the pieces
void App::UiShadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float s, float alpha) {   // hard and offset: 2 big pixels to the sides, 3 to 4 down
        const float px = bigPixel(s); const ImU32 c = IM_COL32(0, 0, 0, (int)(115 * alpha)); dl->AddRectFilled(ImVec2(a.x - 2 * px, a.y + 3 * px), ImVec2(b.x - 2 * px, b.y + 3 * px), c); dl->AddRectFilled(ImVec2(a.x + 2 * px, a.y + 4 * px), ImVec2(b.x + 2 * px, b.y + 4 * px), c);
    }
// a big panel: dark stone in a riveted iron frame that reaches 2 big pixels out of its box; the chosen one has a pale line around it
void App::UiPanel(ImDrawList* dl, ImVec2 a, ImVec2 b, float s, bool selected, float alpha) {
        const float px = bigPixel(s); snapBox(a, b, px); const ImU32 tint = IM_COL32(255, 255, 255, (int)(255 * std::clamp(alpha, 0.f, 1.f))), o = col(0xF4EFE2, alpha);
        UiShadow(dl, a, b, s, alpha); IronTile(dl, "stone", a, b, s, tint); IronBox(dl, "frame", ImVec2(a.x - 2 * px, a.y - 2 * px), ImVec2(b.x + 2 * px, b.y + 2 * px), s, tint);
        if (selected) UiSquare(dl, ImVec2(a.x - 5 * px, a.y - 5 * px), ImVec2(b.x + 5 * px, b.y + 5 * px), px, o);
    }
void App::UiSquare(ImDrawList* dl, ImVec2 a, ImVec2 b, float th, ImU32 c) {   // a hard line of th pixels, inside the box
        dl->AddRectFilled(a, ImVec2(b.x, a.y + th), c); dl->AddRectFilled(ImVec2(a.x, b.y - th), b, c); dl->AddRectFilled(ImVec2(a.x, a.y + th), ImVec2(a.x + th, b.y - th), c); dl->AddRectFilled(ImVec2(b.x - th, a.y + th), ImVec2(b.x, b.y - th), c);
    }
float App::UiTitle(ImDrawList* dl, ImVec2 a, const char* text, float s, float alpha) {   // a panel's name on an iron plate over its top edge (a: the plate's top left); returns how wide
        const float px = bigPixel(s), w = std::max(120 * s, UiCapsWidth(28 * s, text) + 78 * s), h = 51 * s; IronBox(dl, "plate", a, ImVec2(a.x + w, a.y + h), s, col(0xFFFFFF, alpha));
        UiCaps(dl, 28 * s, ImVec2(std::round(a.x) + std::round(w / px) * px * 0.5f, a.y + 24 * s), col(pal::textBright, alpha), text, 0.5f); return w;
    }
void App::UiPlateBig(ImDrawList* dl, ImVec2 a, ImVec2 b, const char* text, float size, float s, float alpha) {   // a big plate: a screen's title, a name tag
        IronBox(dl, "plate_big", a, b, s, col(0xFFFFFF, alpha)); UiCaps(dl, size, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - 3 * s), col(pal::textBright, alpha), text, 0.5f);
    }
void App::UiButton(ImDrawList* dl, ImVec2 a, ImVec2 b, bool on, const char* label, float size, float s, float alpha, uint32_t rgb) {   // iron, lit when chosen; its label in the middle
        IronBox(dl, on ? "button_on" : "button", a, b, s, col(0xFFFFFF, alpha)); if (label && *label) UiCaps(dl, size, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - 2.5f * s), rgb ? col(rgb, alpha) : col(on ? pal::textBright : pal::text, alpha), label, 0.5f);
    }
void App::UiRule(ImDrawList* dl, ImVec2 a, float w, float s, float alpha) {   // a groove in the stone: a dark line, a light one under it
        const float px = bigPixel(s), y = std::round(a.y), x = std::round(a.x); dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + px), col(0x0C0C0E, alpha)); dl->AddRectFilled(ImVec2(x, y + px), ImVec2(x + w, y + 2 * px), col(0x4D5057, alpha));
    }
static std::string keyWord(const char* key) {   // ENTER -> Enter; LB, F5, LMB stay
    std::string k = key; for (size_t i = 0; i < k.size();) { size_t j = i; while (j < k.size() && k[j] >= 'A' && k[j] <= 'Z') j++; const std::string w = k.substr(i, j - i); if (j - i >= 4 || w == "ESC" || w == "TAB") for (size_t q = i + 1; q < j; q++) k[q] = (char)(k[q] + 32); i = std::max(j, i + 1); } return k;
}
float App::UiKeyWidth(const char* key, float s) { const float px = bigPixel(s); return std::max(42 * s, std::ceil((SpacedWidth(20 * s, keyWord(key).c_str(), 0) + 24 * s) / px) * px); }
float App::UiKeyCap(ImDrawList* dl, ImVec2 at, const char* key, float s, float alpha) {   // left edge at x, its middle at y; returns its width
        const float w = UiKeyWidth(key, s), h = 39 * s; const ImVec2 a(at.x, at.y - h * 0.5f); IronBox(dl, "key", a, ImVec2(a.x + w, a.y + h), s, col(0xFFFFFF, alpha));
        SpacedText(dl, 20 * s, ImVec2(std::round(at.x + w * 0.5f), at.y - 3 * s), col(0xECE6D8, alpha), keyWord(key).c_str(), 0, 0.5f); return w;
    }
float App::UiKeyHints(ImDrawList* dl, ImVec2 at, const std::vector<std::pair<std::string, std::string>>& keys, float s, float align, float alpha) {   // key, what it does, key, what it does ...
        float w = -36 * s; for (const auto& k : keys) w += UiKeyWidth(k.first.c_str(), s) + 12 * s + SpacedWidth(21 * s, k.second.c_str(), 0) + 36 * s;
        float x = at.x - w * align; for (const auto& k : keys) { x += UiKeyCap(dl, ImVec2(x, at.y), k.first.c_str(), s, alpha) + 12 * s; SpacedText(dl, 21 * s, ImVec2(x, at.y - 1 * s), col(pal::text, alpha), k.second.c_str(), 0, 0); x += SpacedWidth(21 * s, k.second.c_str(), 0) + 36 * s; }
        return w;
    }
// a bar in its iron housing: the fill's picture repeats sideways and is cut at the value; what was just lost stays a moment, pale
void App::UiBar(ImDrawList* dl, ImVec2 a, ImVec2 b, const char* fill, float frac, float lagFrac, float s, float alpha) {
        const float px = bigPixel(s); snapBox(a, b, px); const bool big = b.y - a.y >= 9.5f * px; const float iy = (big ? 2 : 1) * px, x0 = a.x + 3 * px, x1 = b.x - 3 * px, y0 = a.y + iy, y1 = b.y - iy; frac = std::clamp(frac, 0.f, 1.f); lagFrac = std::clamp(lagFrac, 0.f, 1.f);
        dl->AddRectFilled(a, b, IM_COL32(8, 8, 9, (int)(217 * alpha))); auto cut = [&](float f) { return x0 + std::ceil((x1 - x0) * f / px - 1e-3f) * px; };
        if (lagFrac > frac + 1e-3f) dl->AddRectFilled(ImVec2(cut(frac), y0), ImVec2(std::min(x1, cut(lagFrac)), y1), col(0xDCD6C8, 0.85f * alpha));
        if (frac > 0) { IronLoad(); const int k = ironFind(fill); if (k >= 0) { std::vector<SliceQuad> q = nineSlice(ironTex[k].w, ironTex[k].h, 0, 0, x0, y0, std::min(x1, cut(frac)), y0 + ironTex[k].h * px, px); for (SliceQuad& r : q) r.y1 = y1; IronQuads(dl, k, q, col(0xFFFFFF, alpha)); } }   // (its height fitted to the housing)
        IronBox(dl, big ? "bar" : "bar_small", a, b, s, col(0xFFFFFF, alpha));
    }
// a slider's rail with its iron grip; the value 0 to 1
void App::UiSlider(ImDrawList* dl, ImVec2 a, ImVec2 b, float v, float s, bool on, float alpha) {
        UiBar(dl, a, b, "fill_stamina", v, 0, s, alpha); const float x = a.x + 9 * s + (b.x - a.x - 18 * s) * std::clamp(v, 0.f, 1.f), cy = (a.y + b.y) * 0.5f; const float g = (b.y - a.y) * 0.9f; IronBox(dl, on ? "slot_on" : "key", ImVec2(x - 15 * s, cy - g), ImVec2(x + 15 * s, cy + g), s, col(0xFFFFFF, alpha));
    }
void App::UiWall(ImDrawList* dl, float x, float y, float w, float h, bool dark, float alpha) {   // the wall behind the menus, over the whole view (a wide one: more of it to the sides)
        IronLoad(); const int k = ironFind(dark ? "wall_dark" : "wall"); const float pw = h * 640 / 360, x0 = x + (w - pw) * 0.5f; std::vector<SliceQuad> q; dl->PushClipRect(ImVec2(x, y), ImVec2(x + w, y + h), true);
        for (int i = -2; i <= 2; i++) if (x0 + (i + 1) * pw > x && x0 + i * pw < x + w) q.push_back({ std::round(x0 + i * pw), y, std::round(x0 + (i + 1) * pw), y + h, 0, 0, 1, 1 }); IronQuads(dl, k, q, col(0xFFFFFF, alpha)); dl->PopClipRect();
    }
void App::UiLantern(ImDrawList* dl, ImVec2 c, const char* which, float s, float alpha) { IronMark(dl, which, c, s, col(0xFFFFFF, alpha)); }   // the crest: crest, crest_mid, crest_small
