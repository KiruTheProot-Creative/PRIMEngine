// titlescreen.cpp : see titlescreen.h
#include "titlescreen.h"
#include "../core/png.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "../../third_party/imgui/imstb_truetype.h"

namespace mc {

// ---------------------------------------------------------------- letters
TitleFont::~TitleFont() { delete (stbtt_fontinfo*)info; }
bool TitleFont::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary); if (!f) return false;
    return loadBytes(std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()));
}
bool TitleFont::loadBytes(std::vector<uint8_t> bytes) {
    delete (stbtt_fontinfo*)info; info = nullptr; data = std::move(bytes);
    if (data.size() < 12) return false;
    auto* fi = new stbtt_fontinfo();
    int off = stbtt_GetFontOffsetForIndex(data.data(), 0);
    if (off < 0 || !stbtt_InitFont(fi, data.data(), off)) { delete fi; return false; }
    info = fi; return true;
}
float TitleFont::capHeight(float px) const {
    if (!info) return px * 0.7f; auto* fi = (stbtt_fontinfo*)info;
    int x0, y0, x1, y1; float sc = stbtt_ScaleForMappingEmToPixels(fi, px);
    if (stbtt_GetCodepointBox(fi, 'H', &x0, &y0, &x1, &y1)) return (y1 - y0) * sc;
    return px * 0.7f;
}
static std::vector<int> utf8(const std::string& s) {   // code points
    std::vector<int> out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i]; int cp = c, n = 0;
        if (c >= 0xF0) { cp = c & 7; n = 3; } else if (c >= 0xE0) { cp = c & 15; n = 2; } else if (c >= 0xC0) { cp = c & 31; n = 1; }
        i++; for (int k = 0; k < n && i < s.size(); k++, i++) cp = (cp << 6) | ((unsigned char)s[i] & 63);
        out.push_back(cp == '\'' ? 0x2019 : cp);   // (a typed apostrophe: the font's curly one)
    }
    return out;
}
Rgba TitleFont::text(const std::string& s, float px, float track, int pad) const {
    Rgba img; if (!info || s.empty()) { img.make(1, 1); return img; }
    auto* fi = (stbtt_fontinfo*)info; float sc = stbtt_ScaleForMappingEmToPixels(fi, px);
    std::vector<int> cps = utf8(s);
    for (int& c : cps) if (!stbtt_FindGlyphIndex(fi, c)) c = c == 0x2019 ? '\'' : c;
    int asc, desc, gap; stbtt_GetFontVMetrics(fi, &asc, &desc, &gap);
    // where each letter goes (subpixel), then the picture's size
    std::vector<float> xs(cps.size()); float pen = 0;
    for (size_t i = 0; i < cps.size(); i++) {
        xs[i] = pen; int adv, lsb; stbtt_GetCodepointHMetrics(fi, cps[i], &adv, &lsb);
        pen += adv * sc + (i + 1 < cps.size() ? stbtt_GetCodepointKernAdvance(fi, cps[i], cps[i + 1]) * sc + track * px : 0);
    }
    int lo = 1 << 30, hi = -(1 << 30);
    for (size_t i = 0; i < cps.size(); i++) { int x0, y0, x1, y1; stbtt_GetCodepointBitmapBoxSubpixel(fi, cps[i], sc, sc, xs[i] - std::floor(xs[i]), 0, &x0, &y0, &x1, &y1); lo = std::min(lo, (int)std::floor(xs[i]) + x0); hi = std::max(hi, (int)std::floor(xs[i]) + x1); }
    if (hi <= lo) { lo = 0; hi = 1; }
    int base = (int)std::ceil(asc * sc), H = base + (int)std::ceil(-desc * sc) + 2 * pad, W = hi - lo + 2 * pad;
    img.make(W, H, 0x00FFFFFF);
    std::vector<uint8_t> g;
    for (size_t i = 0; i < cps.size(); i++) {
        float fx = xs[i] - std::floor(xs[i]); int x0, y0, x1, y1; stbtt_GetCodepointBitmapBoxSubpixel(fi, cps[i], sc, sc, fx, 0, &x0, &y0, &x1, &y1);
        int gw = x1 - x0, gh = y1 - y0; if (gw <= 0 || gh <= 0) continue;
        g.assign((size_t)gw * gh, 0); stbtt_MakeCodepointBitmapSubpixel(fi, g.data(), gw, gh, gw, sc, sc, fx, 0, cps[i]);
        int ox = (int)std::floor(xs[i]) + x0 - lo + pad, oy = base + y0 + pad;
        for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) {
            int X = ox + x, Y = oy + y; if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
            uint8_t& a = img.at(X, Y)[3]; a = (uint8_t)std::min(255, a + g[(size_t)y * gw + x]);
        }
    }
    return img;
}

// ---------------------------------------------------------------- noise and soft shapes
static uint32_t hash3(int x, int y, uint32_t s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static float rnd(int x, int y, uint32_t s) { return (hash3(x, y, s) & 0xFFFFFF) / 16777215.f; }
static float smooth01(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
static float vnoise(float x, float y, int period, uint32_t seed) {   // value noise that repeats every `period` cells (tileable)
    int xi = (int)std::floor(x), yi = (int)std::floor(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    auto v = [&](int a, int b) { return rnd(((a % period) + period) % period, ((b % period) + period) % period, seed); };
    return (v(xi, yi) * (1 - fx) + v(xi + 1, yi) * fx) * (1 - fy) + (v(xi, yi + 1) * (1 - fx) + v(xi + 1, yi + 1) * fx) * fy;
}
static float fbm(float x, float y, int period, uint32_t seed, int oct = 5) {
    float s = 0, a = 0.5f, n = 0; for (int o = 0; o < oct; o++) { s += a * vnoise(x, y, period, seed + o * 17); n += a; x *= 2; y *= 2; period *= 2; a *= 0.5f; } return s / n;
}
static void blurAlpha(Rgba& img, int r) {   // three box passes: about a gaussian
    if (r < 1) return; std::vector<float> a(img.px.size() / 4), b(a.size());
    for (size_t i = 0; i < a.size(); i++) a[i] = img.px[i * 4 + 3];
    for (int pass = 0; pass < 3; pass++) {
        for (int y = 0; y < img.h; y++) { float acc = 0; for (int x = -r; x <= r; x++) acc += a[(size_t)y * img.w + std::clamp(x, 0, img.w - 1)];
            for (int x = 0; x < img.w; x++) { b[(size_t)y * img.w + x] = acc / (2 * r + 1); acc += a[(size_t)y * img.w + std::min(img.w - 1, x + r + 1)] - a[(size_t)y * img.w + std::max(0, x - r)]; } }
        for (int x = 0; x < img.w; x++) { float acc = 0; for (int y = -r; y <= r; y++) acc += b[(size_t)std::clamp(y, 0, img.h - 1) * img.w + x];
            for (int y = 0; y < img.h; y++) { a[(size_t)y * img.w + x] = acc / (2 * r + 1); acc += b[(size_t)std::min(img.h - 1, y + r + 1) * img.w + x] - b[(size_t)std::max(0, y - r) * img.w + x]; } }
    }
    for (size_t i = 0; i < a.size(); i++) img.px[i * 4 + 3] = (uint8_t)std::clamp(a[i], 0.f, 255.f);
}
static Rgba withPad(const Rgba& src, int pad) { Rgba o; o.make(src.w + 2 * pad, src.h + 2 * pad, 0x00FFFFFF); for (int y = 0; y < src.h; y++) for (int x = 0; x < src.w; x++) std::memcpy(o.at(x + pad, y + pad), src.at(x, y), 4); return o; }

bool makeTitleArt(const TitleFont& font, const TitleTexts& tx, int W, int H, TitleArt& art) {
    if (!font.info || W < 16 || H < 16) return false;
    art = TitleArt{}; art.screenW = W; art.screenH = H; art.scale = H / 1080.f; const float s = art.scale;
    art.pics.resize(TitleArt::COUNT_FIXED);
    auto& P = art.pics;
    {   // the noise the fog is made of: three tileable cloud fields (r, g, b), smooth - the fog pass samples it, moving
        Rgba& n = P[TitleArt::Noise]; const int N = 256; n.make(N, N, 0xFF000000);
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
            uint8_t* o = n.at(x, y);
            o[0] = (uint8_t)std::clamp(fbm(x * 4.f / N, y * 4.f / N, 4, 11, 6) * 255.f, 0.f, 255.f);
            o[1] = (uint8_t)std::clamp(fbm(x * 4.f / N, y * 4.f / N, 4, 47, 6) * 255.f, 0.f, 255.f);
            o[2] = (uint8_t)std::clamp(fbm(x * 8.f / N, y * 8.f / N, 8, 83, 5) * 255.f, 0.f, 255.f);
        }
    }
    {   // the dark edges (black, more toward the corners)
        Rgba& v = P[TitleArt::Vignette]; int vw = 512, vh = 288; v.make(vw, vh, 0);
        for (int y = 0; y < vh; y++) for (int x = 0; x < vw; x++) {
            float dx = (x + 0.5f) / vw * 2 - 1, dy = (y + 0.5f) / vh * 2 - 1, d = std::sqrt(dx * dx * 0.85f + dy * dy * 1.15f);
            v.at(x, y)[3] = (uint8_t)(smooth01((d - 0.35f) / 0.95f) * 235);
        }
    }
    {   // film grain: grey noise (drawn faintly, at a new place each frame)
        Rgba& g = P[TitleArt::Grain]; int n = 256; g.make(n, n, 0xFF000000);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { uint8_t c = (uint8_t)(rnd(x, y, 77) * 255); uint8_t* p = g.at(x, y); p[0] = p[1] = p[2] = c; p[3] = 255; }
    }
    {   // a small diamond, and a dot (lines are stretched dots)
        Rgba& d = P[TitleArt::Diamond]; int n = 32; d.make(n, n, 0x00FFFFFF);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { float u = std::fabs((x + 0.5f) / n * 2 - 1), v = std::fabs((y + 0.5f) / n * 2 - 1); d.at(x, y)[3] = (uint8_t)(std::clamp((1 - (u + v)) * n * 0.5f, 0.f, 1.f) * 255); }
        P[TitleArt::Dot].make(4, 4, 0xFFFFFFFF);
    }
    // the words: sized and letter-spaced to the concept's widths (in 1080-line pixels)
    auto fit = [&](const std::string& str, float cap, float width, int pad, float maxTrack = 0.3f) {   // (never spaced wider than maxTrack: a narrow font stays a little narrower)
        float px = cap * s / std::max(0.1f, font.capHeight(1.f));
        int n = (int)utf8(str).size(); Rgba plain = font.text(str, px, 0, 0);
        float track = n > 1 ? std::clamp((width * s - plain.w) / ((n - 1) * px), 0.f, maxTrack) : 0;
        return font.text(str, px, track, pad);
    };
    auto glowOf = [&](const Rgba& word, int r) { Rgba g = withPad(word, 0); blurAlpha(g, r); return g; };
    int gpad = (int)std::ceil(18 * s);
    P[TitleArt::Splash1] = fit(tx.splash1, 30, 470, 4, 0.5f); P[TitleArt::Splash2] = fit(tx.splash2, 25, 800, 4, 0.4f);
    P[TitleArt::Franchise] = fit(tx.franchise, 33, 755, gpad, 0.42f); P[TitleArt::FranchiseGlow] = glowOf(P[TitleArt::Franchise], (int)std::ceil(7 * s));
    P[TitleArt::Title] = fit(tx.title, 90, 1100, gpad, 0.2f); P[TitleArt::TitleGlow] = glowOf(P[TitleArt::Title], (int)std::ceil(10 * s));
    art.left = tx.left;
    if (tx.left) {   // over a world: Lorey's sizes (the em), each word silver on its left turning gold; the glow pictures are its soft shadow
        auto word = [&](const std::string& t, float px, float gap) {
            Rgba w = font.text(t, px * s, gap / px, gpad); const float in = (float)std::max(1, w.w - 2 * gpad);
            const int e = std::max(1, (int)std::lround(px * s / 64)); auto al = [&](int x, int y) { return x < 0 || y < 0 || x >= w.w || y >= w.h ? 0.f : w.at(x, y)[3] / 255.f; };
            for (int y = 0; y < w.h; y++) for (int x = 0; x < w.w; x++) {   // (worn metal: spotted, its edges catching light from the upper left)
                const float k = std::clamp((x - gpad) / in, 0.f, 1.f), lit = std::clamp(0.80f + 0.16f * fbm(x / (9 * s), y / (9 * s), 256, 21, 4) + 0.17f * (al(x + e, y + e) - al(x - e, y - e)), 0.55f, 1.f); uint8_t* o = w.at(x, y);
                o[0] = (uint8_t)((214 + 41 * k) * lit); o[1] = (uint8_t)((216 - 2 * k) * lit); o[2] = (uint8_t)((220 - 70 * k) * lit);
            }
            return w;
        };
        P[TitleArt::Franchise] = word(tx.franchise, 44, 11); P[TitleArt::FranchiseGlow] = glowOf(P[TitleArt::Franchise], (int)std::ceil(5 * s));
        P[TitleArt::Title] = word(tx.title, 128, 6); P[TitleArt::TitleGlow] = glowOf(P[TitleArt::Title], (int)std::ceil(9 * s));
    }
    art.buttons = (int)tx.buttons.size();
    for (const std::string& b : tx.buttons) {   // (each about as wide, for its letters, as NEW GAME in the concept)
        float w = 237.f * (float)utf8(b).size() / 8.f; Rgba word = fit(b, 23, w, gpad / 2, 0.36f);
        P.push_back(word); P.push_back(glowOf(word, (int)std::ceil(5 * s)));
    }
    return true;
}

// ---------------------------------------------------------------- the timeline
void TitleState::update(float dt) {
    dt = std::max(0.f, dt); musicRestart = false;
    t += dt; musicT += dt;
    if (musicT >= times.musicLength) { musicT = times.loopTo + (musicT - times.musicLength); musicRestart = true; }   // (straight back into the theme)
    for (int i = 0; i < 8; i++) hover[i] += ((i == selected ? 1.f : 0.f) - hover[i]) * std::min(1.f, dt * 12);
    if (leaving) leaveT += dt;
}
void TitleState::skip() { if (t < times.done) { t = times.done; musicT = times.done; musicRestart = true; } }
float TitleState::burn() const { return leaving && chosen == 0 ? smooth01(leaveT / times.burnOut) : 0; }
bool TitleState::finished() const { return leaving && chosen == 0 && leaveT >= times.burnOut + times.black; }

static uint32_t rgba(int r, int g, int b, float a) { return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)std::clamp((int)std::lround(a * 255), 0, 255) << 24); }

std::vector<TitleQuad> titleFrame(const TitleArt& art, const TitleState& st) {
    std::vector<TitleQuad> q; if (art.pics.size() < TitleArt::COUNT_FIXED) return q;
    const float W = (float)art.screenW, H = (float)art.screenH, s = art.scale, cx = W * 0.5f, t = st.t; const TitleTimes& T = st.times;
    auto X = [&](float dx) { return cx + (dx - 960) * s; };   // (the concept's 1920 x 1080 layout, kept in the middle)
    auto Y = [&](float dy) { return dy * s; };
    auto rect = [&](int pic, float x0, float y0, float x1, float y1, uint32_t col, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1, bool add = false) {
        TitleQuad k; k.pic = pic; k.x[0] = x0; k.y[0] = y0; k.x[1] = x1; k.y[1] = y0; k.x[2] = x1; k.y[2] = y1; k.x[3] = x0; k.y[3] = y1;
        k.u[0] = u0; k.v[0] = v0; k.u[1] = u1; k.v[1] = v0; k.u[2] = u1; k.v[2] = v1; k.u[3] = u0; k.v[3] = v1; k.col = col; k.add = add; q.push_back(k);
    };
    auto quad4 = [&](int pic, float ax, float ay, float bx, float by, float c2x, float c2y, float dx, float dy, uint32_t col, bool add) {   // corners: top left, top right, bottom right, bottom left
        TitleQuad k; k.pic = pic; float xs[4] = { ax, bx, c2x, dx }, ys[4] = { ay, by, c2y, dy }, us[4] = { 0, 1, 1, 0 }, vs[4] = { 0, 0, 1, 1 };
        for (int i = 0; i < 4; i++) { k.x[i] = xs[i]; k.y[i] = ys[i]; k.u[i] = us[i]; k.v[i] = vs[i]; } k.col = col; k.add = add; q.push_back(k);
    };
    auto centred = [&](int pic, float dx, float dy, uint32_t col, bool add = false) {   // a word with its middle at (dx, dy)
        if (pic < 0 || pic >= (int)art.pics.size()) return; const Rgba& p = art.pics[pic]; float w = (float)p.w, h = (float)p.h, x = X(dx), y = Y(dy);
        rect(pic, std::round(x - w / 2), std::round(y - h / 2), std::round(x - w / 2) + w, std::round(y - h / 2) + h, col, 0, 0, 1, 1, add);
    };
    auto fadeIO = [&](float in, float out) { return smooth01((t - in) / T.fade) * (1 - smooth01((t - out) / T.fade)); };

    if (art.left) {   // over a world: black until the night fades in, the splash, the words on the left (the app draws the menu)
        if (st.night > 0.002f) rect(TitleArt::Dot, 0, 0, W, H, rgba(0, 0, 0, st.night));
        const float s1 = fadeIO(T.splash1In, T.splash1Out), s2 = fadeIO(T.splash2In, T.splash2Out);
        if (s1 > 0) centred(TitleArt::Splash1, 960, 540, rgba(222, 222, 226, s1));
        if (s2 > 0) centred(TitleArt::Splash2, 960, 540, rgba(205, 205, 210, s2));
        const float pad = std::ceil(18 * s); auto placed = [&](int pic, float dx, float dy, uint32_t col) { const Rgba& p = art.pics[pic]; const float x = std::round(dx * s - pad), y = std::round(dy * s - pad); rect(pic, x, y, x + p.w, y + p.h, col); };
        const float a = smooth01((t - T.franchiseIn) / T.franchiseLen), b = (t - T.titleIn) / T.titleLen;
        if (a > 0) { placed(TitleArt::FranchiseGlow, 154, 160, rgba(0, 0, 0, 0.8f * a)); placed(TitleArt::Franchise, 154, 157, rgba(255, 255, 255, a)); }
        if (b > 0) { placed(TitleArt::TitleGlow, 152, 238, rgba(0, 0, 0, 0.8f * smooth01(b))); placed(TitleArt::Title, 152, 233, 0xFFFFFFFF); }
        return q;
    }
    // the fog comes up before the music comes in; then the light breaks through
    float fog = smooth01((t - T.fogFrom) / 2.4f);
    float light = 0.32f * smooth01((t - T.fogFrom - 0.6f) / (T.breakThrough - T.fogFrom));
    if (t >= T.breakThrough) { float k = (t - T.breakThrough) / 0.9f; light = 0.32f + 0.68f * smooth01(k) + 0.18f * std::exp(-3 * std::max(0.f, k - 0.6f)) * smooth01(k); }
    {   // the moving fog and its light: one pass over the whole screen
        TitleQuad f; f.pic = TitleArt::FogPass; float xs[4] = { 0, W, W, 0 }, ys[4] = { 0, 0, H, H };
        for (int i = 0; i < 4; i++) { f.x[i] = xs[i]; f.y[i] = ys[i]; f.u[i] = xs[i] / W; f.v[i] = ys[i] / H; }
        f.col = 0xFFFFFFFF; f.time = t; f.fog = fog; f.light = light; q.push_back(f);
    }
    rect(TitleArt::Vignette, 0, 0, W, H, rgba(0, 0, 0, 1));
    {   // grain, at a new place each frame
        float o = (float)((int)(t * 24) % 97) * 0.137f;
        rect(TitleArt::Grain, 0, 0, W, H, rgba(255, 255, 255, 0.045f), o, o * 1.7f, o + W / 256.f, o * 1.7f + H / 256.f);
    }
    // the splash
    float a1 = fadeIO(T.splash1In, T.splash1Out), a2 = fadeIO(T.splash2In, T.splash2Out);
    if (a1 > 0) centred(TitleArt::Splash1, 960, 540, rgba(222, 222, 226, a1));
    if (a2 > 0) centred(TitleArt::Splash2, 960, 540, rgba(205, 205, 210, a2));
    // the franchise blooms in with the music; its thin lines draw out from it
    float fr = smooth01((t - T.franchiseIn) / T.franchiseLen);
    if (fr > 0) {
        float bloom = fr * (0.35f + 1.1f * std::exp(-2.2f * std::max(0.f, t - T.franchiseIn - 0.5f)));
        centred(TitleArt::FranchiseGlow, 960, 300, rgba(255, 255, 255, std::min(1.f, 0.5f * bloom)), true);
        centred(TitleArt::Franchise, 960, 300, rgba(205, 205, 210, 0.88f * fr));
        const Rgba& f = art.pics[TitleArt::Franchise]; float half = (f.w * 0.5f) / s - 18 + 26, len = 92 * smooth01((t - T.franchiseIn - 0.3f) / 1.2f);
        if (len > 0) { uint32_t lc = rgba(120, 120, 126, 0.7f * fr); rect(TitleArt::Dot, X(960 - half - len), Y(300) - 0.5f * s, X(960 - half), Y(300) + 0.5f * s + 0.5f, lc); rect(TitleArt::Dot, X(960 + half), Y(300) - 0.5f * s, X(960 + half + len), Y(300) + 0.5f * s + 0.5f, lc); }
    }
    // the title burns in (its letters where they have caught: the app swaps in burnIn's picture while it burns), then glows
    float ti = (t - T.titleIn) / T.titleLen;
    if (ti > 0) {
        float glow = smooth01((ti - 0.6f) / 0.6f) * (0.22f + 0.5f * std::exp(-2.5f * std::max(0.f, t - T.titleIn - T.titleLen)));
        if (glow > 0) centred(TitleArt::TitleGlow, 960, 392, rgba(255, 255, 255, glow), true);
        centred(TitleArt::Title, 960, 392, rgba(242, 242, 245, 1));
    }
    // the rule under it with its diamond, and the menu
    float mn = smooth01((t - T.menuIn) / T.menuLen);
    if (mn > 0) {
        // (the rule is as wide as the title)
        float half = (art.pics[TitleArt::Title].w * 0.5f / s - 8) * smooth01((t - T.menuIn) / (T.menuLen * 1.4f)); uint32_t lc = rgba(110, 110, 116, 0.75f * mn);
        rect(TitleArt::Dot, X(960 - 20 - half), Y(478) - 0.5f * s, X(960 - 20), Y(478) + 0.5f * s + 0.5f, lc);
        rect(TitleArt::Dot, X(960 + 20), Y(478) - 0.5f * s, X(960 + 20 + half), Y(478) + 0.5f * s + 0.5f, lc);
        float dsz = 6 * s; rect(TitleArt::Diamond, X(960) - dsz, Y(478) - dsz, X(960) + dsz, Y(478) + dsz, rgba(200, 200, 204, 0.9f * mn));
        for (int i = 0; i < art.buttons; i++) {
            int pic = TitleArt::ButtonFirst + 2 * i; float h = i < 8 ? st.hover[i] : 0, y = 680 + 60.f * i;
            int c = (int)(102 + (238 - 102) * h);
            if (h > 0.01f) centred(pic + 1, 960, y, rgba(255, 255, 255, 0.28f * h * mn), true);
            centred(pic, 960, y, rgba(c, c, c + 3, mn));
            if (h > 0.01f) {   // its diamonds
                float hw = art.pics[pic].w * 0.5f / s - 9 + 22, ds = 5 * s;
                rect(TitleArt::Diamond, X(960 - hw) - ds, Y(y) - ds, X(960 - hw) + ds, Y(y) + ds, rgba(232, 232, 236, h * mn));
                rect(TitleArt::Diamond, X(960 + hw) - ds, Y(y) - ds, X(960 + hw) + ds, Y(y) + ds, rgba(232, 232, 236, h * mn));
            }
        }
    }
    return q;
}


float pauseButtonY(const TitleArt& art, int i) { return (600 + 60.f * i) * art.scale; }
std::vector<TitleQuad> pauseFrame(const TitleArt& art, const float hover[8], float fade) {
    std::vector<TitleQuad> q; if (art.pics.size() < TitleArt::COUNT_FIXED) return q;
    const float W = (float)art.screenW, H = (float)art.screenH, s = art.scale, cx = W * 0.5f; fade = std::clamp(fade, 0.f, 1.f);
    auto rect = [&](int pic, float x0, float y0, float x1, float y1, uint32_t col, bool add = false) {
        TitleQuad k; k.pic = pic; k.x[0] = x0; k.y[0] = y0; k.x[1] = x1; k.y[1] = y0; k.x[2] = x1; k.y[2] = y1; k.x[3] = x0; k.y[3] = y1;
        k.u[0] = 0; k.v[0] = 0; k.u[1] = 1; k.v[1] = 0; k.u[2] = 1; k.v[2] = 1; k.u[3] = 0; k.v[3] = 1; k.col = col; k.add = add; q.push_back(k);
    };
    auto centred = [&](int pic, float y, uint32_t col, bool add = false) {
        const Rgba& p = art.pics[pic]; float x0 = std::round(cx - p.w * 0.5f), y0 = std::round(y - p.h * 0.5f); rect(pic, x0, y0, x0 + p.w, y0 + p.h, col, add);
    };
    rect(TitleArt::Dot, 0, 0, W, H, rgba(4, 4, 6, 0.66f * fade));   // (the game, dimmed)
    rect(TitleArt::Vignette, 0, 0, W, H, rgba(0, 0, 0, 0.8f * fade));
    centred(TitleArt::TitleGlow, 400 * s, rgba(255, 255, 255, 0.22f * fade), true);
    centred(TitleArt::Title, 400 * s, rgba(240, 240, 244, fade));
    float half = (art.pics[TitleArt::Title].w * 0.5f - 8 * s) * (0.6f + 0.4f * fade); uint32_t lc = rgba(110, 110, 116, 0.75f * fade);
    rect(TitleArt::Dot, cx - 20 * s - half, 486 * s - 0.5f * s, cx - 20 * s, 486 * s + 0.5f * s + 0.5f, lc);
    rect(TitleArt::Dot, cx + 20 * s, 486 * s - 0.5f * s, cx + 20 * s + half, 486 * s + 0.5f * s + 0.5f, lc);
    rect(TitleArt::Diamond, cx - 6 * s, 486 * s - 6 * s, cx + 6 * s, 486 * s + 6 * s, rgba(200, 200, 204, 0.9f * fade));
    for (int i = 0; i < art.buttons; i++) {
        int pic = TitleArt::ButtonFirst + 2 * i; float h = i < 8 ? hover[i] : 0, y = pauseButtonY(art, i); int c = (int)(102 + (238 - 102) * h);
        if (h > 0.01f) centred(pic + 1, y, rgba(255, 255, 255, 0.28f * h * fade), true);
        centred(pic, y, rgba(c, c, c + 3, fade));
        if (h > 0.01f) {
            float hw = art.pics[pic].w * 0.5f - 9 * s + 22 * s, ds = 5 * s;
            rect(TitleArt::Diamond, cx - hw - ds, y - ds, cx - hw + ds, y + ds, rgba(232, 232, 236, h * fade));
            rect(TitleArt::Diamond, cx + hw - ds, y - ds, cx + hw + ds, y + ds, rgba(232, 232, 236, h * fade));
        }
    }
    return q;
}

// ---------------------------------------------------------------- the moving fog and its light (shaders/title.hlsl PS_TitleFog is the same, line for line)
namespace {
struct F2 { float x, y; };
inline F2 operator+(F2 a, F2 b) { return { a.x + b.x, a.y + b.y }; } inline F2 operator-(F2 a, F2 b) { return { a.x - b.x, a.y - b.y }; }
inline F2 operator*(F2 a, float k) { return { a.x * k, a.y * k }; }
inline float sat(float v) { return std::clamp(v, 0.f, 1.f); }
inline float sstep(float a, float b, float v) { float t = sat((v - a) / (b - a)); return t * t * (3 - 2 * t); }
inline float fracf(float v) { return v - std::floor(v); }
inline float hash12(float px, float py) { float x = fracf(px * 0.1031f), y = fracf(py * 0.1031f), z = fracf(px * 0.1031f); float d = x * (y + 33.33f) + y * (z + 33.33f) + z * (x + 33.33f); x += d; y += d; z += d; return fracf((x + y) * z); }
struct Patch { F2 c, r; float ang, k; F2 src; float rayK; };   // where light comes in: middle, half sizes, turn, strength; the light's source (above the screen)
const Patch kPatches[3] = {
    { { -0.287f, -0.250f }, { 0.200f, 0.085f },  0.06f, 1.00f, {  0.19f, -1.40f }, 1.00f },   // above the title's left: the big shaft down to the lower left
    { {  0.300f, -0.235f }, { 0.120f, 0.050f },  0.00f, 0.65f, {  0.27f, -1.50f }, 0.55f },   // by the title's end: a narrow one, almost straight down
    { {  0.700f, -0.400f }, { 0.230f, 0.060f }, -0.45f, 0.85f, {  1.00f, -1.30f }, 0.12f },   // up in the right corner, slanted
};
}
static void sample(const Rgba& p, float u, float v, float out[4]);
static void noiseTex(const Rgba& n, F2 uv, float o[3]) { float c[4]; sample(n, uv.x, uv.y, c); o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; }
static float patchAt(const Patch& p, F2 x) {   // how much of the opening is here (soft ellipse)
    F2 d = x - p.c; float cs = std::cos(p.ang), sn = std::sin(p.ang); float u = (d.x * cs + d.y * sn) / p.r.x, v = (-d.x * sn + d.y * cs) / p.r.y;
    return std::exp(-2.f * (u * u + v * v));
}
void titleFogPixel(const Rgba& N, float qx, float qy, float t, float fog, float light, float px, float py, float out[3]) {
    F2 q{ qx, qy }; float n[3];
    // the fog: big billows drifting right and slowly turning over (warped), thin wisps drifting left over them
    noiseTex(N, q * 0.35f + F2{ 0.010f * t, 0.013f * t }, n); F2 w{ n[1] - 0.5f, n[2] - 0.5f };
    noiseTex(N, q * 0.45f + w * 0.6f + F2{ 0.022f * t, 0.004f * t }, n); float a = n[0];
    noiseTex(N, q * 1.20f + w * 0.3f - F2{ 0.050f * t, 0.008f * t } + F2{ 0.37f, 0.37f }, n); float b = n[2];
    float dens = sat((a * 0.8f + b * 0.55f - 0.58f) * 3.2f) * fog;
    float col = 0.018f + 0.05f * dens;
    // the light coming in at the openings, and its shafts through the fog (the fog moving through them: they shimmer and break)
    float jit = hash12(px + 17.3f, py + 5.1f), speck = 0.62f + 0.76f * hash12(px, py);
    float lit = 0;
    noiseTex(N, q * 0.9f + F2{ 0.03f * t, 0.012f * t }, n); float breathe = 0.55f + 0.9f * n[1];   // (the openings brighten and dim as the fog passes)
    for (const Patch& P : kPatches) {
        float e = patchAt(P, q) * breathe;
        float glow = e * (0.45f + 0.5f * dens) * speck * 0.8f;
        F2 d = q - P.c; float far = std::sqrt(d.x * d.x / (P.r.x * P.r.x) + d.y * d.y / (P.r.y * P.r.y));
        float halo = std::exp(-far * 0.35f) * 0.10f * (0.3f + dens);
        // the shaft: along the line from this pixel to the source, the opening it crosses, where the fog lets it through
        float ray = 0;
        F2 toS = P.src - q; float dy = q.y - P.src.y;
        if (dy > 0.01f) {
            float R = 2.2f * (std::fabs(std::sin(P.ang)) * P.r.x + std::fabs(std::cos(P.ang)) * P.r.y);
            float f0 = sat((q.y - (P.c.y + R)) / dy), f1 = sat((q.y - (P.c.y - R)) / dy);
            if (f1 > f0) {
                float acc = 0; const int S = 24;
                for (int k = 0; k < S; k++) {
                    float f = f0 + (f1 - f0) * (k + jit) / S; F2 x = q + toS * f;
                    noiseTex(N, x * 3.0f - F2{ 0.060f * t, 0.010f * t } + F2{ 0.37f, 0.37f }, n);   // (wisps passing the opening: streaks along the shaft)
                    float through = 1 - 0.9f * sstep(0.44f, 0.60f, n[2]);
                    noiseTex(N, x * 0.9f + F2{ 0.03f * t, 0.012f * t }, n);
                    acc += patchAt(P, x) * (0.55f + 0.9f * n[1]) * through;
                }
                float len = std::sqrt(toS.x * toS.x + toS.y * toS.y) * (f1 - f0);
                ray = P.rayK * acc / S * len / (1.25f * P.r.y) * 1.25f * std::exp(-std::sqrt(d.x * d.x + d.y * d.y) * 0.7f) * (0.55f + 0.6f * dens);
            }
        }
        lit += P.k * (glow + halo + ray);
    }
    // glints drifting in the mist below the title
    noiseTex(N, F2{ q.x * 0.9f + 0.006f * t, q.y * 7.0f + 0.3f }, n);
    float band = std::exp(-((q.y - 0.075f) / 0.045f) * ((q.y - 0.075f) / 0.045f)) * sstep(0.62f, 0.45f, std::fabs(q.x));
    lit += band * sstep(0.64f, 0.74f, n[2]) * 0.16f * (0.4f + dens);
    float v = col + lit * light * 0.9f;
    out[0] = sat(v * 0.97f); out[1] = sat(v * 0.97f); out[2] = sat(v * 1.0f);
}

// ---------------------------------------------------------------- burning
std::vector<float> screenBurnField(int w, int h, uint32_t seed) {
    std::vector<float> f((size_t)w * h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float dx = (x + 0.5f) / w * 2 - 1, dy = (y + 0.5f) / h * 2 - 1, d = std::min(1.f, std::sqrt(dx * dx * 0.7f + dy * dy * 1.3f) / 1.25f);
        f[(size_t)y * w + x] = 0.55f * (1 - d) + 0.45f * fbm(x * 320.f / w / 26.f, y * 180.f / h / 26.f, 64, seed, 4);
    }
    return f;
}
std::vector<float> wordBurnField(int w, int h, uint32_t seed) {
    std::vector<float> f((size_t)w * h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) f[(size_t)y * w + x] = 0.75f * x / std::max(1, w) + 0.25f * fbm(x / 9.f, y / 9.f, 256, seed, 3);
    return f;
}
void burnMask(float p, const std::vector<float>& field, int w, int h, Rgba& out) {
    if (out.w != w || out.h != h) out.make(w, h);
    float th = p * 1.12f;
    for (int i = 0; i < w * h; i++) {
        float e = th - (i < (int)field.size() ? field[i] : 1.f); uint8_t* o = &out.px[(size_t)i * 4];
        if (e > 0.045f) { o[0] = o[1] = o[2] = 0; o[3] = 255; }                                   // (burned: black)
        else if (e > 0) { float k = e / 0.045f; o[0] = (uint8_t)(255 * (1 - 0.8f * k)); o[1] = (uint8_t)(150 * (1 - k)); o[2] = (uint8_t)(40 * (1 - k)); o[3] = 255; }   // (the glowing edge, charring to black)
        else if (e > -0.03f) { float k = 1 + e / 0.03f; o[0] = 255; o[1] = 120; o[2] = 30; o[3] = (uint8_t)(k * k * 150); }   // (heat just ahead of it)
        else o[3] = 0;
    }
}
void burnIn(const Rgba& word, float p, const std::vector<float>& field, Rgba& out) {
    if (out.w != word.w || out.h != word.h) out.make(word.w, word.h);
    float th = std::clamp(p, 0.f, 1.f) * 1.25f;
    for (int i = 0; i < word.w * word.h; i++) {
        const uint8_t* s = &word.px[(size_t)i * 4]; uint8_t* o = &out.px[(size_t)i * 4];
        float e = th - (i < (int)field.size() ? field[i] : 1.f);   // (catching left to right, raggedly)
        if (e > 0.09f) { o[0] = s[0]; o[1] = s[1]; o[2] = s[2]; o[3] = s[3]; }
        else if (e > 0) { float k = e / 0.09f; o[0] = (uint8_t)(255 + (s[0] - 255) * k); o[1] = (uint8_t)(110 + (s[1] - 110) * k); o[2] = (uint8_t)(30 + (s[2] - 30) * k * k); o[3] = s[3]; }   // (embers cooling to the word's own colour)
        else if (e > -0.025f && s[3] > 0) { float k = 1 + e / 0.025f; o[0] = 255; o[1] = 90; o[2] = 20; o[3] = (uint8_t)(s[3] * k * 0.6f); }   // (just catching)
        else o[3] = 0;
    }
}

// ---------------------------------------------------------------- drawing in software (tests and previews)
static void sample(const Rgba& p, float u, float v, float out[4]) {   // bilinear, wrapping
    float x = u * p.w - 0.5f, y = v * p.h - 0.5f; int x0 = (int)std::floor(x), y0 = (int)std::floor(y); float fx = x - x0, fy = y - y0;
    auto px = [&](int X, int Y) { X = ((X % p.w) + p.w) % p.w; Y = ((Y % p.h) + p.h) % p.h; return p.at(X, Y); };
    const uint8_t* a = px(x0, y0), * b = px(x0 + 1, y0), * c = px(x0, y0 + 1), * d = px(x0 + 1, y0 + 1);
    for (int k = 0; k < 4; k++) out[k] = ((a[k] * (1 - fx) + b[k] * fx) * (1 - fy) + (c[k] * (1 - fx) + d[k] * fx) * fy) / 255.f;
}
void drawTitle(const TitleArt& art, const std::vector<TitleQuad>& quads, Rgba& scr, const Rgba* burn, const Rgba* titleNow) {
    scr.make(art.screenW, art.screenH, 0xFF000000);
    std::vector<float> acc((size_t)scr.w * scr.h * 3, 0.f);
    auto tri = [&](const TitleQuad& q, int i0, int i1, int i2, const Rgba& pic) {
        float x0 = q.x[i0], y0 = q.y[i0], x1 = q.x[i1], y1 = q.y[i1], x2 = q.x[i2], y2 = q.y[i2];
        float den = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2); if (std::fabs(den) < 1e-6f) return;
        int bx0 = std::max(0, (int)std::floor(std::min({ x0, x1, x2 }))), bx1 = std::min(scr.w - 1, (int)std::ceil(std::max({ x0, x1, x2 })));
        int by0 = std::max(0, (int)std::floor(std::min({ y0, y1, y2 }))), by1 = std::min(scr.h - 1, (int)std::ceil(std::max({ y0, y1, y2 })));
        float cr = (q.col & 255) / 255.f, cg = ((q.col >> 8) & 255) / 255.f, cb = ((q.col >> 16) & 255) / 255.f, ca = (q.col >> 24) / 255.f;
        for (int y = by0; y <= by1; y++) for (int x = bx0; x <= bx1; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = ((y1 - y2) * (px - x2) + (x2 - x1) * (py - y2)) / den, w1 = ((y2 - y0) * (px - x2) + (x0 - x2) * (py - y2)) / den, w2 = 1 - w0 - w1;
            if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
            float u = w0 * q.u[i0] + w1 * q.u[i1] + w2 * q.u[i2], v = w0 * q.v[i0] + w1 * q.v[i1] + w2 * q.v[i2], c[4]; sample(pic, u, v, c);
            float a = c[3] * ca; float* d = &acc[((size_t)y * scr.w + x) * 3];
            float sr = c[0] * cr, sg = c[1] * cg, sb = c[2] * cb;
            if (q.add) { d[0] += sr * a; d[1] += sg * a; d[2] += sb * a; } else { d[0] += (sr - d[0]) * a; d[1] += (sg - d[1]) * a; d[2] += (sb - d[2]) * a; }
        }
    };
    for (const TitleQuad& q : quads) {
        if (q.pic == TitleArt::FogPass) {   // (the fog pass: every pixel, as the shader does)
            const float H = (float)scr.h, cx = scr.w * 0.5f, cy = scr.h * 0.5f;
            for (int y = 0; y < scr.h; y++) for (int x = 0; x < scr.w; x++) {
                float c[3]; titleFogPixel(art.pics[TitleArt::Noise], (x + 0.5f - cx) / H, (y + 0.5f - cy) / H, q.time, q.fog, q.light, x + 0.5f, y + 0.5f, c);
                float* d = &acc[((size_t)y * scr.w + x) * 3]; d[0] = c[0]; d[1] = c[1]; d[2] = c[2];
            }
            continue;
        }
        if (q.pic < 0 || q.pic >= (int)art.pics.size()) continue;
        const Rgba& pic = q.pic == TitleArt::Title && titleNow ? *titleNow : art.pics[q.pic];
        if (pic.w <= 0) continue;
        tri(q, 0, 1, 2, pic); tri(q, 0, 2, 3, pic);
    }
    if (burn && burn->w > 0) {
        TitleQuad b; b.pic = -1; b.col = 0xFFFFFFFF; float xs[4] = { 0, (float)scr.w, (float)scr.w, 0 }, ys[4] = { 0, 0, (float)scr.h, (float)scr.h }, us[4] = { 0, 1, 1, 0 }, vs[4] = { 0, 0, 1, 1 };
        for (int i = 0; i < 4; i++) { b.x[i] = xs[i]; b.y[i] = ys[i]; b.u[i] = us[i]; b.v[i] = vs[i]; }
        tri(b, 0, 1, 2, *burn); tri(b, 0, 2, 3, *burn);
    }
    for (size_t i = 0; i < (size_t)scr.w * scr.h; i++) for (int k = 0; k < 3; k++) scr.px[i * 4 + k] = (uint8_t)std::clamp(acc[i * 3 + k] * 255.f, 0.f, 255.f);
}
bool savePng(const Rgba& img, const std::string& path) { return writePng(path, img.w, img.h, img.px); }

}
