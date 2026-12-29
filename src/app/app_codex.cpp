// app_codex.cpp : part of App (app.h) - the codex (codex.h; Lorey, 2026-12-29): the game menu's book of every enemy he has fought. An ink
// drawing on the left page, what is known on the right, bookmarks for the kinds, pages that bend when they turn. The pages and pictures are
// the game's own: codex_pages*.json and ui/codex in the project. Also here: the pack's pixel pictures (ui/iron/items) and the signs.
#include "app.h"
#include "uikit.h"
#include "../core/png.h"
#include "../game/ironkit.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
using namespace uik;

static const float kPageW = 744, kPageH = 792, kSpine = 1080, kPageY = 177, kMarkY = 246, kMarkStep = 102;   // (layout space, 1920 x 1080)

// ---------------------------------------------------------------- the book, what he has of it
void App::CodexLoad() {   // the project's newest codex_pages*.json
        if (codexFor == projectDir) return; codexFor = projectDir; codexBook = CodexBook{}; codexPics.clear(); if (projectDir.empty()) return;
        std::vector<std::string> names; std::error_code ec; for (const auto& e : std::filesystem::directory_iterator(std::filesystem::u8path(projectDir), ec)) { const std::string n = e.path().filename().u8string(); if (Lower(n).rfind("codex_pages", 0) == 0 && Lower(n).size() > 5 && Lower(n).substr(n.size() - 5) == ".json") names.push_back(n); }
        std::sort(names.begin(), names.end()); if (names.empty()) { LogI("Codex: no codex_pages*.json in the project"); return; }
        std::ifstream f(std::filesystem::u8path(projectDir + "/" + names.back()), std::ios::binary); std::string err, t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (codexBook.load(t, &err)) LogI("Codex: " + std::to_string(codexBook.pages.size()) + " pages from " + names.back()); else LogW("Codex: " + names.back() + " couldn't be read: " + err);
    }
std::string App::CodexKeyOf(const EnemyDef& d) { CodexLoad(); const int i = codexBook.pageOf(d.codex, d.name, d.model, d.id); return i < 0 ? std::string() : codexBook.pages[i].key; }
void App::CodexMeet(const EnemyDef& d) {   // the first blow between them, either way: he has the page now
        const std::string k = CodexKeyOf(d); if (codexHas.meet(k)) codexNew.push_back(k);
    }
bool App::HeroInFight() const {   // someone is after him
        for (const auto& kv : enemyRt) { const EnemyRt& r = kv.second; if (r.gone || r.run.dead || !r.run.set) continue; const EnemyState st = r.run.st; if (st == EnemyState::Idle || st == EnemyState::Pile || st == EnemyState::Home || st == EnemyState::Finished) continue; if (isShifter(kv.first) && shiftRun.st != ShifterRun::Fighting) continue; if (length(player.feet - r.pos) < 40) return true; }
        return false;
    }
void App::CodexStep(double dt) {   // a new page is told once it is quiet again
        if (codexNew.empty() || !playMode) { codexCalm = 0; return; } codexCalm = HeroInFight() || SceneOn() || play.dead() || zoneRun.stage || heroFin.which >= 0 ? 0 : codexCalm + dt; if (codexCalm < 2.5) return;
        std::vector<Found> got; for (const std::string& k : codexNew) if (const int i = codexBook.find(k); i >= 0) got.push_back({ "", codexBook.pages[i].name.empty() ? "A new page in the codex" : "Codex: " + codexBook.pages[i].name, 1, 4 }); codexNew.clear(); codexCalm = 0; FoundShow(got);
    }

// ---------------------------------------------------------------- pictures
bool App::MakeTex(const std::vector<uint8_t>& px, int w, int h, UiTex& t) {
        t = UiTex{}; if (w <= 0 || h <= 0 || px.size() < (size_t)w * h * 4) return false;
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.Usage = D3D11_USAGE_IMMUTABLE;
        D3D11_SUBRESOURCE_DATA sd{ px.data(), (UINT)w * 4, 0 }; ComPtr<ID3D11Texture2D> tx; if (FAILED(dev->CreateTexture2D(&d, &sd, &tx)) || FAILED(dev->CreateShaderResourceView(tx.Get(), nullptr, &t.srv))) return false; t.w = w; t.h = h; return true;
    }
const App::UiTex& App::CodexTex(const std::string& name, float s) {   // a page's picture, made as big as it is drawn (a smooth picture: smaller in one go, not by skipping dots); none: empty
        const int H = std::max(64, (int)std::lround(kPageH * s)), W = std::max(64, (int)std::lround(kPageW * s)); auto it = codexPics.find(name); if (it != codexPics.end() && it->second.forH == H) return it->second.t;
        CodexPic& c = codexPics[name]; if (c.t.srv) titleOld.push_back(c.t.srv); c = CodexPic{}; c.forH = H; int w = 0, h = 0; std::vector<uint8_t> px; bool got = false;
        if (!projectDir.empty() && !name.empty()) for (const char* dir : { "/ui/codex/", "/ui/iron/" }) for (const std::string& n : { "cx_" + name + ".jpg", name + ".jpg", name + ".png" }) if (!got) got = readImage(projectDir + dir + n, w, h, px) && w > 0 && h > 0;
        if (!got) return c.t;
        if (H < h && W < w) {   // each new dot: the mean of the old ones under it
            std::vector<uint8_t> q((size_t)W * H * 4); for (int y = 0; y < H; y++) { const double y0 = (double)y * h / H, y1 = (double)(y + 1) * h / H; for (int x = 0; x < W; x++) { const double x0 = (double)x * w / W, x1 = (double)(x + 1) * w / W; double sum[4] = { 0, 0, 0, 0 }, all = 0;
                for (int v = (int)y0; v < y1 && v < h; v++) { const double fy = std::min<double>(y1, v + 1) - std::max<double>(y0, v); for (int u = (int)x0; u < x1 && u < w; u++) { const double k = fy * (std::min<double>(x1, u + 1) - std::max<double>(x0, u)); const uint8_t* p = &px[((size_t)v * w + u) * 4]; for (int z = 0; z < 4; z++) sum[z] += p[z] * k; all += k; } }
                for (int z = 0; z < 4; z++) q[((size_t)y * W + x) * 4 + z] = (uint8_t)std::clamp(sum[z] / all + 0.5, 0.0, 255.0); } }
            px.swap(q); w = W; h = H;
        }
        MakeTex(px, w, h, c.t); return c.t;
    }
const App::UiTex& App::ItemTex(const ItemDef& d) {   // the item's pixel picture: its own (id_<item>), else its kind's with the item's colour where the kind has any; none: empty
        if (itemPicsFor != projectDir) { itemPicsFor = projectDir; for (auto& kv : itemPics) if (kv.second.srv) titleOld.push_back(kv.second.srv); itemPics.clear(); }
        char key[96]; std::snprintf(key, sizeof key, "%s|%s|%06x", d.id.c_str(), itemIconName(d.icon), (unsigned)d.tint); auto it = itemPics.find(key); if (it != itemPics.end()) return it->second;
        UiTex& t = itemPics[key]; if (projectDir.empty()) return t; const std::string dir = projectDir + "/ui/iron/items/"; int w = 0, h = 0, w2 = 0, h2 = 0; std::vector<uint8_t> a, b;
        if (!d.id.empty() && readImage(dir + "id_" + d.id + ".png", w, h, a)) { MakeTex(a, w, h, t); return t; }
        const bool top = readImage(dir + itemIconName(d.icon) + ".png", w, h, a), under = readImage(dir + itemIconName(d.icon) + "_tint.png", w2, h2, b); if (!top && !under) return t; if (top && under && (w != w2 || h != h2)) { MakeTex(a, w, h, t); return t; } if (!top) { w = w2; h = h2; a.assign(b.size(), 0); } if (!under) b.assign(a.size(), 0);
        const uint32_t tint = d.tint ? d.tint : itemIconColour(d.icon); const int c[3] = { (int)(tint >> 16 & 255), (int)(tint >> 8 & 255), (int)(tint & 255) };
        for (size_t i = 0; i < a.size(); i += 4) { const int over = a[i + 3]; if (b[i + 3] && over < 255) { for (int z = 0; z < 3; z++) { const int u = std::min(255, c[z] * b[i + z] / 208); a[i + z] = (uint8_t)((a[i + z] * over + u * (255 - over)) / 255); } a[i + 3] = (uint8_t)std::max(over, (int)b[i + 3]); } }
        MakeTex(a, w, h, t); return t;
    }

// ---------------------------------------------------------------- one page, flat, its top left at (0, 0)
void App::CodexPageDraw(ImDrawList* dl, const CodexSpread& sp, int number, bool right, float s) {
        const float W = kPageW * s, H = kPageH * s; auto P = [&](float x, float y) { return ImVec2(x * s, y * s); }; const CodexPage* e = sp.page >= 0 && sp.page < (int)codexBook.pages.size() ? &codexBook.pages[sp.page] : nullptr;
        const UiTex& t = CodexTex(e ? right ? e->paper : e->key : right ? "d_right" : "d_left", s);
        if (t.srv) dl->AddImage((ImTextureID)(intptr_t)t.srv.Get(), ImVec2(0, 0), ImVec2(W, H)); else dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), col(e || right ? 0xC4AE84 : 0x1A1420));
        const ImU32 no = IM_COL32(30, 16, 6, 0), some = IM_COL32(30, 16, 6, 51), most = IM_COL32(20, 10, 4, 140); auto dark = [&](float a, float b, ImU32 ca, ImU32 cb) { if (right) { std::swap(a, b); std::swap(ca, cb); a = 1 - a; b = 1 - b; } dl->AddRectFilledMultiColor(ImVec2(a * W, 0), ImVec2(b * W, H), ca, cb, cb, ca); };   // (darker into the fold)
        dark(0.82f, 0.95f, no, some); dark(0.95f, 1.f, some, most);
        if (!right) return;
        auto lean = [&](int v0, float tilt, float turn, ImVec2 c) { const float cs = std::cos(turn), sn = std::sin(turn); for (int i = v0; i < dl->VtxBuffer.Size; i++) { ImVec2& p = dl->VtxBuffer[i].pos; float x = p.x - c.x, y = p.y - c.y; x -= y * tilt; p = ImVec2(c.x + x * cs - y * sn, c.y + x * sn + y * cs); } };
        auto slanted = [&](float size, ImVec2 at, uint32_t rgb, const std::string& w) { const int v0 = dl->VtxBuffer.Size; SpacedText(dl, size * s, at, col(rgb), w.c_str(), 0); lean(v0, 0.2f, 0, at); };
        auto rule = [&](float x, float y, float w) { const float th = std::max(1.f, std::round(2 * s)), m = x + w * 0.5f; dl->AddRectFilled(P(x, y), ImVec2((m - 19) * s, y * s + th), col(0x7A5A38)); dl->AddRectFilled(P(m + 19, y), ImVec2((x + w) * s, y * s + th), col(0x7A5A38)); const ImVec2 c = P(m, y + 1); const float r = 7.8f * s; dl->AddQuadFilled(ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y), col(0x2C1D10)); };
        SpacedText(dl, 22 * s, P(kPageW * 0.5f, 725), col(0x5A4128), std::to_string(number).c_str(), 0);
        if (!e) {
            float y = 339; for (const std::string& l : { std::string("Nothing Is Written"), std::string("Here Yet") }) { UiCaps(dl, 40 * s, P(446, y), col(0x2C1D10), l.c_str()); y += 46; } rule(226, y - 2, 440); y += 41;
            for (const std::string& l : UiWrap("Something is still out there. It gets its page when it has been met, and fought.", 27 * s, 430 * s)) { slanted(27, P(446, y), 0x2C1D10, l); y += 38; } return;
        }
        if (e->name.empty()) { for (const auto& b : { std::array<float, 4>{ 372, 96, 165, 25 }, { 280, 90, 62, 31 }, { 455, 101, 74, 33 }, { 360, 86, 84, 28 }, { 225, 104, 20, 11 }, { 541, 88, 16, 9 }, { 566, 106, 6, 5 } }) dl->AddEllipseFilled(P(b[0], b[1]), ImVec2(b[2] * s, b[3] * s), col(0x150D1C), 0, 40); }   // (blotted out)
        else { const float w = UiCapsWidth(54 * s, e->name.c_str()); UiCaps(dl, 54 * s * std::min(1.f, 556 * s / std::max(1.f, w)), P(372, 96), col(0x2C1D10), e->name.c_str()); }
        if (!e->line.empty()) slanted(26, P(372, 144), 0x5A4128, e->line);
        rule(90, 180, 564);
        for (float z : { 27.f, 25.f, 23.f, 21.f, 19.f }) {   // (as big as there is room for)
            const float lh = z * 1.36f, bottom = e->note.empty() ? 700.f : 604.f; float y = 210; struct Line { float x, y; std::string t; }; std::vector<Line> ls; float capW = 0; std::string cap;
            for (size_t k = 0; k < e->text.size(); k++) {
                std::string p = e->text[k]; if (!k && !p.empty() && (unsigned char)p[0] < 128) { cap = p.substr(0, 1); p.erase(0, 1); capW = SpacedWidth(88 * s, cap.c_str(), 0) / s + 10; }
                std::istringstream ws(p); std::string w, line; int n = 0; const int beside = k ? 0 : (int)std::ceil((73 - 0.2f * lh) / lh); auto put = [&]() { ls.push_back({ n < beside ? 90 + capW : 90, y + lh * 0.5f, line }); y += lh; n++; line.clear(); };
                while (ws >> w) { const std::string t2 = line.empty() ? w : line + " " + w; if (!line.empty() && SpacedWidth(z * s, t2.c_str(), 0) > (n < beside ? 564 - capW : 564) * s) { put(); line = w; } else line = t2; } if (!line.empty()) put(); if (!k && n < beside) y = 210 + beside * lh; y += 14;
            }
            if (y - 14 > bottom && z > 19) continue;
            if (!cap.empty()) SpacedText(dl, 88 * s, P(90, 249), col(0x5A1F1A), cap.c_str(), 0, 0); for (const Line& l : ls) SpacedText(dl, z * s, P(l.x, l.y), col(0x2C1D10), l.t.c_str(), 0, 0); break;
        }
        if (!e->note.empty()) { const int v0 = dl->VtxBuffer.Size; float y = 628; for (const std::string& l : UiWrap(e->note, 26 * s, 508 * s)) { slanted(26, P(372, y), 0x4B2F6B, l); y += 32; } lean(v0, 0, -0.021f, P(372, 644)); }   // (someone's hand, a little askew)
        if (const auto k = codexHas.pages.find(e->key); k != codexHas.pages.end() && k->second.beaten > 0) SpacedText(dl, 22 * s, P(90, 725), col(0x5A4128), ("Defeated " + std::to_string(k->second.beaten)).c_str(), 0, 0);
    }

// ---------------------------------------------------------------- the book lying open; a sheet turning
void App::CodexGo(int to) {
        const std::vector<CodexSpread> sp = codexSpreads(codexBook, codexHas); const int at = std::clamp(codexAt, 0, std::max(0, (int)sp.size() - 1)); if (codexTurn.on || to == at || to < 0 || to >= (int)sp.size()) return;
        codexTurn = CodexTurning{}; codexTurn.on = true; codexTurn.forward = to > at; const int lo = std::min(at, to), hi = std::max(at, to), m = std::min(kCodexSheets, hi - lo); for (int k = 0; k <= m; k++) codexTurn.p.push_back((int)std::lround(lo + (double)(hi - lo) * k / m)); codexAt = to;
        UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover);
    }
void App::CodexGoCat(int c) { const std::vector<CodexSpread> sp = codexSpreads(codexBook, codexHas); for (int i = 0; i < (int)sp.size(); i++) if (sp[i].cat == c) { CodexGo(i); return; } }
bool App::MenuCodexKey(WPARAM k) {
        const std::vector<CodexSpread> sp = codexSpreads(codexBook, codexHas); if (sp.empty()) return true; const int at = std::clamp(codexAt, 0, (int)sp.size() - 1);
        if (k == 'D' || k == VK_RIGHT) CodexGo(at + 1); else if (k == 'A' || k == VK_LEFT) CodexGo(at - 1); else if (k == 'S' || k == VK_DOWN) CodexGoCat(sp[at].cat + 1); else if (k == 'W' || k == VK_UP) CodexGoCat(sp[at].cat - 1); return true;
    }
// a flat page's drawing (made at (0, 0)), one upright strip of it at a time, each corner put where `to` says (strip, x in the page, y) and darkened
static void bendOver(ImDrawList* dl, const ImDrawList& from, float W, bool right, const std::function<ImVec2(int, float, float)>& to, const std::function<float(int)>& light) {
    struct V { float x, y, u, v, c[4]; }; const float sw = W / kCodexStrips; std::vector<V> poly, next;
    for (int k = 0; k < kCodexStrips; k++) {
        const float x0 = right ? k * sw : W - (k + 1) * sw, x1 = x0 + sw, lit = light(k); if (lit < 0) continue;   // (the side turned away)
        for (const ImDrawCmd& c : from.CmdBuffer) {
            if (c.UserCallback || !c.ElemCount) continue; dl->PushTexture(c.TexRef);
            for (unsigned i = 0; i + 2 < c.ElemCount; i += 3) {
                poly.clear(); float mn = 1e9f, mx = -1e9f; for (int j = 0; j < 3; j++) { const ImDrawVert& q = from.VtxBuffer[(int)(from.IdxBuffer[(int)(c.IdxOffset + i + j)] + c.VtxOffset)]; V v{ q.pos.x, q.pos.y, q.uv.x, q.uv.y, {} }; for (int z = 0; z < 4; z++) v.c[z] = (float)(q.col >> (8 * z) & 255); poly.push_back(v); mn = std::min(mn, v.x); mx = std::max(mx, v.x); }
                if (mx <= x0 || mn >= x1) continue;
                for (int side = 0; side < 2; side++) { const float edge = side ? x1 : x0; if (side ? mx <= x1 : mn >= x0) continue; next.clear(); for (size_t a = 0; a < poly.size(); a++) { const V &p = poly[a], &q = poly[(a + 1) % poly.size()]; const bool pi = side ? p.x <= edge : p.x >= edge, qi = side ? q.x <= edge : q.x >= edge; if (pi) next.push_back(p); if (pi != qi) { const float t = (edge - p.x) / (q.x - p.x); V r; r.x = edge; r.y = p.y + (q.y - p.y) * t; r.u = p.u + (q.u - p.u) * t; r.v = p.v + (q.v - p.v) * t; for (int z = 0; z < 4; z++) r.c[z] = p.c[z] + (q.c[z] - p.c[z]) * t; next.push_back(r); } } poly.swap(next); }
                const int n = (int)poly.size(); if (n < 3) continue; dl->PrimReserve((n - 2) * 3, n); const unsigned base = dl->_VtxCurrentIdx;
                for (const V& v : poly) { ImU32 cc = 0; for (int z = 0; z < 4; z++) cc |= (ImU32)std::clamp(v.c[z] * (z < 3 ? lit : 1.f) + 0.5f, 0.f, 255.f) << (8 * z); dl->PrimWriteVtx(to(k, v.x, v.y), ImVec2(v.u, v.v), cc); }
                for (int t = 1; t + 1 < n; t++) { dl->PrimWriteIdx((ImDrawIdx)base); dl->PrimWriteIdx((ImDrawIdx)(base + t)); dl->PrimWriteIdx((ImDrawIdx)(base + t + 1)); }
            }
            dl->PopTexture();
        }
    }
}
void App::MenuCodex(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click, float dt) {
        const float s = m.s; CodexLoad(); auto in = [&](float x, float y, float w, float h) { return mouse.x >= x && mouse.x < x + w && mouse.y >= y && mouse.y < y + h; };
        IronPic(dl, "book", m.P(309, 174), m.P(1869, 1020), IM_COL32(0, 0, 0, 128)); const std::vector<CodexSpread> sp = codexSpreads(codexBook, codexHas);
        if (sp.empty()) { IronPic(dl, "book", m.P(300, 156), m.P(1860, 1002)); SpacedText(dl, 30 * s, m.P(1080, 579), col(pal::text), "The book is empty.", 0); return; }
        codexAt = std::clamp(codexAt, 0, (int)sp.size() - 1); const int cat = sp[codexAt].cat;
        // ---- the bookmarks stick out from under the cover
        for (int c = 0; c < (int)codexBook.cats.size() && c < 7; c++) {
            const bool on = c == cat; const float w = on ? 252.f : 222.f, x = 330 - w, y = kMarkY + kMarkStep * c, size = on ? 27.f : 24.f; IronBox(dl, on ? "mark_on" : "mark", m.P(x, y), m.P(330, y + 78), s);
            std::vector<std::string> ls; if (UiCapsWidth(size * s, codexBook.cats[c].c_str()) > (w - 54) * s) { std::istringstream q(codexBook.cats[c]); std::string t; while (q >> t) ls.push_back(t); } else ls.push_back(codexBook.cats[c]);   // (a long name: a line a word)
            for (size_t i = 0; i < ls.size(); i++) UiCaps(dl, size * s, m.P(x + 24, y + 36 + ((float)i - (ls.size() - 1) * 0.5f) * size * 0.95f), col(on ? 0x2C1D10 : 0xE2CDA4), ls[i].c_str(), 0);
            bool fresh = false; for (const auto& kv : codexHas.pages) if (const int p = codexBook.find(kv.first); p >= 0 && codexBook.pages[p].cat == c) fresh |= !kv.second.seen;
            if (fresh) { const ImVec2 q = m.P(x + 3, y + 3); for (float r : { 15.f, 10.5f }) dl->AddQuadFilled(ImVec2(q.x, q.y - r * s), ImVec2(q.x + r * s, q.y), ImVec2(q.x, q.y + r * s), ImVec2(q.x - r * s, q.y), r > 12 ? col(0x0B0B0C) : col(0xF4EFE2)); }
            if (click && in(x, y, w - 30, 78)) { click = false; CodexGoCat(c); }
        }
        IronPic(dl, "book", m.P(300, 156), m.P(1860, 1002));
        if (click && !codexTurn.on && in(kSpine + kPageW - 150, kPageY, 150, kPageH)) { click = false; CodexGo(codexAt + 1); } else if (click && !codexTurn.on && in(kSpine - kPageW, kPageY, 150, kPageH)) { click = false; CodexGo(codexAt - 1); }
        // ---- the pages
        const float W = kPageW * s, H = kPageH * s; const ImVec2 spine(std::round(m.P(kSpine, kPageY).x), std::round(m.P(kSpine, kPageY).y));
        auto page = [&](ImDrawList& t, int i, bool right) { t._ResetForNewFrame(); t.PushTexture(ImGui::GetIO().Fonts->TexRef); t.PushClipRect(ImVec2(-1e5f, -1e5f), ImVec2(1e5f, 1e5f)); i = std::clamp(i, 0, (int)sp.size() - 1); CodexPageDraw(&t, sp[i], i * 2 + 2, right, s); };
        ImDrawList t(ImGui::GetDrawListSharedData()); auto flat = [&](int i, bool right) { page(t, i, right); bendOver(dl, t, W, right, [&](int, float x, float y) { return ImVec2(spine.x + (right ? x : x - W), spine.y + y); }, [](int) { return 1.f; }); };
        if (!codexTurn.on) { flat(codexAt, false); flat(codexAt, true); if (sp[codexAt].page >= 0) codexHas.pages[codexBook.pages[sp[codexAt].page].key].seen = true; return; }
        CodexTurning& T = codexTurn; const int n = (int)T.p.size() - 1; T.t += std::min(dt, 0.05f); const float one = kCodexTurn + (n > 1 ? 0.08f : 0), all = one + (n - 1) * kCodexApart;
        flat(T.p.front(), false); flat(T.p.back(), true);
        dl->AddRectFilled(ImVec2(spine.x - W, spine.y), ImVec2(spine.x + W, spine.y + H), IM_COL32(20, 10, 4, (int)(115 * std::sin(3.14159265f * std::clamp(T.t / all, 0.f, 1.f)))));
        std::vector<float> u(n); for (int k = 0; k < n; k++) { const float q = std::clamp((T.t - (T.forward ? k : n - 1 - k) * kCodexApart) / one, 0.f, 1.f); u[k] = T.forward ? q : 1 - q; }
        std::vector<int> order; for (int k = n - 1; k >= 0; k--) if (u[k] < 0.5f) order.push_back(k); for (int k = 0; k < n; k++) if (u[k] >= 0.5f) order.push_back(k);   // (the pile on the right, its top last; then the one on the left)
        const ImVec2 eye(spine.x, m.P(0, 494).y); const float far_ = 3000 * s;
        for (int k : order) {
            const CodexBend b = codexBend(u[k], W, T.forward); auto put = [&](float x, float y, float z) { const float f = far_ / (far_ - z); return ImVec2(eye.x + x * f, eye.y + (spine.y + y - eye.y) * f); };
            float fx[kCodexStrips + 1]; for (int i = 0; i <= kCodexStrips; i++) fx[i] = put(b.x[i], 0, b.z[i]).x;
            for (bool right : { true, false }) {   // its front (the page before), its back (the page after)
                bool any = false; for (int i = 0; i < kCodexStrips; i++) any |= (fx[i + 1] > fx[i]) == right; if (!any) continue; page(t, right ? T.p[k] : T.p[k + 1], right);
                bendOver(dl, t, W, right, [&](int i, float x, float y) { const float d = (right ? x : W - x) - i * W / kCodexStrips; return put(b.x[i] + std::cos(b.a[i]) * d, y, b.z[i] + std::sin(b.a[i]) * d); }, [&](int i) { if ((fx[i + 1] > fx[i]) != right) return -1.f; const float q = std::sin(b.a[i]); return 1 - (right ? std::min(0.55f, 0.5f * q + 0.1f * std::min(1.f, b.a[i] * 10)) : 0.42f * q); });
            }
        }
        if (T.t >= all) T = CodexTurning{};
    }

// ---------------------------------------------------------------- a sign: what is written on it, big, while the game goes on
void App::SignStep(double dt) {
        if (signId) {   // walked away, attacked, gone: closed
            const WorldObject* o = nullptr; for (const WorldObject& q : objects) if (q.id == signId) o = &q; bool shut = !o || !playMode || menuOn || play.dead() || talk.on || SceneOn() || zoneRun.stage || HeroInFight(); if (o && !shut) { V3 d = o->pos - player.feet; shut = length(d) > 3; } if (shut) signId = 0; else signText = o->use.says;
        }
        signT = (float)std::clamp(signT + (signId ? dt : -dt) * 7, 0.0, 1.0);
    }
void App::SignDraw(ImDrawList* dl) {
        if (signT <= 0.01f || signText.empty()) return; const float s = rh / 1080.f, A = signT, w = 900 * s, h = 330 * s, x = std::round(vx + (rw - w) * 0.5f), y = std::round(vy + (642 + 24 * (1 - A)) * s); const ImU32 tint = col(0xFFFFFF, A);
        IronPic(dl, "sign", ImVec2(x + 9 * s, y + 12 * s), ImVec2(x + w + 9 * s, y + h + 12 * s), IM_COL32(0, 0, 0, (int)(130 * A))); IronPic(dl, "sign", ImVec2(x, y), ImVec2(x + w, y + h), tint);
        for (float z = 42; z >= 22; z -= 4) {   // (as big as there is room for)
            const std::vector<std::string> ls = UiWrap(signText, z * s, 744 * s); const float lh = z * 1.3f; if (lh * ls.size() > 252 && z > 26) continue; float ty = y + h * 0.5f - (ls.size() - 1) * lh * 0.5f * s;
            for (const std::string& l : ls) { SpacedText(dl, z * s, ImVec2(x + w * 0.5f, ty - 3 * s), col(0x1A0F06, A), l.c_str(), 0); SpacedText(dl, z * s, ImVec2(x + w * 0.5f, ty), col(0xE8D6B0, A), l.c_str(), 0); ty += lh * s; } break;   // (cut into the wood: a dark upper edge)
        }
    }
