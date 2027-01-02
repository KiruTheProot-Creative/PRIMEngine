// app_hangar.cpp : part of App (app.h) - the mech game's menu (E1, Lorey's E1-menu-v2 and E1-workshop-v1): splash, title, main menu, the
// sandbox with the mech under the tubes (which mech, paint), the workshop (weapons, ammunition, heat sinks, three loadouts), and the dark
// that is the loading screen. A dark room and fluorescent light: everything is text, what he is on is lit, what can't be used stays dark.
// The fonts, sounds and paint masks are the project's (fonts, sounds/menu, ui/masks). What it does without a window: src/game/hangar.cpp.
#include "app.h"
#include "uikit.h"

static const ImU32 kLit = IM_COL32(241, 248, 244, 255), kText = IM_COL32(169, 182, 175, 255), kQuiet = IM_COL32(127, 139, 133, 255), kDead = IM_COL32(74, 83, 78, 255), kLine = IM_COL32(205, 226, 215, 51), kField = IM_COL32(219, 231, 224, 255), kFieldOn = IM_COL32(247, 255, 251, 255), kOnField = IM_COL32(11, 15, 13, 255), kAmber = IM_COL32(227, 176, 99, 255), kBlack = IM_COL32(5, 7, 6, 255);
static const ImU32 kAmmo = IM_COL32(255, 164, 82, 255), kSink = IM_COL32(92, 190, 250, 255);
static const uint32_t kReady[10] = { 0x266605, 0x084d1c, 0x6b7a33, 0xa8842a, 0x8c3f16, 0x7a1717, 0x2b4a6e, 0x4a4d54, 0xc9c6ba, 0x141518 };
static ImU32 faded(ImU32 c, float a) { return (c & 0x00ffffff) | ((ImU32)(((c >> 24) & 255) * std::clamp(a, 0.f, 1.f)) << 24); }
static ImU32 rgb(uint32_t c, float a = 1) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(255 * a)); }
static void PixelCb(const ImDrawList*, const ImDrawCmd*) { g_app->ctx->PSSetSamplers(0, 1, g_app->sampBlocks.GetAddressOf()); }   // (the small mechs: every pixel sharp)
static float lin(float c) { return std::pow(std::max(c, 0.f), 2.2f); }

// ---------------------------------------------------------------- opening, closing, what he chose
bool App::HgOpen() {
        if (!hg.enabled || mechBook.mechs.empty() || projectDir.empty() || !meshModels.count(mechBook.played()->model)) return false;
        HangarApp& h = hg; h.choice = HangarChoice{}; { std::string t; if (vfsRead(SavesRoot() + "/hangar.txt", t)) h.choice.read(t); } if (const int off = h.choice.tidy(mechBook)) LogI("The workshop: " + std::to_string(off) + " things that no longer fit came off saved loadouts"); h.thumbs.clear(); h.thumbsDone = false; h.masks.clear(); h.painted.clear(); h.paintedOrder.clear(); h.tried = false; h.sounds.clear(); h.answers.clear(); h.ask.clear(); h.note.clear(); h.dragId.clear();
        h.on = titleOn = true; showSettings = false; h.solid = false; h.cam = HangarCamera{}; h.lights = HangarLights{}; h.doors = HangarDoors{}; h.deploying = h.deployed = h.doorsOpening = false; h.time = 0; h.yaw = 0.7; h.vy = h.tilt = 0; h.zoom = 1; h.spinT = h.spinV = 0; h.from = "sandbox"; h.shown.clear(); h.slot = h.paintSel = 0; h.xray = 0;
        { std::vector<std::string> fs1; for (const VfsEntry& e : vfsList(SoundsDir() + "/menu")) if (!e.dir) fs1.push_back("menu/" + e.name); SoundsInBackground(fs1, false); }
        HgShow(h.choice.def(mechBook)->name); static bool seen = false; if (seen && !titleFromEditor) { h.doors.shut = 1; h.doors.open(); HgGo(HgScreen::Title); } else HgGo(HgScreen::Splash); seen = true; return true;
    }
void App::HgClose() { if (!hg.on) return; hg.on = false; hg.answers.clear(); hg.sounds.clear(); hg.dragId.clear(); for (auto& kv : hg.pics) titleOld.push_back(kv.second.lit); hg.pics.clear(); for (auto& kv : hg.thumbs) titleOld.push_back(kv.second); hg.thumbs.clear(); }
void App::HgSave() { std::error_code ec; fs::create_directories(fs::u8path(SavesRoot()), ec); SafeOut f(fs::u8path(SavesRoot() + "/hangar.txt")); f << hg.choice.text(); }
void App::HgSnd(const char* name, float vol, float pitch, float in) { hg.sounds.push_back({ name, vol, pitch, in }); }
void App::HgShow(const std::string& name) {   // this mech stands there now, as he was chosen: as big beside the others as he is in the game
        HangarApp& h = hg; const MechDef* d = mechBook.find(name); if (!d) return; h.shown = name; h.next.clear(); HgWear(*d); h.xray = 0;
        h.rigFor.clear(); if (!MechReady(*d, h.rig, h.clips, h.rigFor)) { h.shown.clear(); return; } h.mech.place({ 0, 0, 0 }, 3.14159265358979); const MeshModel& m = meshModels[d->model]; h.top = (m.hi.y - m.lo.y) * d->scale / 4 + 3; h.body = PrintLine{}; h.slot = 0;
    }
void App::HgWear(const MechDef& d) { const MechDef w = hg.choice.worn(d); hg.def = w; hg.def.scale = 4 * d.scale; hg.def.feetIK = false; }   // (paint, weapons and what is inside, onto the one that stands there)

// ---------------------------------------------------------------- painting
ComPtr<ID3D11ShaderResourceView> App::HgPaintTex(const MeshModel& m, const std::string& mask, const uint32_t c[2]) {   // his picture in these colours (kept: the last few)
        char k[40]; snprintf(k, sizeof k, "|%06x|%06x", c[0], c[1]); const std::string key = m.name + "|" + mask + k; auto it = hg.painted.find(key); if (it != hg.painted.end()) return it->second;
        auto mi = hg.masks.find(mask); if (mi == hg.masks.end()) { std::string b; int w = 0, h = 0; std::vector<uint8_t> px; if (vfsRead(projectDir + "/" + mask, b)) readImageMemory((const uint8_t*)b.data(), b.size(), w, h, px); if (px.empty()) LogW("The paint mask could not be read: " + mask); mi = hg.masks.emplace(mask, std::make_pair(w, std::move(px))).first; }
        ComPtr<ID3D11ShaderResourceView> v; std::vector<uint8_t> px, mk; if (mi->second.first == m.tw) { mk = mi->second.second; fillMaskGaps(m, mk); } if (mi->second.first == m.tw && paintPicture(m.tex, mk, c, px)) { D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)m.tw; d.Height = (UINT)m.th; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; D3D11_SUBRESOURCE_DATA sd{ px.data(), (UINT)m.tw * 4, 0 };
            ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &v); }
        else if (!mi->second.second.empty()) LogW("The paint mask " + mask + " does not fit " + m.name + "'s picture (" + std::to_string(m.tw) + " x " + std::to_string(m.th) + ")");
        hg.painted[key] = v; hg.paintedOrder.push_back(key); if (hg.paintedOrder.size() > 16) { hg.painted.erase(hg.paintedOrder.front()); hg.paintedOrder.erase(hg.paintedOrder.begin()); } return v;
    }
uint32_t App::HgPaintNow(int which) { const MechDef* d = hg.choice.def(mechBook); uint32_t c[2] = { 0, 0 }; if (d) hg.choice.paintOf(*d, c); return c[which & 1]; }

// ---------------------------------------------------------------- going from screen to screen
void App::HgGo(HgScreen s) {
        HangarApp& h = hg; const HgScreen was = h.screen; h.screen = s; h.screenT = 0; h.items.clear(); h.note.clear(); h.dragId.clear(); HgFocus(s == HgScreen::Main ? h.from : s == HgScreen::Sandbox ? (was == HgScreen::Workshop ? std::string("work") : "m:" + h.shown) : s == HgScreen::Credits ? "back" : s == HgScreen::Workshop ? "x:" + std::to_string(h.slot) : "");
        const bool lit = s == HgScreen::Sandbox; if (lit != h.lights.want) { h.lights.set(lit); if (lit) { static const float when[4] = { 0.15f, 0.45f, 0.7f, 0.95f }; for (float w : when) { HgSnd("hull", 0.22f, 1.78f, w); HgSnd("tick", 0.3f, 0.5f, w); } HgSnd("seq", 0.35f, 0.7f); } else if (was == HgScreen::Sandbox) { HgSnd("sub", 0.6f); HgSnd("scan", 0.35f, 0.7f); } }
        if (lit) { h.solid = true; h.body.go((float)h.top, 1.5f); HgSnd("scan", 0.9f); h.yaw = std::remainder(h.yaw, 2 * 3.14159265358979); h.vy = 0; h.settle = true; rgbToHsv(HgPaintNow(h.paintSel), h.hsv); } else if (h.solid) { h.solid = false; h.body.go(-5, 0.5f); HgSnd("scan", 0.6f, 1.25f); }
        if (s == HgScreen::Workshop) { h.yaw = std::remainder(h.yaw, 2 * 3.14159265358979); h.vy = 0; h.settle = true; h.zoom = 1; h.tilt = 0; }
        if (s == HgScreen::Splash) HgSnd("boot", 0.9f); if (s == HgScreen::Warn) HgSnd("open", 0.7f); if (s == HgScreen::Title && was < HgScreen::Title) TitleMusicStart(0);
    }
void App::HgFocus(const std::string& id) { if (hg.focus != id) { hg.focus = id; hg.focusT = 0; } }
void App::HgAsk(const std::string& text, std::vector<std::pair<std::string, std::function<void()>>> a) { hg.ask = text; hg.answers = std::move(a); hg.askFrom = hg.focus; HgFocus("a:" + std::to_string(hg.answers.size() - 1)); HgSnd("open"); }
void App::HgBack() {
        HangarApp& h = hg; if (!h.answers.empty()) { h.answers.clear(); HgFocus(h.askFrom); HgSnd("back"); return; }
        if (h.screen == HgScreen::Workshop) { HgSnd("back"); HgGo(HgScreen::Sandbox); } else if (h.screen == HgScreen::Sandbox || h.screen == HgScreen::Credits) { HgSnd("back"); HgGo(HgScreen::Main); } else if (h.screen == HgScreen::Main) HgDo("quit"); else if (h.screen == HgScreen::Title && !gameOnly) CloseTitle();
    }
void App::HgPickMech(const std::string& name) {
        HangarApp& h = hg; const MechDef* d = mechBook.find(name); if (!d || name == (h.next.empty() ? h.shown : h.next)) { HgSnd("tick"); return; }
        HgSnd("pick"); HgSnd("scan", 0.8f, 1.2f); h.choice.mech = name; HgSave(); h.next = name; h.slot = 0; h.note.clear(); h.body.go(-5, 0.45f); rgbToHsv(HgPaintNow(h.paintSel), h.hsv); if (h.screen == HgScreen::Workshop) HgFocus("x:0");
    }
void App::HgStartGame() {   // (in the dark)
        hg.deploying = true; const HangarDoors d = hg.doors; CloseTitle(); hg.doors = d; StartPlay(); hg.doorsOpening = false; hg.doorT = 0;
    }
void App::HgTryGuns(int only) {   // the guns move, nobody shoots: barrels turn, a cannon plays its clip and pushes him back
        HangarApp& h = hg; bool spin = false; for (int s = 0; s < 2 && s < (int)h.def.sockets.size(); s++) { if (only >= 0 && s != only) continue; const MechGun* g = mechBook.gun(h.def.sockets[s].gun); if (!g) continue; if (!g->cannon()) { spin = true; continue; }
            const std::string side = h.def.sockets[s].left ? "_l" : "_r"; const bool two = g->barrels > 1, full = h.def.sockets[s].full; h.mech.gunClip[s] = !two ? "gun_fire" : full ? "gun_fire_both" : "gun_fire_burst"; h.mech.gunT[s] = 0; h.mech.adds.push_back({ (two && full ? "add_recoil_double" : "add_recoil_heavy") + side, 0 }); if (two && !full) h.mech.adds.push_back({ "add_recoil_heavy" + side, -g->gap }); }
        if (spin) h.spinT = 1.2f; HgSnd("hull", 0.35f, spin ? 1.6f : 0.9f);
    }
// the workshop: into this place (-1: where it fits first)
bool App::HgPutIn(int place, const std::string& what) {
        HangarApp& h = hg; const MechDef* d = h.choice.def(mechBook); if (!d || !h.next.empty()) return false; HangarFit f = h.choice.fitOf(*d); const int S = (int)d->sockets.size(); const bool gun = mechBook.gun(what) != nullptr;
        if (!what.empty() && (place < 0 || (place < S) != gun || (gun && place < S && !mechFits(*mechBook.gun(what), d->sockets[place])))) { const int q = fitFree(*d, mechBook, f, std::max(0, place), what); if (q >= 0) place = q; else if (place < 0 || (place < S) != gun) { bool any = false; if (gun) for (int i = 0; i < S; i++) any |= mechFits(*mechBook.gun(what), d->sockets[i]); std::string why = gun ? (any ? "Both arms are taken." : "No arm of his takes that size.") : "There is no empty slot left."; HgSnd("deny"); h.note = why; h.noteT = 0; return false; } }
        const std::string no = fitPut(*d, mechBook, f, place, what); if (!no.empty()) { HgSnd("deny"); h.note = no; h.noteT = 0; return false; }
        h.choice.setFit(*d, f); HgSave(); HgWear(*d); h.note.clear(); if (what.empty()) HgSnd("hull", 0.5f, 1.3f); else { HgSnd("slam", 0.45f, 1.3f); HgSnd("hull", 0.5f); }
        h.slot = place; if (!what.empty()) { const int q = fitFree(*d, mechBook, f, place + 1, what); if (q >= 0) h.slot = q; } return true;   // (the next empty one is chosen by itself)
    }
void App::HgDo(const std::string& id) {
        HangarApp& h = hg; if (id.empty()) return; for (const HgItem& i : h.items) if (i.id == id && i.dead) { HgSnd("deny"); return; }
        const MechDef* d = h.choice.def(mechBook); auto repaint = [&] { HgSave(); if (d) HgWear(*d); rgbToHsv(HgPaintNow(h.paintSel), h.hsv); };
        if (id.rfind("a:", 0) == 0) { const size_t k = (size_t)std::atoi(id.c_str() + 2); if (k >= h.answers.size()) return; auto f = h.answers[k].second; h.answers.clear(); HgFocus(h.askFrom); HgSnd(f ? "ok" : "back"); if (f) f(); return; }
        if (id == "back") HgBack();
        else if (id == "sandbox") { h.from = id; HgSnd("open"); HgGo(HgScreen::Sandbox); } else if (id == "options") { h.from = id; OpenOptions(); } else if (id == "credits") { h.from = id; HgSnd("open"); HgGo(HgScreen::Credits); } else if (id == "work") { HgSnd("open"); HgGo(HgScreen::Workshop); }
        else if (id == "quit") { h.from = id; HgAsk(gameOnly ? "Quit to desktop?" : "Back to the editor?", { { gameOnly ? "Quit" : "Editor", [this] { if (gameOnly) PostMessageA(hwnd, WM_CLOSE, 0, 0); else CloseTitle(); } }, { "Stay", nullptr } }); }
        else if (id == "deploy") { if (h.doors.any() || !d) return; HgSnd("ok"); HgSnd("sub"); HgSnd("scan", 0.4f, 0.7f); h.choice.mech = d->name; HgSave(); h.doors.close(); h.doorT = 0; h.lights.set(false); }
        else if (id.rfind("m:", 0) == 0) HgPickMech(id.substr(2));
        else if (id.rfind("x:", 0) == 0) { h.slot = std::atoi(id.c_str() + 2); h.note.clear(); HgSnd("tab"); } else if (id.rfind("i:", 0) == 0) HgPutIn(h.slot, id.substr(2));
        else if (d && id.rfind("f:", 0) == 0) { const size_t s = (size_t)(id[2] - '0'); HangarFit f = h.choice.fitOf(*d); if (s < f.full.size()) { f.full[s] = id.back() == '1'; h.choice.setFit(*d, f); HgSave(); HgWear(*d); HgSnd("pick"); HgTryGuns((int)s); } }
        else if (d && id.rfind("l:", 0) == 0) { h.choice.setLoad(*d, std::atoi(id.c_str() + 2)); HgSave(); HgWear(*d); h.note.clear(); HgSnd("tab"); HgSnd("hull", 0.3f, 1.2f); }
        else if (d && id == "wempty") { HangarFit f = h.choice.fitOf(*d); for (std::string& q : f.guns) q.clear(); for (std::string& q : f.items) q.clear(); std::fill(f.full.begin(), f.full.end(), 0); h.choice.setFit(*d, f); HgSave(); HgWear(*d); h.slot = 0; h.note.clear(); HgSnd("hull", 0.6f, 1.3f); }
        else if (d && id == "wstock") { h.choice.setFit(*d, factoryFit(*d)); HgSave(); HgWear(*d); h.note.clear(); HgSnd("slam", 0.45f, 1.3f); HgSnd("hull", 0.5f); }
        else if (id.rfind("p:", 0) == 0) { h.paintSel = std::atoi(id.c_str() + 2); HgSnd("tab"); rgbToHsv(HgPaintNow(h.paintSel), h.hsv); } else if (d && id.rfind("s:", 0) == 0) { h.choice.setPaint(*d, h.paintSel, kReady[std::atoi(id.c_str() + 2) % 10]); HgSnd("pick"); repaint(); } else if (d && id == "swap") { h.choice.swapPaint(*d); HgSnd("pick"); repaint(); } else if (d && id == "factory") { h.choice.factory(*d); HgSnd("pick"); repaint(); }
    }
void App::HgKey(WPARAM k, bool repeat) {
        HangarApp& h = hg; if (h.doors.any() && h.doors.way >= 0) return;
        if (h.screen <= HgScreen::Title && h.answers.empty()) { if (repeat) return; if (k == VK_ESCAPE && !gameOnly) { CloseTitle(); return; } if (h.screen < HgScreen::Title) { h.doors.shut = 1; h.doors.open(); HgGo(HgScreen::Title); } else if (h.doors.shut < 0.5f) { HgSnd("ok"); HgGo(HgScreen::Main); } return; }
        int dx = 0, dy = 0; if (k == VK_UP || k == 'W') dy = -1; else if (k == VK_DOWN || k == 'S') dy = 1; else if (k == VK_LEFT || k == 'A') dx = -1; else if (k == VK_RIGHT || k == 'D') dx = 1;
        if (dx || dy) {
            const MechDef* d = h.choice.def(mechBook); auto take = [&] { h.choice.setPaint(*d, h.paintSel, hsvToRgb(h.hsv)); HgWear(*d); h.picking = true; };
            if (d && h.focus == "sv") { const float s = h.hsv[1] + dx * 0.05f, v = h.hsv[2] - dy * 0.06f; if (s > -0.049f && s < 1.049f && v > -0.059f && v < 1.059f) { h.hsv[1] = std::clamp(s, 0.f, 1.f); h.hsv[2] = std::clamp(v, 0.f, 1.f); take(); return; } }
            if (d && h.focus == "hue" && dy) { const float q = h.hsv[0] + dy * 0.04f; if (q > -0.039f && q < 1.039f) { h.hsv[0] = std::clamp(q, 0.f, 0.999f); take(); return; } }
            int at = -1; for (size_t i = 0; i < h.items.size(); i++) if (h.items[i].id == h.focus) at = (int)i; const int to = hangarMove(h.items, at, dx, dy); if (to >= 0 && to != at) { HgFocus(h.items[to].id); HgSnd("hover", 0.5f); } return;
        }
        if (repeat) return; const bool free1 = h.answers.empty(), sand = h.screen == HgScreen::Sandbox && free1, work = h.screen == HgScreen::Workshop && free1;
        if (k == VK_SPACE && (sand || work)) HgTryGuns(-1); else if (k == VK_RETURN || k == VK_SPACE) HgDo(h.focus); else if (k == VK_ESCAPE) HgBack();
        else if ((k == 'X' || k == VK_DELETE || k == VK_BACK) && work) HgPutIn(h.focus.rfind("x:", 0) == 0 ? std::atoi(h.focus.c_str() + 2) : h.slot, "");
        else if ((k == 'Q' || k == 'E') && (sand || work) && mechBook.mechs.size() > 1) { int at = 0; const int n = (int)mechBook.mechs.size(); const std::string now = h.next.empty() ? h.shown : h.next; for (int i = 0; i < n; i++) if (mechBook.mechs[i].name == now) at = i; HgPickMech(mechBook.mechs[(at + (k == 'E' ? 1 : n - 1)) % n].name); }
    }

// ---------------------------------------------------------------- what can be pressed, and where (1920 x 1080, as on Lorey's pictures)
namespace {
float WorkRowH(const MechBook& b) { return std::min(57.f, (868 - 289 - 3 * 32 - 51.f) / std::max<size_t>(1, b.guns.size() + b.items.size())); }   // how high a line of the list on the right is: lower when there is a lot
struct WorkRow { int kind = 0; std::string text, right; float x = 0, y = 0; int place = -1; };   // the workshop's two columns. kind: 0 a heading, 1 a place, 2 "nothing fits yet", 3 how it fires
std::vector<WorkRow> WorkRows(const MechDef& d, const MechBook& b, const HangarFit& f) {
    std::vector<WorkRow> o; auto name = [](std::string s) { if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]); return s; };
    for (int col = 0; col < 2; col++) { const bool left = col == 1; const float x = left ? 1026.f : 120.f; float y = 156;
        for (size_t s = 0; s < d.sockets.size(); s++) { const MechSocket& k = d.sockets[s]; if (k.kind != "arm" || k.left != left) continue; o.push_back({ 0, left ? "Left arm" : "Right arm", name(mechSizeName(k.size)), x, y, -1 }); o.push_back({ 1, "", "", x, y + 33, (int)s }); y += 75; const MechGun* g = b.gun(f.guns[s]); if (g && g->twoShots()) { o.push_back({ 3, "", "", x, y + 6, (int)s }); y += 74; } y += 24; }
        if (left) for (const char* kind : { "shoulder", "chest" }) { int n = 0; for (const MechSocket& k : d.sockets) n += k.kind == kind; const bool sh = kind[0] == 's'; if (!n && sh) continue; o.push_back({ 2, sh ? "Shoulders" : "Sockets", "", x, y, -1 }); o.push_back({ 2, n ? std::to_string(n) + ", nothing fits yet" : "He has none.", "", x, y + 33, -2 }); y += 93; }
        std::string zone = "-"; const int S = (int)d.sockets.size(); for (size_t i = 0; i < d.slots.size(); i++) { const MechSlot& q = d.slots[i]; if ((q.zone.rfind("Left", 0) == 0) != left) continue; if (q.zone != zone) { if (zone != "-") y += 24; zone = q.zone; o.push_back({ 0, q.zone, "", x, y, -1 }); y += 33; } o.push_back({ 1, "", "", x, y, S + (int)i }); y += 42; } }
    return o;
}
}
void App::HgItems(bool under) {   // under: what lies behind the question
        HangarApp& h = hg; h.items.clear(); auto add = [&](const std::string& id, float x, float y, float w, float hh, bool dead = false) { h.items.push_back({ id, x, y, w, hh, dead }); };
        if (!h.answers.empty() && !under) { const float w = (760 - 33.f * (h.answers.size() - 1)) / h.answers.size(); for (size_t i = 0; i < h.answers.size(); i++) add("a:" + std::to_string(i), 580 + i * (w + 33), 529, w, 64); return; }
        if (h.screen == HgScreen::Main) { const char* n[6] = { "campaign", "online", "sandbox", "options", "credits", "quit" }; for (int i = 0; i < 6; i++) add(n[i], 150, 498 + 72.f * i, 700, 72, i < 2); }
        const MechDef* d = h.choice.def(mechBook);
        if (h.screen == HgScreen::Credits) add("back", 372, 71, 80, 54); if (h.screen == HgScreen::Sandbox) add("back", 388, 71, 76, 54);
        if (h.screen == HgScreen::Workshop && d) {
            add("back", h.backX, 71, 76, 54); const HangarFit f = h.choice.fitOf(*d); for (const WorkRow& r : WorkRows(*d, mechBook, f)) { if (r.kind == 1) add("x:" + std::to_string(r.place), r.x - 8, r.y, 374, 42); else if (r.kind == 3) { add("f:" + std::to_string(r.place) + ":0", r.x + 89, r.y, 74, 38); add("f:" + std::to_string(r.place) + ":1", r.x + 172, r.y, 60, 38); } }
            for (int i = 0; i < 3; i++) add("l:" + std::to_string(i), 1476 + 78.f * i, 192, 48, 45); const float rh1 = WorkRowH(mechBook); float y = 289; for (int size = 0; size < 3; size++) { y += 32; for (const MechGun& g : mechBook.guns) if (mechSize(g.size) == size) { add("i:" + g.name, 1468, y, 340, rh1); y += rh1; } } y += 51; for (const MechItem& i : mechBook.items) { add("i:" + i.name, 1468, y, 340, rh1); y += rh1; }
            add("wempty", 1468, 883, 154, 45); add("wstock", 1647, 883, 154, 45); return; }
        if (h.screen != HgScreen::Sandbox) return;
        const int n = (int)mechBook.mechs.size(); int sel = 0; for (int i = 0; i < n; i++) if (d && mechBook.mechs[i].name == d->name) sel = i; const int first = std::clamp(sel - 1, 0, std::max(0, n - 3)); for (int i = 0; i < 3 && first + i < n; i++) add("m:" + mechBook.mechs[first + i].name, 120, 213 + 111.f * i, 390, 99);
        add("work", 112, 885, 398, 63); if (d && (d->paint[0] || d->paint[1])) { for (int i = 0; i < 2; i++) add("p:" + std::to_string(i), 1384 + 221.f * i, 407, 196, 45); add("sv", 1392, 461, 360, 141); add("hue", 1767, 461, 33, 141); for (int i = 0; i < 10; i++) add("s:" + std::to_string(i), 1386 + 42.35f * i, 611, 39, 39); add("swap", 1384, 653, 196, 45); add("factory", 1605, 653, 196, 45); } add("deploy", 818, 851, 284, 97);
    }

// ---------------------------------------------------------------- every frame
void App::HgStep(float dt) {
        HangarApp& h = hg; h.time += dt; h.screenT += dt; h.focusT += dt; h.noteT += dt; h.lights.step(dt, settings.flashes > 0.5f); h.cam.step(h.screen, optOn, h.top - 3, h.tilt, h.zoom, dt); const bool still = h.screen == HgScreen::Sandbox || h.screen == HgScreen::Workshop;
        if (!h.dragging) { h.yaw += h.vy * dt; h.vy *= std::exp(-dt * 2.2); if (!still) h.yaw += dt * 0.11; else if (h.settle) { h.yaw += (0.14 - h.yaw) * (1 - std::exp(-dt * 2.6)); } }
        if (pad.connected && still && !optOn) { float x, y; padStick(pad.rx, pad.ry, settings.padDeadzone, x, y); if (x != 0) { h.vy = -x * 3; h.settle = false; } if (y != 0) h.tilt = std::clamp(h.tilt + y * 30 * dt, -9.0, 26.0); const bool rt = pad.down(PadButton::RightTrigger), px = pad.down(PadButton::West); if (rt && !h.padRT) HgTryGuns(-1); if (px && !h.padX && h.screen == HgScreen::Workshop) HgKey('X', false); h.padRT = rt; h.padX = px; }
        if (h.shown.empty()) return;
        h.xray = h.next.empty() ? std::min(1.f, h.xray + dt * 2.2f) : std::max(0.f, h.xray - dt * 3);
        if (h.body.step(dt) && !h.next.empty()) { HgShow(std::string(h.next)); if (h.solid) { h.body.go((float)h.top, 1.3f); HgSnd("hull", 0.5f, 1, 0.5f); HgSnd("settle", 0.8f, 1, 1.3f); } if (h.rig.m && h.rig.m->findClip("mech_power_on") >= 0) h.mech.powerOn(0); }
        // he himself: standing, or starting up; his guns' barrels
        MechOrders o; h.mech.feet = { 0, 0, 0 }; h.mech.heading = 3.14159265358979 - h.yaw; h.mech.step(h.def, h.rig, h.clips, mechBook, o, dt, [](V3 at, V3& v, bool& g) { g = true; v = { 0, 0, 0 }; return at; }, [](double, double, double, double& y, V3& n) { y = 0; n = { 0, 1, 0 }; return true; }); h.mech.feet = { 0, 0, 0 };
        h.spinT = std::max(0.f, h.spinT - dt); h.spinV += ((h.spinT > 0 ? 917.f : 0.f) - h.spinV) * (1 - std::exp(-dt * (h.spinT > 0 ? 4.f : 1.6f))); for (int s = 0; s < 2; s++) { h.mech.barrel[s] = std::fmod(h.mech.barrel[s] + h.spinV * dt, 360.f); }
        MechPose(h.mech, h.def, h.rig, h.pic);
    }
bool App::HgPlaceAt(int place, V3& at) const {   // where a socket or a slot sits on him now
        const HangarApp& h = hg; if (!h.rig.m) return false; const int S = (int)h.def.sockets.size(); if (place < 0 || place >= S + (int)h.def.slots.size()) return false; int bone = -1; V3 p; if (place < S) { if (place >= (int)h.rig.socket.size() || (bone = h.rig.socket[place]) < 0) return false; p = h.rig.m->jointRest(bone) + h.def.sockets[place].off; } else { const MechSlot& q = h.def.slots[place - S]; for (size_t i = 0; i < h.rig.m->parts.size(); i++) if (h.rig.m->parts[i].name == q.bone) bone = (int)i; if (bone < 0) return false; p = q.at; }
        at = h.mech.point(h.def, h.rig, bone, p); return true;
    }
void App::HgFrame(float dt) {
        HangarApp& h = hg; dt = std::min(dt, 0.05f); HgStep(dt); h.doors.step(dt);
        if (h.doors.shut >= 1 && h.doors.way == 0 && h.screen == HgScreen::Sandbox) { h.doorT += dt; if (titleVoice) titleVoice->SetVolume(CatVolume(SND_MUSIC) * std::max(0.f, 1 - h.doorT * 2)); if (h.doorT > 0.5f) { HgDoorsDraw(ImGui::GetForegroundDrawList()); HgStartGame(); return; } }
        if (h.screen == HgScreen::Splash && h.screenT > 2.7f) HgGo(HgScreen::Warn); else if (h.screen == HgScreen::Warn && h.screenT > 3.6f) HgKey(VK_RETURN, false);
        for (size_t i = 0; i < h.sounds.size();) { HgSound& s = h.sounds[i]; s.in -= dt; if (s.in > 0) { i++; continue; } SoundUse u; u.file = "menu/" + s.name + ".wav"; u.pitch = s.pitch; u.pitchVar = 0; if (vfsExists(SoundsDir() + "/" + u.file)) PlaySoundIn(SND_MENUS, u, s.vol); h.sounds.erase(h.sounds.begin() + i); }
        HgItems();
        // the mouse: on a button it picks it, beside them it turns him; in the workshop things can be dragged into their place
        ImGuiIO& io = ImGui::GetIO(); uik::MenuSpace m; m.s = std::min(io.DisplaySize.x / 1920, io.DisplaySize.y / 1080); m.ox = (io.DisplaySize.x - 1920 * m.s) / 2; m.oy = (io.DisplaySize.y - 1080 * m.s) / 2; const ImVec2 p = m.Inv(io.MousePos); h.mx = p.x; h.my = p.y; const bool free1 = !optOn && !io.WantCaptureMouse && !(h.doors.any() && h.doors.way >= 0), still = h.screen == HgScreen::Sandbox || h.screen == HgScreen::Workshop;
        if (free1) {
            const int at = hangarAt(h.items, p.x, p.y); const MechDef* d = h.choice.def(mechBook); if (at >= 0 && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) && h.focus != h.items[at].id && !h.dragging && h.dragId.empty()) { HgFocus(h.items[at].id); HgSnd("hover", 0.5f); }
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { if (h.screen <= HgScreen::Title) { HgKey(VK_RETURN, false); return; }
                if (at >= 0) { HgFocus(h.items[at].id); if (h.focus == "sv" || h.focus == "hue") HgSnd("tick"); else if (h.screen == HgScreen::Workshop && (h.focus.rfind("x:", 0) == 0 || h.focus.rfind("i:", 0) == 0)) { h.dragId = h.focus; h.pressX = p.x; h.pressY = p.y; h.dragFar = false; } else { const std::string id = h.focus; HgDo(id); if (!h.on) return; } } else if (h.answers.empty() && still) { h.dragging = true; h.settle = false; } }
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && at >= 0 && h.items[at].id.rfind("x:", 0) == 0) HgPutIn(std::atoi(h.items[at].id.c_str() + 2), "");
            if (!h.dragId.empty()) {
                if (std::hypot(p.x - h.pressX, p.y - h.pressY) > 9) h.dragFar = true;
                if (!io.MouseDown[0]) { const std::string id = h.dragId; h.dragId.clear(); const int from = id[0] == 'x' ? std::atoi(id.c_str() + 2) : -1, onto = at >= 0 && h.items[at].id.rfind("x:", 0) == 0 ? std::atoi(h.items[at].id.c_str() + 2) : -1;
                    if (!h.dragFar) { HgDo(id); if (!h.on) return; } else if (d && from < 0) { if (onto >= 0) { HangarFit f = h.choice.fitOf(*d); const std::string no = fitPut(*d, mechBook, f, onto, id.substr(2)); if (no.empty()) HgPutIn(onto, id.substr(2)); else { HgSnd("deny"); h.note = no; h.noteT = 0; } } }
                    else if (d && onto >= 0 && onto != from) { HangarFit f = h.choice.fitOf(*d); const std::string no = fitSwap(*d, mechBook, f, from, onto); if (no.empty()) { h.choice.setFit(*d, f); HgSave(); HgWear(*d); h.slot = onto; h.note.clear(); HgSnd("slam", 0.45f, 1.3f); HgSnd("hull", 0.5f); } else { HgSnd("deny"); h.note = no; h.noteT = 0; } } else if (d && onto < 0) HgPutIn(from, ""); } }
            if (io.MouseDown[0] && !h.dragging && d && h.screen == HgScreen::Sandbox && (h.focus == "sv" || h.focus == "hue")) {
                if (h.focus == "sv" && (h.picking || (at >= 0 && h.items[at].id == "sv"))) { h.picking = true; h.hsv[1] = std::clamp((p.x - 1392) / 360, 0.f, 1.f); h.hsv[2] = std::clamp(1 - (p.y - 461) / 141, 0.f, 1.f); } else if (h.focus == "hue" && (h.picking || (at >= 0 && h.items[at].id == "hue"))) { h.picking = true; h.hsv[0] = std::clamp((p.y - 461) / 141, 0.f, 0.999f); if (h.hsv[1] < 0.05f) h.hsv[1] = 0.6f; if (h.hsv[2] < 0.05f) h.hsv[2] = 0.4f; }
                if (h.picking) { h.choice.setPaint(*d, h.paintSel, hsvToRgb(h.hsv)); HgWear(*d); } }
            if (h.dragging) { h.yaw += io.MouseDelta.x * 0.008; h.vy = io.MouseDelta.x * 0.4; h.tilt = std::clamp(h.tilt + io.MouseDelta.y * 0.12, -9.0, 26.0); } if (io.MouseWheel != 0 && still) h.zoom = std::clamp(h.zoom * std::exp(-io.MouseWheel * 0.1), 0.55, 1.25);
        }
        if (!io.MouseDown[0]) { h.dragging = false; h.dragId.clear(); if (h.picking) { h.picking = false; HgSave(); } }
        HgItems(); HgDraw(ImGui::GetBackgroundDrawList()); if (h.doors.any()) HgDoorsDraw(ImGui::GetForegroundDrawList());
    }
void App::HgDoorsPlay(float dt) {   // the game in the dark: it waits until it is loaded, then fades in
        HangarApp& h = hg; if (h.on || !h.deployed || !h.doors.any()) return; if (!playMode) { h.doors = HangarDoors{}; return; } h.doorT += dt;
        if (!loadingOn && !h.doorsOpening && h.doorT > 0.3f) { h.doorsOpening = true; h.doors.open(); }
        h.doors.step(std::min(dt, 0.05f)); if (h.doors.any()) HgDoorsDraw(ImGui::GetForegroundDrawList());
    }

// ---------------------------------------------------------------- drawing it
void App::HgFontStep() {   // (between frames)
        HangarApp& h = hg; if (h.fontTried || !h.on) return; h.fontTried = true; const char* f[3] = { "ArchivoExpanded-Light.ttf", "Archivo-Regular.ttf", "Archivo-Medium.ttf" };
        for (int i = 0; i < 3; i++) { std::string d; if (!vfsRead(projectDir + "/fonts/" + f[i], d) || d.empty()) continue; void* mem = IM_ALLOC(d.size()); std::memcpy(mem, d.data(), d.size()); h.font[i] = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(mem, (int)d.size(), 24.f); }
    }
const App::HgPic& App::HgPicture(const std::string& name) {   // floor, wall, white: made here
        auto it = hg.pics.find(name); if (it != hg.pics.end()) return it->second; HgPic& o = hg.pics[name]; int w = 0, h = 0; const std::vector<uint8_t> px = hangarPlainPic(name == "floor" ? HgFloor : name == "wall" ? HgWall : HgWhite, w, h); o.w = w; o.h = h;
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.ArraySize = 1; d.SampleDesc.Count = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS; ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &t))) { ctx->UpdateSubresource(t.Get(), 0, nullptr, px.data(), (UINT)w * 4, 0); dev->CreateShaderResourceView(t.Get(), nullptr, &o.lit); if (o.lit) ctx->GenerateMips(o.lit.Get()); } return o;
    }

namespace {
// the pen: Lorey's measures (1920 x 1080), fitted into the window; L, R: the window's own left and right edge in them
struct Pen {
    ImDrawList* dl; uik::MenuSpace m; App* a; float L = 0, R = 1920, T = 0, B = 1080, A = 1;
    Pen(ImDrawList* d, App* app) : dl(d), a(app) { const ImVec2 D = ImGui::GetIO().DisplaySize; m.s = std::min(D.x / 1920, D.y / 1080); m.ox = (D.x - 1920 * m.s) / 2; m.oy = (D.y - 1080 * m.s) / 2; const ImVec2 q = m.Inv(ImVec2(0, 0)), e = m.Inv(D); L = q.x; T = q.y; R = e.x; B = e.y; }
    ImFont* font(int k) const { return a->hg.font[k] ? a->hg.font[k] : a->hg.font[1] ? a->hg.font[1] : a->fontBody ? a->fontBody : ImGui::GetFont(); }   // 0 light and wide, 1 plain, 2 on a bright field
    float high(float css) const { return css * 1.088f * m.s; }   // (the font's own line height to the size on the pictures)
    float wide(int k, float css, const std::string& s) const { return font(k)->CalcTextSizeA(high(css), FLT_MAX, 0, s.c_str()).x / m.s; }
    // y: the middle of the line; align 0 left, 0.5 middle, 1 right; glow: light shines round it
    void text(int k, float css, float x, float y, ImU32 c, const std::string& s, float align = 0, bool glow = false) const {
        const float h = high(css); ImVec2 p = m.P(x - wide(k, css, s) * align, y); p.x = std::round(p.x); p.y = std::round(p.y - h * 0.5f); ImFont* f = font(k); if (glow) for (int i = 0; i < 16; i++) { const float an = i * 0.3927f * 2 + (i > 7 ? 0.39f : 0), r = (i < 8 ? 3.f : 8.f) * m.s; dl->AddText(f, h, ImVec2(p.x + std::cos(an) * r, p.y + std::sin(an) * r), faded(IM_COL32(205, 240, 222, i < 8 ? 14 : 8), A), s.c_str()); } dl->AddText(f, h, p, faded(c, A), s.c_str()); }
    void box(float x, float y, float w, float h, ImU32 c) const { dl->AddRectFilled(m.P(x, y), m.P(x + w, y + h), faded(c, A)); }
    void cell(float x, float y, float w, float h, ImU32 c) const { const ImVec2 a0 = m.P(x, y), b0 = m.P(x + w, y + h); dl->AddRectFilled(ImVec2(std::round(a0.x), std::round(a0.y)), ImVec2(std::round(b0.x), std::round(b0.y)), faded(c, A)); }   // (beside others like it: no gaps)
    void rule(float x, float y, float w, ImU32 c, float t = 1) const { const ImVec2 q = m.P(x, y); const float y0 = std::round(q.y), th = std::max(1.f, std::round(t * m.s)); dl->AddRectFilled(ImVec2(q.x, y0), ImVec2(q.x + w * m.s, y0 + th), faded(c, A)); }
    void sharp(bool on) const { dl->AddCallback(on ? PixelCb : ImDrawCallback_ResetRenderState, nullptr); }
    void frame(float x, float y, float w, float h, ImU32 c) const { dl->AddRect(m.P(x, y), m.P(x + w, y + h), faded(c, A), 0, 0, std::max(1.f, m.s)); }
    void shine(float x, float y, float w, float h, float k) const { for (int i = 1; i <= 6; i++) { const float r = i * 4.f; dl->AddRectFilled(m.P(x - r, y - r), m.P(x + w + r, y + h + r), faded(IM_COL32(205, 240, 222, 15), A * k), r * m.s); } }
    // the light tube beside what he is on: it flickers on (t: seconds since)
    void tube(float x, float y, float h, float t, float w = 5) const { const float q = a->settings.flashes > 0.5f ? (t < 0.05f ? 0.9f : t < 0.11f ? 0.1f : t < 0.18f ? 0.8f : t < 0.25f ? 0.2f : 1.f) : 1; shine(x, y - h / 2, w, h, q); box(x, y - h / 2, w, h, faded(kLit, 0.25f + 0.75f * q)); }
    void field(float x, float y, float w, float h, bool on) const { if (on) shine(x, y, w, h, 1); box(x, y, w, h, on ? kFieldOn : kField); }
    void dot(float x, float y, float r, ImU32 c, bool on) const { if (on) dl->AddCircleFilled(m.P(x, y), (r + 3) * m.s, faded(kLit, A), 32); dl->AddCircleFilled(m.P(x, y), r * m.s, faded(c, A), 32); if (!on) dl->AddCircle(m.P(x, y), r * m.s, faded(IM_COL32(205, 226, 215, 90), A), 32, std::max(1.f, m.s)); }
    void over() const { if (a->settings.flashes > 0.5f) { const float y = std::fmod(a->hg.time / 9, 1.f) * (B - T + 260) + T - 260; const ImU32 c = IM_COL32(205, 240, 222, 7), n = IM_COL32(205, 240, 222, 0); dl->AddRectFilledMultiColor(m.P(L, y), m.P(R, y + 130), n, n, c, c); dl->AddRectFilledMultiColor(m.P(L, y + 130), m.P(R, y + 260), c, c, n, n); } const float H = ImGui::GetIO().DisplaySize.y, W = ImGui::GetIO().DisplaySize.x, st = std::max(2.f, std::round(3 * m.s)); for (float y = 0; y < H; y += st) dl->AddRectFilled(ImVec2(0, y), ImVec2(W, y + 1), IM_COL32(0, 0, 0, 33)); }   // (an old screen: dark lines, a soft band rolling down)
};
std::string MinSec(float t) { char b[40]; const int s = (int)std::lround(t); if (s >= 60) snprintf(b, sizeof b, "%d min %d s", s / 60, s % 60); else snprintf(b, sizeof b, "%d s", s); return b; }
std::string Tons(float t) { char b[24]; snprintf(b, sizeof b, std::fabs(t - std::round(t)) < 0.05f ? "%.0f" : "%.1f", t); return b; }
}
// ---------------------------------------------------------------- the Options menu in this look (app_options.cpp draws with these while the menu is open)
void App::HgOptField(ImDrawList* dl, ImVec2 a, ImVec2 b, int kind, const char* label, float size, float s, float A) {   // kind: 0 text, 1 the focus is on it, 2 chosen (a light line under it), 4 a bright field (Apply)
        if (kind == 3) return; if (kind == 4) { dl->AddRectFilled(a, b, faded(kField, A)); SpacedText(dl, size * 1.2f, ImVec2((a.x + b.x) / 2, (a.y + b.y) / 2), faded(kOnField, A), label ? label : "", 0); return; }
        const float t = std::max(1.f, std::round(3 * s)); if (kind == 2) { for (int i = 1; i < 5; i++) dl->AddRectFilled(ImVec2(a.x - i * 3 * s, b.y - t - i * 3 * s), ImVec2(b.x + i * 3 * s, b.y + i * 3 * s), faded(IM_COL32(205, 240, 222, 14), A), i * 3 * s); dl->AddRectFilled(ImVec2(a.x, b.y - t), b, faded(kLit, A)); } else dl->AddRectFilled(ImVec2(a.x, b.y - 1), b, faded(kind == 1 ? kLit : kLine, A));
        if (label && *label) SpacedText(dl, size * 1.2f, ImVec2((a.x + b.x) / 2, (a.y + b.y) / 2), faded(kind == 2 ? kLit : kQuiet, A), label, 0);
    }
float App::HgOptHint(ImDrawList* dl, ImVec2 at, const std::string& key, const std::string& what, float s, float A) {
        const float kw = SpacedWidth(25 * s, key.c_str(), 0); SpacedText(dl, 25 * s, at, faded(kText, A), key.c_str(), 0, 0); SpacedText(dl, 25 * s, ImVec2(at.x + kw + 12 * s, at.y), faded(kQuiet, A), what.c_str(), 0, 0); return kw + 12 * s + SpacedWidth(25 * s, what.c_str(), 0);
    }
void App::HgOptBack(ImDrawList* dl, float A) { Pen p(dl, this); p.A = A; dl->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, faded(IM_COL32(5, 7, 6, 176), A)); p.text(0, 48, 120, 90, kLit, "Options", 0, true); p.over(); }

void App::HgDraw(ImDrawList* dl) {
        HangarApp& h = hg; Pen p(dl, this); auto item = [&](const std::string& id) -> const HgItem* { for (const HgItem& i : h.items) if (i.id == id) return &i; return nullptr; }; auto foc = [&](const std::string& id) { return h.focus == id || (!h.answers.empty() && h.askFrom == id); };
        if (optOn) return;   // (Options lie over the room)
        if (!h.answers.empty()) HgItems(true); p.A = std::min(1.f, h.screenT / 0.25f); const MechDef* d = h.choice.def(mechBook); const MechDef* seen = mechBook.find(h.shown); const bool pd = padLast && pad.connected; const ImVec2 all = ImGui::GetIO().DisplaySize;
        if (h.screen == HgScreen::Splash) {   // the name comes on like an old tube
            dl->AddRectFilled(ImVec2(0, 0), all, kBlack); const float t = h.screenT, out = std::clamp((2.7f - t) / 0.3f, 0.f, 1.f), on = settings.flashes > 0.5f && t < 0.9f ? (t < 0.15f ? 0.f : std::fmod(t * 7.3f, 1.f) < 0.3f + t * 0.7f ? 0.35f + t * 0.6f : 0.08f) : std::min(1.f, t / 0.9f); p.A = on * out; p.text(0, 132, 960, 504, kLit, "KIRU", 0.5f, true); p.A = std::clamp((t - 0.9f) / 0.4f, 0.f, 1.f) * out; p.text(1, 32, 960, 597, kQuiet, "presents", 0.5f); p.over(); return; }
        if (h.screen == HgScreen::Warn) { dl->AddRectFilled(ImVec2(0, 0), all, kBlack); p.text(1, 36, 960, 432, kText, "This game has flashing lights.", 0.5f); p.text(1, 36, 960, 486, kText, "They can be turned down in Options: Flashes.", 0.5f); p.text(1, 36, 960, 570, kQuiet, "Best with headphones.", 0.5f); p.over(); return; }
        auto logo = [&](float css, float y) { p.text(0, css, 150, y, kLit, "E1", 0, true); };   // (a placeholder until the game has its name)
        if (h.screen == HgScreen::Title) { logo(330, 528); const float a = 0.675f + 0.325f * std::cos(h.time * 2.618f); p.text(1, 32, 162, 729, faded(kText, a), pd ? "Press any button" : "Press any key"); p.over(); return; }
        auto header = [&](const char* t) { p.text(0, 48, 120, 90, kLit, t, 0, true); if (const HgItem* i = item("back")) { const bool f = foc("back"); p.text(1, 26, i->x + 8, 98, f ? kLit : kQuiet, "Back", 0, f); if (f) p.rule(i->x + 8, 118, p.wide(1, 26, "Back"), kLit, 3); } };
        std::vector<std::pair<std::string, std::string>> keys;
        if (h.screen == HgScreen::Main) {
            logo(132, 203); const char* name[6] = { "Campaign", "Online", "Sandbox", "Options", "Credits", "Quit" };
            for (int i = 0; i < 6 && i < (int)h.items.size(); i++) { const HgItem& q = h.items[i]; const bool f = foc(q.id); const float y = q.y + 36; if (f) p.tube(114, y, 40, h.focusT); p.text(1, 42, 150, y, q.dead ? kDead : f ? kLit : kText, name[i], 0, f && !q.dead); if (q.dead && f) p.text(1, 24, 150 + p.wide(1, 42, name[i]) + 29, y + 6, kQuiet, "Not built yet"); }
            if (seen) { p.text(1, 32, 1800, 870, kText, seen->name, 1); p.text(1, 24, 1800, 907, kQuiet, seen->kind, 1); } keys = { { pd ? "A" : "Enter", "Select" } };
        }
        if (h.screen == HgScreen::Credits) { header("Credits"); p.text(1, 24, 120, 250, kQuiet, "A game by"); p.text(0, 84, 120, 320, kLit, "KIRU", 0, true); p.text(1, 24, 120, 430, kQuiet, "Typeface"); p.text(1, 30, 120, 470, kText, "Archivo by Omnibus-Type, SIL Open Font License"); keys = { { pd ? "B" : "Esc", "Back" } }; }
        if (h.screen == HgScreen::Sandbox && d) {
            // (the sides a little darker, so the words stand out)
            dl->AddRectFilledMultiColor(ImVec2(0, 0), p.m.P(620, p.B), faded(kBlack, 0.72f * p.A), faded(kBlack, 0), faded(kBlack, 0), faded(kBlack, 0.72f * p.A)); dl->AddRectFilledMultiColor(p.m.P(1300, p.T), all, faded(kBlack, 0), faded(kBlack, 0.72f * p.A), faded(kBlack, 0.72f * p.A), faded(kBlack, 0));
            dl->AddRectFilledMultiColor(p.m.P(p.L, 930), all, faded(kBlack, 0), faded(kBlack, 0), faded(kBlack, 0.92f * p.A), faded(kBlack, 0.92f * p.A));
            header("Sandbox"); p.text(1, 23, 120, 192, kQuiet, "Mech"); float ly = 213; int rows = 0;
            for (const HgItem& i : h.items) {
                const bool f = foc(i.id);
                if (i.id.rfind("m:", 0) == 0) { const MechDef* q = mechBook.find(i.id.substr(2)); if (!q) continue; const bool s = q == d; if (s || f) p.tube(99, i.y + 50, s ? 69 : 40, s ? h.screenT : h.focusT, 4); auto t = h.thumbs.find(q->name); if (t != h.thumbs.end() && t->second) { p.sharp(true); dl->AddImage((ImTextureID)(intptr_t)t->second.Get(), p.m.P(117, i.y + 5), p.m.P(207, i.y + 95), ImVec2(0, 0), ImVec2(1, 1), faded(s ? kLit : faded(kText, 0.55f), p.A)); p.sharp(false); } p.text(1, 34, 225, i.y + 36, s || f ? kLit : kQuiet, q->name, 0, s); p.text(1, 22, 225, i.y + 67, s ? kText : kQuiet, q->kind); ly = i.y + 111; rows++; }
                else if (i.id == "work") { const MechDef w = h.choice.worn(*d); const HangarSums q = fitSums(w, mechBook, factoryFit(w)); if (f) p.tube(99, 903, 27, h.focusT, 4); p.text(1, 28, 120, 903, f ? kLit : kText, "Open the workshop", 0, f); p.text(1, 22, 120, 934, kQuiet, q.most > 0 ? Tons(q.tons) + " of " + Tons(q.most) + " t" : Tons(q.tons) + " t"); }
                else if (i.id.rfind("p:", 0) == 0) { const int k = i.id[2] - '0'; const bool s = h.paintSel == k; if (s) p.tube(i.x - 13, i.y + 22, 24, h.screenT, 4); p.dot(i.x + 21, i.y + 22, 14, rgb(HgPaintNow(k)), false); p.text(1, 28, i.x + 50, i.y + 22, s || f ? kLit : kQuiet, k ? "Second" : "Main", 0, f); }
                else if (i.id.rfind("s:", 0) == 0) p.dot(i.x + 19.5f, i.y + 19.5f, 14, rgb(kReady[std::atoi(i.id.c_str() + 2)]), f);
                else if (i.id == "swap" || i.id == "factory") p.text(1, 24, i.x + 8, i.y + 22, f ? kLit : kQuiet, i.id == "swap" ? "Swap colours" : "Factory paint", 0, f);
                else if (i.id == "sv") { const int X = 48, Y = 20; for (int y = 0; y < Y; y++) for (int x = 0; x < X; x++) { const float q[3] = { h.hsv[0], x / (float)(X - 1), 1 - y / (float)(Y - 1) }; p.cell(i.x + x * i.w / X, i.y + y * i.h / Y, i.w / X, i.h / Y, rgb(hsvToRgb(q))); } p.frame(i.x, i.y, i.w, i.h, f ? kLit : kLine); const float mx = i.x + h.hsv[1] * i.w, my = i.y + (1 - h.hsv[2]) * i.h; for (int q = 0; q < 2; q++) dl->AddRect(p.m.P(mx - 11 - q * 3, my - 11 - q * 3), p.m.P(mx + 11 + q * 3, my + 11 + q * 3), faded(q ? IM_COL32(0, 0, 0, 120) : kLit, p.A), 0, 0, 5 * p.m.s); }
                else if (i.id == "hue") { for (int y = 0; y < 24; y++) { const float q[3] = { y / 24.f, 1, 1 }; p.cell(i.x, i.y + y * i.h / 24, i.w, i.h / 24, rgb(hsvToRgb(q))); } p.frame(i.x, i.y, i.w, i.h, f ? kLit : kLine); const float hy = i.y + h.hsv[0] * i.h; p.box(i.x - 3, hy - 4, i.w + 6, 8, kLit); p.box(i.x + 4, hy - 2, i.w - 8, 4, kBlack); }
                else if (i.id == "deploy") { p.field(i.x, i.y, i.w, i.h, f); p.text(2, 36, 960, 884, kOnField, "Deploy", 0.5f); p.text(2, 23, 960, 919, kOnField, RegionName(), 0.5f); }
            }
            if (rows < 4 && !mechBook.mechs.empty() && item("m:" + mechBook.mechs.back().name)) { p.text(1, 34, 225, ly + 21, kDead, "Empty bay"); p.text(1, 22, 225, ly + 52, kDead, "For your next mech"); }
            // what he can do, out of his own clips (a pixel of a mech of size 4 is 0.28 m)
            p.text(1, 23, 120, 657, kQuiet, "Data"); const float px = (seen ? seen->scale : 4.f) / 4 * 0.28f; auto clip = [&](const char* n, bool turn) { const MechClipInfo* c = h.clips.find(n); return c ? std::fabs(turn ? c->turn : c->speed * px * 3.6f) : 0.f; }; const float val[4] = { (float)(h.top - 3) * 0.28f, clip("mech_walk", false), clip("mech_run", false), clip("mech_turn_l", true) }, most[4] = { 20, 30, 60, 90 }; const char* nm[4] = { "Height", "Walk", "Run", "Turn" }; const char* fm[4] = { "%.1f m", "%.0f km/h", "%.0f km/h", "%.0f\xC2\xB0/s" };
            for (int i = 0; i < 4; i++) { const float y = 696 + 36.f * i; char b[40]; snprintf(b, sizeof b, fm[i], val[i]); p.text(1, 25, 120, y, kText, nm[i]); p.rule(234, y, 152, kLine, 2); p.rule(234, y, 152 * std::clamp(val[i] / most[i], 0.f, 1.f), kLit, 2); p.text(1, 25, 510, y, kText, b, 1); }
            p.text(1, 23, 120, 864, kQuiet, "Weapons and inside"); p.text(1, 23, 1392, 192, kQuiet, "Weapons"); { float y = 226; for (int side = 0; side < 2; side++) for (size_t s = 0; s < d->sockets.size(); s++) if (d->sockets[s].kind == "arm" && d->sockets[s].left == (side == 0)) { const std::string g = h.choice.gunOf(*d, s); p.text(1, 22, 1392, y, kQuiet, side ? "Right arm" : "Left arm"); p.text(1, 27, 1392, y + 31, g.empty() ? kDead : kText, g.empty() ? "No weapon" : g); y += 70; } } if (item("p:0")) p.text(1, 23, 1392, 386, kQuiet, "Paint");
            if (pd) keys = { { "Right stick", "Turn him" }, { "RT", "Try the guns" }, { "LB RB", "Other mech" }, { "B", "Back" } }; else keys = { { "Drag", "Turn him" }, { "Wheel", "Closer" }, { "Space", "Try the guns" }, { "Q E", "Other mech" }, { "Esc", "Back" } };
        }
        if (h.screen == HgScreen::Workshop && d) {
            header("Workshop"); p.text(1, 26, 411, 98, kText, d->name); h.backX = 411 + p.wide(1, 26, d->name) + 34; const HangarFit fit = h.choice.fitOf(*d); const int S = (int)d->sockets.size(); auto named = [&](const std::string& n, ImU32& c) -> std::string { c = kLit; if (n.empty()) return ""; if (const MechGun* g = mechBook.gun(n)) return g->name; if (const MechItem* i = mechBook.item(n)) { c = i->cooling > 0 ? kSink : kAmmo; return i->label.empty() ? i->name : i->label; } return n; };
            auto weight = [&](const std::string& n) { const MechGun* g = mechBook.gun(n); const MechItem* i = mechBook.item(n); return Tons(g ? g->tons : i ? i->tons : 0) + " t"; };
            for (const WorkRow& r : WorkRows(*d, mechBook, fit)) {
                if (r.kind == 0) { p.text(1, 22, r.x, r.y + 15, kText, r.text); if (!r.right.empty()) p.text(1, 22, r.x + 366, r.y + 15, kQuiet, r.right, 1); }
                else if (r.kind == 2) p.text(1, r.place == -2 ? 24 : 22, r.x, r.y + (r.place == -2 ? 18 : 15), kDead, r.text);
                else if (r.kind == 3) { const bool full = fit.full[r.place] != 0; p.text(1, 22, r.x + 22, r.y + 19, kQuiet, "Fires"); for (int k = 0; k < 2; k++) { const std::string id = "f:" + std::to_string(r.place) + ":" + std::to_string(k); const bool s = full == (k == 1), f = foc(id); const float x = r.x + (k ? 180 : 97); const char* t = k ? "Full" : "Burst"; p.text(1, 24, x, r.y + 19, s || f ? kLit : kQuiet, t, 0, f); if (s) p.rule(x, r.y + 35, p.wide(1, 24, t), kLit, 3); } p.text(1, 21, r.x + 22, r.y + 53, kQuiet, full ? "Both barrels at once" : "Lower barrel first, then the upper"); }
                else { const std::string& n = r.place < S ? fit.guns[r.place] : fit.items[r.place - S]; const bool s = h.slot == r.place, f = foc("x:" + std::to_string(r.place)), dragged = h.dragFar && h.dragId == "x:" + std::to_string(r.place); ImU32 c; const std::string t = named(n, c); const float y = r.y + 21; if (s) p.tube(r.x - 21, y, 25, h.screenT, 4); else if (f) p.tube(r.x - 21, y, 14, h.focusT, 3);
                    if (n.empty()) p.frame(r.x, y - 5, 10, 10, s || f ? kText : kDead); else p.box(r.x, y - 5, 10, 10, faded(c, dragged ? 0.3f : 1)); p.text(1, 25, r.x + 22, y, n.empty() ? (s || f ? kText : kDead) : dragged ? kDead : s || f ? kLit : kText, n.empty() ? (r.place < S ? "No weapon" : "Empty") : t, 0, s || f); if (!n.empty()) p.text(1, 22, r.x + 366, y, kQuiet, weight(n), 1); p.rule(r.x, r.y + 41, 366, kLine); }
            }
            // a thin line from the chosen place to where it is on him
            V3 at; if (const HgItem* i = item("x:" + std::to_string(h.slot)); i && h.next.empty() && HgPlaceAt(h.slot, at)) { const XMVECTOR c = XMVector3TransformCoord(XMVectorSet((float)at.x, (float)at.y, (float)at.z, 1), XMLoadFloat4x4(&hgVP)); const ImVec2 q = p.m.Inv(ImVec2((XMVectorGetX(c) * 0.5f + 0.5f) * all.x, (0.5f - XMVectorGetY(c) * 0.5f) * all.y)); const bool left = i->x > 900; const float x0 = left ? i->x - 24 : i->x + 374, x1 = left ? x0 - 30 : x0 + 50, y = i->y + 21; const ImU32 c1 = faded(IM_COL32(205, 226, 215, 130), p.A); dl->AddLine(p.m.P(x0, y), p.m.P(x1, y), c1, std::max(1.f, 1.3f * p.m.s)); dl->AddLine(p.m.P(x1, y), p.m.P(q.x, q.y), c1, std::max(1.f, 1.3f * p.m.s)); dl->AddCircleFilled(p.m.P(q.x, q.y), 4 * p.m.s, faded(kLit, p.A)); }
            // on the right: loadouts, and everything there is
            p.text(1, 22, 1476, 171, kText, "Loadout"); const int load = h.choice.loadOf(*d); p.rule(1476, 236, 324, kLine); for (int k = 0; k < 3; k++) { const float x = 1476 + 78.f * k; const bool s = load == k, f = foc("l:" + std::to_string(k)); p.text(1, 25, x + 24, 215, s || f ? kLit : kQuiet, std::to_string(k + 1), 0.5f, s || f); if (s) { p.shine(x, 235, 48, 3, 0.6f); p.rule(x, 235, 48, kLit, 3); } }
            p.text(1, 22, 1476, 271, kText, "For arms"); float y = 289; const bool arm = h.slot < S; const std::string want = arm ? d->sockets[h.slot].size : "";
            auto thing = [&](const std::string& id, const std::string& n, const std::string& about, const std::string& t, ImU32 c, bool fits, float yy) { const bool f = foc("i:" + id); const float a = fits || f ? 1.f : 0.5f; const float H1 = WorkRowH(mechBook), k1 = H1 / 57; const int s1 = k1 < 0.9f ? 22 : 25, s2 = k1 < 0.9f ? 18 : 22; p.box(1476, yy + 23 * k1, 10, 10, faded(c, a * (fits ? 1.f : 0.8f))); p.text(1, s1, 1498, yy + 16 * k1, f ? kLit : fits ? kText : kDead, n, 0, f); p.text(1, s2, 1498, yy + 42 * k1, fits || f ? kQuiet : kDead, about); p.text(1, 22, 1800, yy + 29 * k1, fits || f ? kQuiet : kDead, t, 1); p.rule(1476, yy + H1 - 1, 324, faded(kLine, 0.6f)); };
            for (const char* size : { "small", "medium", "heavy" }) { std::string nm = mechSizeName(size); nm[0] = (char)std::toupper((unsigned char)nm[0]); bool any = false; for (const MechGun& g : mechBook.guns) any |= mechSize(g.size) == mechSize(size); p.text(1, 22, 1476, y + 16, mechSize(want) == mechSize(size) && !want.empty() ? kText : kDead, nm); if (!any) p.text(1, 22, 1800, y + 16, kDead, "Nothing yet", 1); y += 32;
                for (const MechGun& g : mechBook.guns) if (mechSize(g.size) == mechSize(size)) { char b[80]; if (g.cannon()) snprintf(b, sizeof b, "%d shells, %g s cooldown", g.shots, g.wait()); else if (g.laser() && g.shots <= 0) snprintf(b, sizeof b, "Laser: no shots, only heat"); else snprintf(b, sizeof b, "%d shots inside", g.shots); thing(g.name, g.name, b, Tons(g.tons) + " t", kLit, arm && mechFits(g, d->sockets[h.slot]), y); y += WorkRowH(mechBook); } }
            y += 18; p.text(1, 22, 1476, y + 15, kText, "For inside"); y += 33; for (const MechItem& i : mechBook.items) { ImU32 c; const std::string n = named(i.name, c); bool shells = false; for (const MechGun& g : mechBook.guns) shells |= g.cannon() && g.ammo == i.ammo; thing(i.name, n, i.shots > 0 ? std::to_string(i.shots) + (shells ? " shells" : " shots") : i.cooling > 0 ? "Cools him down faster" : "", Tons(i.tons) + " t", c, !arm, y); y += WorkRowH(mechBook); }
            if (y < 790) { p.text(1, 22, 1476, y + 33, kDead, "Shoulders, sockets, modules"); p.text(1, 24, 1476, y + 69, kDead, "Nothing yet"); } for (const char* id : { "wempty", "wstock" }) if (const HgItem* i = item(id)) { const bool f = foc(id); p.text(1, 24, i->x + 8, i->y + 22, f ? kLit : kQuiet, id[1] == 'e' ? "Empty all" : "Factory fit", 0, f); }
            if (!h.note.empty() && h.noteT < 5) p.text(1, 24, 1800, 950, faded(kAmber, std::min(1.f, 5 - h.noteT)), h.note, 1);
            // below: the three things he wants to know
            const HangarSums q = fitSums(*d, mechBook, fit); auto number = [&](float x, const char* t, const std::string& big, const std::string& unit, const std::string& under, float part, float ry, bool warm) { p.text(1, 22, x, 870, kQuiet, t); p.text(0, 38, x, 908, kLit, big, 0, true); if (!unit.empty()) p.text(0, 26, x + p.wide(0, 38, big) + 12, 911, kQuiet, unit); p.rule(x, ry, 386, kLine, 2); p.rule(x, ry, 386 * std::clamp(part, 0.f, 1.f), kLit, 2); if (!under.empty()) p.text(1, 21, x, 959, warm ? kAmber : kQuiet, under); };
            number(120, "Weight", Tons(q.tons), q.most > 0 ? "of " + Tons(q.most) + " t" : "t", "", q.most > 0 ? q.tons / q.most : 0, 941, false);
            const std::string n1 = std::to_string(q.shots) + (q.shells ? " shells" : " shots"); number(560, "Ammunition", q.guns == 0 ? "No weapons" : q.ammoFor < 0 ? "Never empty" : MinSec(q.ammoFor), "", q.guns == 0 || q.ammoFor < 0 ? "" : q.inside ? n1 + ", only what is in the guns" : n1 + ", all guns firing", q.ammoFor < 0 ? (q.guns ? 1.f : 0.f) : q.ammoFor / (q.ammoFor + 130), 938, q.inside);
            number(1000, "Until he overheats", q.heatFor < 0 ? "Never" : MinSec(q.heatFor), "", q.guns ? "all guns firing" : "", q.heatFor < 0 ? 1 : q.heatFor / 120, 938, false);
            if (!h.dragId.empty() && h.dragFar) { const int from = h.dragId[0] == 'x' ? std::atoi(h.dragId.c_str() + 2) : -1; const std::string n = from < 0 ? h.dragId.substr(2) : from < S ? fit.guns[from] : fit.items[from - S]; ImU32 c; const std::string t = named(n, c); if (!n.empty()) { p.box(h.mx + 14, h.my - 5, 10, 10, c); p.text(1, 25, h.mx + 34, h.my, kLit, t, 0, true); } }
            if (pd) keys = { { "A", "Put in" }, { "X", "Empty the slot" }, { "LB RB", "Other mech" }, { "Right stick", "Turn him" }, { "B", "Back" } }; else keys = { { "Enter", "Put in" }, { "X", "Empty the slot" }, { "Q E", "Other mech" }, { "Drag", "Turn him" }, { "Esc", "Back" } };
        }
        if (!h.answers.empty()) HgItems();
        float x = 120; for (const auto& k : keys) { p.text(1, 23, x, 1011, kText, k.first); x += p.wide(1, 23, k.first) + 12; p.text(1, 23, x, 1011, kQuiet, k.second); x += p.wide(1, 23, k.second) + 42; }
        if (!h.answers.empty()) { p.A = 1; dl->AddRectFilled(ImVec2(0, 0), all, IM_COL32(5, 7, 6, 222)); p.text(1, 42, 960, 447, kLit, h.ask, 0.5f); for (size_t i = 0; i < h.answers.size() && i < h.items.size(); i++) { const HgItem& q = h.items[i]; if (q.id.rfind("a:", 0) != 0) continue; const bool f = foc(q.id); if (f) p.field(q.x, q.y, q.w, q.h, true); p.text(f ? 2 : 1, 32, q.x + q.w / 2, q.y + 32, f ? kOnField : kText, h.answers[i].first, 0.5f); } }
        p.over();
    }
void App::HgDoorsDraw(ImDrawList* dl) {   // the dark between menu and game: the map's name and a thin bar
        HangarApp& h = hg; Pen p(dl, this); dl->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, faded(kBlack, h.doors.shut)); if (h.on || h.doors.shut < 0.5f) return; p.A = h.doors.shut;
        p.text(0, 60, 120, 788, kLit, RegionName(), 0, true); p.rule(120, 851, 720, kLine, 3); p.rule(120, 851, 720 * (loadingOn ? std::clamp(loadShown, 0.f, 1.f) : 1), kLit, 3); p.text(1, 26, 120, 889, kQuiet, loadingOn ? "Loading the map" : "Ready"); p.over();
    }

// ---------------------------------------------------------------- the room, the mech as he is and as an x-ray
struct alignas(16) HangarCB { float vp[16], shadow[16], eye[4], tint[4], cut[4], lampAt[4][4], lampCol[4][4], more[4]; };
bool App::HgReady() {
        HangarApp& h = hg; if (!h.tried) { h.tried = true; h.shaders = true; h.fontTried = h.font[1] != nullptr; }
        if (!h.vs && h.shaders) {
            const std::string src = ReadShader("hangar.hlsl"); std::string err; auto V = [&](const char* e, ComPtr<ID3D11VertexShader>& o) { auto b = CompileRaw(src, e, "vs_5_0", &err); if (!b || FAILED(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &o))) h.shaders = false; }; auto P = [&](const char* e, ComPtr<ID3D11PixelShader>& o) { auto b = CompileRaw(src, e, "ps_5_0", &err); if (!b || FAILED(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &o))) h.shaders = false; };
            V("VS_Hangar", h.vs); V("VS_HangarShadow", h.vsShadow); V("VS_Xray", h.vsHolo); P("PS_Hangar", h.ps); P("PS_HangarShadow", h.psShadow); P("PS_Xray", h.psHolo); P("PS_Glow", h.psGlow); P("PS_Thumb", h.psThumb); if (!h.shaders) { LogE("The hangar's shaders didn't build: " + err.substr(0, 400)); return false; }
            D3D11_BUFFER_DESC bd{}; bd.ByteWidth = sizeof(HangarCB); bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; HR(dev->CreateBuffer(&bd, nullptr, &h.cb));
            h.hall.make(); std::vector<Vtx> v; for (const HangarVert& q : h.hall.v) v.push_back({ q.p[0], q.p[1], q.p[2], q.uv[0], q.uv[1], 0, 0, packNormal(q.n[0], q.n[1], q.n[2], 0) }); UploadInto(h.vb, D3D11_BIND_VERTEX_BUFFER, v.data(), (UINT)(v.size() * sizeof(Vtx)));
            D3D11_TEXTURE2D_DESC s{}; s.Width = s.Height = 2048; s.MipLevels = 1; s.ArraySize = 1; s.Format = DXGI_FORMAT_R32_TYPELESS; s.SampleDesc.Count = 1; s.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE; ComPtr<ID3D11Texture2D> t; HR(dev->CreateTexture2D(&s, nullptr, &t)); D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D; HR(dev->CreateDepthStencilView(t.Get(), &dv, &h.shDSV)); D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_FLOAT; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = 1; HR(dev->CreateShaderResourceView(t.Get(), &sv, &h.shSRV));
            D3D11_SAMPLER_DESC sm{}; sm.Filter = D3D11_FILTER_MIN_LINEAR_MAG_POINT_MIP_LINEAR; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; sm.MaxLOD = D3D11_FLOAT32_MAX; HR(dev->CreateSamplerState(&sm, &h.samp));
        }
        const int W = std::max(16, cw), H = std::max(16, ch); if (h.shaders && (h.w != W || h.h != H || !h.msRTV)) {
            h.w = W; h.h = H; h.msTex.Reset(); h.msRTV.Reset(); h.msDSV.Reset(); UINT q = 0; h.samples = 4; if (FAILED(dev->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, 4, &q)) || q == 0) h.samples = 1;
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)W; d.Height = (UINT)H; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = (UINT)h.samples; d.BindFlags = D3D11_BIND_RENDER_TARGET; HR(dev->CreateTexture2D(&d, nullptr, &h.msTex)); HR(dev->CreateRenderTargetView(h.msTex.Get(), nullptr, &h.msRTV)); d.Format = DXGI_FORMAT_D32_FLOAT; d.BindFlags = D3D11_BIND_DEPTH_STENCIL; ComPtr<ID3D11Texture2D> z; HR(dev->CreateTexture2D(&d, nullptr, &z)); HR(dev->CreateDepthStencilView(z.Get(), nullptr, &h.msDSV));
        }
        return h.shaders;
    }
void App::HgPut(const V3& at, double a) {   // where the next piece of the hall stands, turned with the table
        const float c = (float)std::cos(a), s = (float)std::sin(a); ChunkCB cc{ { (float)at.x, (float)at.y, (float)at.z, 0 }, { c, 0, s, 0 }, { 0, 1, 0, 0 }, { -s, 0, c, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
    }
void App::HgDrawObject(const WorldObject& o, const ModelGpu& g) {
        FrameRef m = ModelOf(o); if (!m) return; const V3 k = objectStretch(o, *m); V3 ax, ay, az; turnAxes(o.yaw, o.pitch, o.roll, ax, ay, az); ax = ax * k.x; ay = ay * k.y; az = az * k.z; const V3 org = o.pos - ax * m->pivot.x - ay * m->pivot.y - az * m->pivot.z;
        ChunkCB cc{ { (float)org.x, (float)org.y, (float)org.z, 0 }, { (float)ax.x, (float)ax.y, (float)ax.z, 0 }, { (float)ay.x, (float)ay.y, (float)ay.z, 0 }, { (float)az.x, (float)az.y, (float)az.z, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0); ctx->PSSetShaderResources(0, 1, g.tex.GetAddressOf());
        for (const auto& part : g.parts) for (int c = 0; c < 2; c++) { const GpuChunk& q = part.second; const UINT n = c ? q.nC : q.nO; if (!n) continue; UINT st = sizeof(Vtx), off = 0; ctx->IASetVertexBuffers(0, 1, c ? q.vbC.GetAddressOf() : q.vbO.GetAddressOf(), &st, &off); ctx->IASetIndexBuffer(c ? q.ibC.Get() : q.ibO.Get(), DXGI_FORMAT_R32_UINT, 0); ctx->DrawIndexed(n, 0, 0); }
    }
void App::HgThumbs() {   // each mech small, for the list: once
        HangarApp& h = hg; if (h.thumbsDone) return; h.thumbsDone = true;
        for (const MechDef& d0 : mechBook.mechs) {
            MechDef d = d0; d.scale = 16; d.feetIK = false; for (MechSocket& s : d.sockets) s.gun.clear(); MechRig rig; MechClips c; std::string was; if (!MechReady(d0, rig, c, was)) continue; Mech a; a.place({ 0, 0, 0 }, 3.14159265358979 - 0.6); MechOrders o; a.step(d, rig, c, mechBook, o, 1 / 60.0, [](V3 at, V3&, bool& g) { g = true; return at; }, [](double, double, double, double& y, V3& n) { y = 0; n = { 0, 1, 0 }; return true; });
            MechPicture p; MechPose(a, d, rig, p); if (!p.ok) continue; const MeshModel& m = *rig.m; const float tall = (float)(m.hi.y - m.lo.y);
            D3D11_TEXTURE2D_DESC t{}; t.Width = t.Height = 96; t.MipLevels = 1; t.ArraySize = 1; t.Format = DXGI_FORMAT_R8G8B8A8_UNORM; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; ComPtr<ID3D11Texture2D> tx, zx; ComPtr<ID3D11RenderTargetView> rv; ComPtr<ID3D11DepthStencilView> zv; ComPtr<ID3D11ShaderResourceView> sv; HR(dev->CreateTexture2D(&t, nullptr, &tx)); HR(dev->CreateRenderTargetView(tx.Get(), nullptr, &rv)); HR(dev->CreateShaderResourceView(tx.Get(), nullptr, &sv)); t.Format = DXGI_FORMAT_D32_FLOAT; t.BindFlags = D3D11_BIND_DEPTH_STENCIL; HR(dev->CreateTexture2D(&t, nullptr, &zx)); HR(dev->CreateDepthStencilView(zx.Get(), nullptr, &zv));
            const float none[4] = { 1, 1, 1, 0 }; ctx->ClearRenderTargetView(rv.Get(), none); ctx->ClearDepthStencilView(zv.Get(), D3D11_CLEAR_DEPTH, 1, 0); ctx->OMSetRenderTargets(1, rv.GetAddressOf(), zv.Get()); D3D11_VIEWPORT v{ 0, 0, 96, 96, 0, 1 }; ctx->RSSetViewports(1, &v);
            HangarCB cb{}; const XMVECTOR eye = XMVectorSet(0, tall * 0.55f, -tall * 2.25f, 1); XMStoreFloat4x4((XMFLOAT4X4*)cb.vp, XMMatrixLookAtLH(eye, XMVectorSet(0, tall * 0.5f, 0, 1), XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovLH(XMConvertToRadians(30), 1, 1, 400)); cb.eye[1] = tall * 0.55f; cb.eye[2] = -tall * 2.25f; ctx->UpdateSubresource(h.cb.Get(), 0, nullptr, &cb, 0, 0);
            ctx->VSSetShader(h.vs.Get(), nullptr, 0); ctx->PSSetShader(h.psThumb.Get(), nullptr, 0); HgDrawObject(p.at, p.body); ctx->OMSetRenderTargets(0, nullptr, nullptr); h.thumbs[d.name] = sv;
        }
    }
void App::HgRender() {
        HangarApp& h = hg; if (h.screen <= HgScreen::Warn || h.doors.shut >= 1 || !HgReady()) return;
        ID3D11ShaderResourceView* none[16] = {}; ctx->PSSetShaderResources(0, 16, none); ctx->VSSetShaderResources(123, 1, chunkSRV.GetAddressOf()); ctx->VSSetConstantBuffers(2, 1, h.cb.GetAddressOf()); ctx->PSSetConstantBuffers(2, 1, h.cb.GetAddressOf()); ctx->PSSetSamplers(0, 1, h.samp.GetAddressOf()); ctx->IASetInputLayout(layout.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->RSSetState(rsNoCull.Get()); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0);
        { ID3D11Buffer* no = nullptr; UINT z = 0; ctx->IASetVertexBuffers(1, 1, &no, &z, &z); } HgThumbs();
        HangarCB cb{}; const HangarCamera& c = h.cam; XMMATRIX pr = XMMatrixPerspectiveFovLH(XMConvertToRadians(30), (float)h.w / h.h, 1, 1200); pr.r[2] = XMVectorAdd(pr.r[2], XMVectorSet((float)c.side * 2, 0, 0, 0));   // (he stands beside the middle: the whole picture moved over)
        const XMMATRIX vp = XMMatrixLookAtLH(XMVectorSet((float)c.at.x, (float)c.at.y, (float)c.at.z, 1), XMVectorSet((float)c.to.x, (float)c.to.y, (float)c.to.z, 1), XMVectorSet(0, 1, 0, 0)) * pr; XMStoreFloat4x4((XMFLOAT4X4*)cb.vp, vp); XMStoreFloat4x4(&hgVP, vp);
        const HangarLamp* L = hangarLamps(); XMStoreFloat4x4((XMFLOAT4X4*)cb.shadow, XMMatrixLookAtLH(XMVectorSet((float)L[0].at.x, (float)L[0].at.y, (float)L[0].at.z, 1), XMVectorSet(0, 8, 0, 1), XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovLH(1.3f, 1, 10, 190));
        cb.eye[0] = (float)c.at.x; cb.eye[1] = (float)c.at.y; cb.eye[2] = (float)c.at.z; cb.eye[3] = h.time; const float any = h.lights.all(), dist = (float)length(c.at); cb.cut[1] = std::clamp(settings.flashes, 0.f, 1.f); cb.cut[2] = 1.05f; cb.cut[3] = h.xray * (optOn || h.screen == HgScreen::Credits ? 0.55f : 1.f);
        for (int i = 0; i < 4; i++) { const float k = (float)std::max(1.0, (h.top - 3) / 42); cb.lampAt[i][0] = (float)L[i].at.x * k; cb.lampAt[i][1] = (float)L[i].at.y * k; cb.lampAt[i][2] = (float)L[i].at.z * k; cb.lampAt[i][3] = i == 0 && k <= 1 ? 1.f : 0.f; for (int q = 0; q < 3; q++) cb.lampCol[i][q] = lin(((L[i].colour >> (16 - 8 * q)) & 255) / 255.f) * L[i].power * k * k * h.lights.on[i]; }   // (a tall one: the lamps hang higher)
        cb.more[0] = 0.012f + any * 0.42f; cb.more[1] = any * 0.55f; cb.more[2] = std::max(110.f, dist + 12); cb.more[3] = std::max(300.f, dist + 190);
        auto send = [&](float cut, float r = 1, float g = 1, float b = 1, float glow = 0) { cb.cut[0] = cut; cb.tint[0] = r; cb.tint[1] = g; cb.tint[2] = b; cb.tint[3] = glow; ctx->UpdateSubresource(h.cb.Get(), 0, nullptr, &cb, 0, 0); };
        auto room = [&] { UINT st = sizeof(Vtx), off = 0; static const char* name[HgPics] = { "floor", "wall", "white" };
            for (const HangarBatch& b : h.hall.batches) { if (b.cube) continue; HgPut({ 0, 0, 0 }, 0); const HgPic& p = HgPicture(name[b.pic]); ctx->PSSetShaderResources(0, 1, p.lit.GetAddressOf()); float q[3] = { b.tint[0], b.tint[1], b.tint[2] }; if (b.glow) for (float& z : q) z = std::pow(z, 1 / 2.2f) * (0.045f + h.lights.on[b.glow - 1] * 0.95f); send(1e6f, q[0], q[1], q[2], b.glow ? 1.f : 0.f); ctx->IASetVertexBuffers(0, 1, h.vb.GetAddressOf(), &st, &off); ctx->Draw((UINT)b.count, (UINT)b.first); } };
        auto him = [&](bool real) { if (!h.pic.ok || (real ? h.body.y <= -4.9f : h.body.y >= h.top)) return; for (int k = -1; k < 2; k++) { if (k >= 0 && !h.pic.gunOn[k]) continue; send(h.body.y); HgDrawObject(k < 0 ? h.pic.at : h.pic.gunAt[k], k < 0 ? h.pic.body : h.pic.gun[k]); } };
        if (any > 0) { D3D11_VIEWPORT sv{ 0, 0, 2048, 2048, 0, 1 }; ctx->RSSetViewports(1, &sv); ctx->ClearDepthStencilView(h.shDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0); ctx->OMSetRenderTargets(0, nullptr, h.shDSV.Get()); ctx->VSSetShader(h.vsShadow.Get(), nullptr, 0); ctx->PSSetShader(h.psShadow.Get(), nullptr, 0); him(true); }
        const float bg[4] = { 5 / 255.f, 7 / 255.f, 6 / 255.f, 1 }; ctx->ClearRenderTargetView(h.msRTV.Get(), bg); ctx->ClearDepthStencilView(h.msDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0); ctx->OMSetRenderTargets(1, h.msRTV.GetAddressOf(), h.msDSV.Get()); D3D11_VIEWPORT v{ 0, 0, (float)h.w, (float)h.h, 0, 1 }; ctx->RSSetViewports(1, &v); ctx->PSSetShaderResources(1, 1, h.shSRV.GetAddressOf());
        ctx->VSSetShader(h.vs.Get(), nullptr, 0); ctx->PSSetShader(h.ps.Get(), nullptr, 0); room(); him(true);
        // the x-ray above the line: every face, front and back, added up (that is why guns and joints glow through the armour)
        ctx->VSSetShader(h.vsHolo.Get(), nullptr, 0); ctx->PSSetShader(h.psHolo.Get(), nullptr, 0); ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); him(false);
        if (h.screen == HgScreen::Workshop && h.pic.ok && !optOn) HgInside([&](const V3& at, const V3& ax, const V3& ay, const V3& az, float r, float g, float b) {   // what is inside him glows
            if (ctx) { ChunkCB cc{ { (float)at.x, (float)at.y, (float)at.z, 0 }, { (float)ax.x, (float)ax.y, (float)ax.z, 0 }, { (float)ay.x, (float)ay.y, (float)ay.z, 0 }, { (float)az.x, (float)az.y, (float)az.z, 0 } }; ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0); } send(-1e6f, r * h.xray, g * h.xray, b * h.xray); UINT st = sizeof(Vtx), off = 0; const HangarBatch& q = h.hall.batches.back(); ctx->IASetVertexBuffers(0, 1, h.vb.GetAddressOf(), &st, &off); ctx->VSSetShader(h.vs.Get(), nullptr, 0); ctx->PSSetShader(h.psGlow.Get(), nullptr, 0); ctx->Draw((UINT)q.count, (UINT)q.first); });
        ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->PSSetShaderResources(0, 16, none); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ComPtr<ID3D11Texture2D> bb; HR(swap->GetBuffer(0, IID_PPV_ARGS(&bb))); if (h.samples > 1) ctx->ResolveSubresource(bb.Get(), 0, h.msTex.Get(), 0, DXGI_FORMAT_R8G8B8A8_UNORM); else ctx->CopyResource(bb.Get(), h.msTex.Get()); ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr);
    }
void App::HgInside(const std::function<void(const V3&, const V3&, const V3&, const V3&, float, float, float)>& box) {   // a box for everything in his slots: thin ones for bullets, fat ones for shells, fins for a heat sink, a faint frame for an empty one
        HangarApp& h = hg; const MechDef& d = h.def; const int S = (int)d.sockets.size(); if (!h.rig.m || !h.next.empty()) return; double size = 3; for (size_t i = 0; i < d.slots.size(); i++) for (size_t k = i + 1; k < d.slots.size(); k++) if (d.slots[i].bone == d.slots[k].bone && std::fabs(d.slots[i].at.x - d.slots[k].at.x) < 0.1) { const double q = std::fabs(d.slots[i].at.y - d.slots[k].at.y) * 0.76; if (q > 0.5 && q < 6) { size = q; i = d.slots.size(); break; } }
        for (int i = 0; i < (int)d.slots.size(); i++) {
            V3 o; if (!HgPlaceAt(S + i, o)) continue; int bone = -1; for (size_t k = 0; k < h.rig.m->parts.size(); k++) if (h.rig.m->parts[k].name == d.slots[i].bone) bone = (int)k; const V3 q = d.slots[i].at, X = h.mech.point(d, h.rig, bone, q + V3{ size, 0, 0 }) - o, Y = h.mech.point(d, h.rig, bone, q + V3{ 0, size, 0 }) - o, Z = h.mech.point(d, h.rig, bone, q + V3{ 0, 0, size }) - o; const bool sel = h.slot == S + i;
            auto put = [&](double x, double y, double z, double w, double hh, double dd, float r, float g, float b) { box(o + X * x + Y * y + Z * z, X * w, Y * hh, Z * dd, r, g, b); }; const MechItem* it = mechBook.item(d.slots[i].item);
            const float fr = sel ? 0.30f : it ? 0.07f : 0.11f, t = 0.03f; for (int a = 0; a < 4; a++) { const double u = a & 1 ? 0.5 : -0.5, v = a & 2 ? 0.5 : -0.5; put(0, u, v, 1, t, t, fr, fr * 1.05f, fr); put(u, 0, v, t, 1, t, fr, fr * 1.05f, fr); put(u, v, 0, t, t, 1, fr, fr * 1.05f, fr); } if (!it) continue;
            if (it->cooling > 0) for (int k = 0; k < 6; k++) put(-0.375 + k * 0.15, 0, 0, 0.09, 0.84, 0.8, 0.10f, 0.25f, 0.36f); else { bool fat = false; for (const MechGun& g : mechBook.guns) fat |= g.cannon() && g.ammo == it->ammo; const int N = fat ? 2 : 3; const double st = fat ? 0.44 : 0.30, w = fat ? 0.36 : 0.23; for (int a = 0; a < N; a++) for (int b = 0; b < N; b++) put((a - (N - 1) * 0.5) * st, (b - (N - 1) * 0.5) * st, 0, w, fat ? 0.36 : 0.2, 0.84, 0.42f, 0.24f, 0.09f); }
        }
    }

// ---------------------------------------------------------------- the quick look: through the menu with a mech of plain boxes
std::string App::HgSelfTest(int& n) {
        const MechBook keepBook = mechBook; const bool titleWas = titleOn; const HangarChoice keepChoice = hg.choice; std::string bad, keepFile; const std::string file = SavesRoot() + "/hangar.txt"; const bool had = vfsRead(file, keepFile); std::error_code ec; fs::remove(fs::u8path(file), ec);
        MeshModel body, gun; MechDef d; MechGun g; demoMech(body, gun, d, g, mechDemo); d.name = "Demo"; d.kind = "Assault"; d.paint[0] = 0x084d1c; d.paint[1] = 0x0b580e; meshModels[body.name] = body; meshModels[gun.name] = gun; modelGpu.erase(body.name); modelGpu.erase(gun.name); mechBook = MechBook{}; { for (int i = 0; i < 4; i++) { MechSlot q; q.zone = "Torso"; q.bone = "torso"; q.at = { i & 1 ? -2.0 : 2.0, 31 - 4.0 * (i / 2), 0 }; d.slots.push_back(q); } d.tonsMax = 16; g.tons = 4; g.shots = 500; g.ammo = "A"; g.heat = 0.055f; MechGun big = g; big.name = "Too big"; big.size = "heavy"; mechBook.guns.push_back(big); mechBook.items = { { "ammo", "Ammunition", "A", 2000, 1, 0 }, { "sink", "Heat sink", "", 0, 1, 0.25f } }; } mechBook.mechs.push_back(d); MechDef d2 = d; d2.name = "Demo 2"; d2.kind = "Scout"; mechBook.mechs.push_back(d2); mechBook.guns.push_back(g); mechBook.use = d.name;
        const bool fromWas = titleFromEditor; titleFromEditor = true; hg.enabled = true; const float keepFont = ImGui::GetStyle().FontScaleMain; if (!HgOpen()) { hg.enabled = false; mechBook = keepBook; return " it did not open"; }
        auto frames = [&](int k, const char* name) { for (int i = 0; i < k; i++) { titleOld.clear(); HgFontStep(); ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::GetIO().DisplaySize = ImVec2((float)cw, (float)ch); ImGui::GetIO().MousePos = ImVec2(-10, -10); ImGui::NewFrame(); if (hg.on) HgFrame(1 / 30.f); if (!menuOn) OptionsFrame(1 / 30.f); ImGui::Render(); const float black[4] = { 0, 0, 0, 1 }; ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(backRTV.Get(), black); if (hg.on) HgRender(); ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); if (i == k - 1 && name) { char p[256]; snprintf(p, sizeof p, "%s/%02d_%s.png", shotDir.c_str(), ++n, name); SaveShot(std::string(p)); Log(p); } swap->Present(0, 0); retired.clear(); } };
        frames(40, "menu_splash"); HgGo(HgScreen::Warn); frames(10, "menu_warning"); HgKey(VK_RETURN, false); frames(70, "menu_title"); HgKey(VK_RETURN, false); frames(60, "menu_main"); if (hg.screen != HgScreen::Main) bad += " no main menu"; HgKey(VK_RETURN, false); frames(24, "menu_sandbox_line"); frames(60, "menu_sandbox"); if (hg.screen != HgScreen::Sandbox || hg.body.y < hg.top - 0.01 || hg.lights.all() < 1) bad += " he is not printed";
        if (!hg.shaders) bad += " its shaders"; HgDo("work"); frames(60, "menu_workshop"); if (hg.screen != HgScreen::Workshop || hg.solid) bad += " no workshop";
        {   // put things in: what fits goes in, what doesn't says why
            const MechDef& w = mechBook.mechs[0]; HgItems(); HgDo("i:Too big"); if (hg.choice.fitOf(w).guns[0] != g.name || hg.note.empty()) bad += " a gun that does not fit"; HgDo("x:0"); HgKey('X', false); if (!hg.choice.gunOf(w, 0).empty()) bad += " the arm is not empty"; hg.slot = 2; HgDo("i:ammo"); HgDo("i:sink"); const HangarFit f = hg.choice.fitOf(w); if (f.items[0] != "ammo" || f.items[1] != "sink" || hg.slot != 4) bad += " nothing goes inside"; HgDo("l:1"); if (hg.choice.gunOf(w, 0) != g.name) bad += " the loadouts are not apart"; HgDo("l:0"); frames(8, "menu_workshop_filled"); HgBack(); frames(50, nullptr); if (hg.screen != HgScreen::Sandbox) bad += " no way out of the workshop"; }
        HgDo("s:5"); frames(2, "menu_painted"); if (HgPaintNow(0) != 0x7a1717) bad += " the paint"; HgKey('E', false); frames(70, "menu_other_mech"); if (hg.shown != "Demo 2") bad += " the other mech does not come"; HgBack(); frames(30, nullptr); if (hg.screen != HgScreen::Main || hg.solid) bad += " no way back"; HgDo("options"); frames(20, "menu_options"); if (!optOn) bad += " no options"; CloseOptions(); frames(2, nullptr); HgDo("quit"); frames(3, "menu_question"); HgKey(VK_ESCAPE, false); if (!hg.answers.empty()) bad += " the question stays";
        CloseTitle(); hg.enabled = false; hg.choice = keepChoice; hg.masks.clear(); hg.painted.clear(); hg.paintedOrder.clear(); hg.rig = MechRig{}; hg.pic = MechPicture{}; hg.mech = Mech{}; titleFromEditor = fromWas; titleOn = titleWas; mechBook = keepBook; mechDemo = MechClips{}; meshModels.erase(body.name); meshModels.erase(gun.name); modelGpu.erase(body.name); modelGpu.erase(gun.name); ImGui::GetStyle().FontScaleMain = keepFont; fs::remove(fs::u8path(file), ec); if (had) { std::ofstream f(fs::u8path(file), std::ios::binary); f << keepFile; }
        Log("the hangar: " + (bad.empty() ? std::string("title, menu, the line, paint, workshop, mechs and the question work") : "FAILED:" + bad)); return bad;
    }
std::string App::HgDeployTest(int& n) {   // from the sandbox into the game: the doors shut, the map loads behind them, they open, and he is started up - with the paint and the guns that were chosen
        const MechBook keepBook = mechBook; const HangarChoice keepChoice = hg.choice; std::string bad, keepFile; const std::string file = SavesRoot() + "/hangar.txt"; const bool had = vfsRead(file, keepFile); std::error_code ec; fs::remove(fs::u8path(file), ec); const bool fromWas = titleFromEditor;
        MeshModel body, gun, cab; MechDef d; MechGun g; demoMech(body, gun, d, g, mechDemo); demoCabin(cab); d.name = "Demo"; d.cockpitModel = cab.name; d.paint[0] = 0x084d1c; d.paint[1] = 0x0b580e; for (const MeshModel* m : { &body, &gun, &cab }) { meshModels[m->name] = *m; modelGpu.erase(m->name); } mechBook = MechBook{}; mechBook.mechs.push_back(d); mechBook.guns.push_back(g); mechBook.use = d.name; mechFor.clear();
        hg.enabled = true; OpenTitle(true); const auto t0 = std::chrono::steady_clock::now(); auto frame = [&](double dt = 1 / 30.0) { FrameBody(dt); swap->Present(0, 0); retired.clear(); }; auto shot = [&](const char* name) { FrameBody(1 / 30.0); char p[256]; snprintf(p, sizeof p, "%s/%02d_%s.png", shotDir.c_str(), ++n, name); SaveShot(std::string(p)); Log(p); swap->Present(0, 0); retired.clear(); };
        if (!hg.on) bad += " the menu did not open"; else {
            HgKey(VK_RETURN, false); for (int i = 0; i < 24; i++) frame(0.05); HgKey(VK_RETURN, false); HgGo(HgScreen::Sandbox); for (int i = 0; i < 34; i++) frame(0.05); { HangarFit f0 = hg.choice.fitOf(mechBook.mechs[0]); f0.guns[0].clear(); hg.choice.setFit(mechBook.mechs[0], f0); } HgDo("s:5"); for (int i = 0; i < 15; i++) frame(); HgDo("deploy"); int f = 0; for (; f < 200 && !playMode; f++) frame(); if (!playMode || !hg.deployed) bad += " the game does not start";
            else { bool early = false; shot("menu_loading"); for (f = 0; f < 4000 && hg.doors.shut > 0.7f && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 150; f++) { frame(); early |= hg.doors.shut > 0.72f && mechBoot > 0.2f; } if (loadingOn || hg.doors.shut > 0.7f) bad += " it stays dark"; if (early) bad += " he starts in the dark"; shot("menu_fade_in"); for (int i = 0; i < 40 && hg.doors.any(); i++) frame(0.05);
                if (!mechOn || mechBoot < 0 || !CockpitOn()) bad += " he is not started up"; if (mechDef.wear[0] != 0x7a1717 || !mechDef.sockets[0].gun.empty() || mechDef.sockets[1].gun != g.name) bad += " not as he was chosen"; if (mechBoot >= 0) mechBoot = std::max(mechBoot, 4.5f); for (int i = 0; i < 20 && mechBoot >= 0; i++) frame(0.05);   // (its middle was seen in the mech's own test)
                if (mechBoot >= 0) bad += " the start never ends"; shot("menu_deployed"); }
        }
        hg.enabled = false; if (titleOn) CloseTitle(); if (playMode) StopPlay(); Capture(false); hg.doors = HangarDoors{}; hg.deployed = hg.deploying = false; hg.choice = keepChoice; hg.rig = MechRig{}; hg.pic = MechPicture{}; hg.mech = Mech{}; titleFromEditor = fromWas; mechBook = keepBook; mechDemo = MechClips{}; mechFor.clear(); mechRig = MechRig{}; cabinOk = pilotOk = false; mechCockpit = false; for (const MeshModel* m : { &body, &gun, &cab }) { meshModels.erase(m->name); modelGpu.erase(m->name); } fs::remove(fs::u8path(file), ec); if (had) { std::ofstream o(fs::u8path(file), std::ios::binary); o << keepFile; }
        Log("from the hangar into the game: " + (bad.empty() ? std::string("the dark, loading, his paint and guns, and the start: all right") : "FAILED:" + bad)); return bad;
    }
