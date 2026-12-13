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
    {   // fog: two tileable cloud layers (white, the density as alpha)
        for (int k = 0; k < 2; k++) {
            Rgba& f = P[k == 0 ? TitleArt::FogA : TitleArt::FogB]; int fw = 512, fh = 256; f.make(fw, fh, 0x00FFFFFF);
            int per = k == 0 ? 6 : 3; float sx = per / (float)fw, sy = per / 2.f / (float)fh;
            for (int y = 0; y < fh; y++) for (int x = 0; x < fw; x++) {
                float n = fbm(x * sx, y * sy * 2, per, 11 + k * 101); n = smooth01((n - 0.32f) / 0.5f);
                f.at(x, y)[3] = (uint8_t)(n * 255);
            }
        }
    }
    {   // a light shaft: soft sides with streaks along it, fading in from the top and out toward the bottom
        Rgba& r = P[TitleArt::Ray]; int rw = 256, rh = 512; r.make(rw, rh, 0x00FFFFFF);
        for (int y = 0; y < rh; y++) for (int x = 0; x < rw; x++) {
            float u = (x + 0.5f) / rw, v = (y + 0.5f) / rh;
            float side = std::pow(std::sin(3.14159f * u), 1.6f), streak = 0.6f + 0.4f * fbm(u * 9, v * 0.6f, 9, 7, 3);
            float along = smooth01(v / 0.18f) * (1 - 0.7f * v);
            r.at(x, y)[3] = (uint8_t)std::clamp(side * streak * along * 255, 0.f, 255.f);
        }
    }
    {   // a blurry, grainy patch of light (the out-of-focus glow where the light comes in)
        Rgba& b = P[TitleArt::Blob]; int n = 256; b.make(n, n, 0x00FFFFFF);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
            float dx = (x + 0.5f) / n * 2 - 1, dy = (y + 0.5f) / n * 2 - 1, d2 = dx * dx + dy * dy;
            float a = std::exp(-d2 * 3.2f) * (0.7f + 0.3f * fbm(x / 24.f, y / 24.f, 64, 3, 3)) * (0.55f + 0.9f * rnd(x, y, 9));   // (grainy, like the concept)
            b.at(x, y)[3] = (uint8_t)std::clamp(a * 255 * (d2 < 1 ? 1 : 0), 0.f, 255.f);
        }
    }
    {   // glints: short bright flecks along a misty band (they drift sideways)
        Rgba& g = P[TitleArt::Glints]; int gw = 1024, gh = 128; g.make(gw, gh, 0x00FFFFFF);
        for (int i = 0; i < 260; i++) {
            int cx = (int)(rnd(i, 1, 5) * gw), cy = (int)(gh * (0.2f + 0.6f * rnd(i, 2, 5))), len = 6 + (int)(rnd(i, 3, 5) * 34); float a = 0.25f + 0.75f * rnd(i, 4, 5);
            for (int x = -len; x <= len; x++) for (int yy = -1; yy <= 1; yy++) {
                int X = ((cx + x) % gw + gw) % gw, Y = std::clamp(cy + yy, 0, gh - 1); float k = (1 - std::fabs((float)x) / (len + 1)) * (yy == 0 ? 1 : 0.35f) * a;
                uint8_t& al = g.at(X, Y)[3]; al = (uint8_t)std::min(255.f, al + k * 200);
            }
        }
        blurAlpha(g, 1);
        for (int y = 0; y < gh; y++) { float band = std::sin(3.14159f * (y + 0.5f) / gh); for (int x = 0; x < gw; x++) g.at(x, y)[3] = (uint8_t)(g.at(x, y)[3] * band); }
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

    rect(TitleArt::Dot, 0, 0, W, H, rgba(10, 10, 12, 1));   // (the dark)
    // the fog comes up before the music comes in; then the light breaks through
    float fog = smooth01((t - T.fogFrom) / 2.4f);
    float light = 0.32f * smooth01((t - T.fogFrom - 0.6f) / (T.breakThrough - T.fogFrom));
    if (t >= T.breakThrough) { float k = (t - T.breakThrough) / 0.9f; light = 0.32f + 0.68f * smooth01(k) + 0.18f * std::exp(-3 * std::max(0.f, k - 0.6f)) * smooth01(k); }
    light *= 0.93f + 0.07f * std::sin(t * 0.37f);   // (it breathes)
    if (fog > 0) {   // (dark, slow fog: it is mostly black in the concept; the light makes the picture)
        float d1 = t * 0.006f, d2 = t * 0.0035f;
        rect(TitleArt::FogB, 0, 0, W, H, rgba(17, 17, 19, 0.8f * fog), d2, 0, d2 + 1.2f, 1.0f);
        rect(TitleArt::FogA, 0, 0, W, H, rgba(22, 22, 25, 0.5f * fog), -d1, 0.1f, -d1 + 2.2f, 1.1f);
    }
    if (light > 0) {
        auto lit = [&](float a) { return rgba(236, 236, 240, a * light); };
        // the big shaft on the left: from the bright patch above the title down to the lower left
        quad4(TitleArt::Ray, X(400), Y(250), X(800), Y(250), X(680), Y(1130), X(-200), Y(1130), lit(0.36f), true);
        quad4(TitleArt::Ray, X(470), Y(300), X(700), Y(300), X(560), Y(1100), X(160), Y(1100), lit(0.10f), true);   // (a brighter core in it)
        // a faint narrow one on the right, almost straight down
        quad4(TitleArt::Ray, X(1250), Y(330), X(1470), Y(330), X(1520), Y(1100), X(1260), Y(1100), lit(0.12f), true);
        // the patches of light (blurry, grainy, as if out of focus): above the title on the left, by its end, and up in the right corner
        rect(TitleArt::Blob, X(440), Y(170), X(800), Y(400), lit(0.80f), 0, 0, 1, 1, true);
        rect(TitleArt::Blob, X(560), Y(215), X(940), Y(345), lit(0.55f), 0, 0, 1, 1, true);
        rect(TitleArt::Blob, X(1170), Y(235), X(1430), Y(350), lit(0.62f), 0, 0, 1, 1, true);
        quad4(TitleArt::Blob, X(1440), Y(190), X(1880), Y(-90), X(2040), Y(90), X(1560), Y(330), lit(0.95f), true);
        // glints drifting in the mist below the title
        float g = t * 0.004f;
        rect(TitleArt::Glints, X(330), Y(540), X(1590), Y(700), lit(0.22f), g, 0, g + 1.3f, 1, true);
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
        if (e > 0.09f) { o[0] = o[1] = o[2] = 255; o[3] = s[3]; }
        else if (e > 0) { float k = e / 0.09f; o[0] = 255; o[1] = (uint8_t)(110 + 145 * k); o[2] = (uint8_t)(30 + 225 * k * k); o[3] = s[3]; }   // (embers cooling to white)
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
