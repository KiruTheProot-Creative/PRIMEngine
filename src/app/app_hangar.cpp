// app_hangar.cpp : part of App (app.h) - the mech game's menu (E1, Lorey's E1-menu-v1): splash, title, main menu, the sandbox with the
// mech on his turntable (paint, guns, which mech), the steel doors that are the loading screen. Steel carries, light informs: what is
// bolted down is steel, what can change is a hologram, what can't be used has no light. The pictures, masks and fonts are the project's
// (ui/steel, ui/masks, fonts); without them plain ones are made. What it does without a window is in src/game/hangar.cpp.
#include "app.h"
#include "uikit.h"

static const ImU32 kLight = IM_COL32(166, 220, 255, 255), kBright = IM_COL32(233, 247, 255, 255), kDark = IM_COL32(10, 26, 38, 255), kSteelText = IM_COL32(211, 215, 221, 255), kSteelDim = IM_COL32(155, 158, 164, 255), kDead = IM_COL32(98, 101, 107, 255), kAmber = IM_COL32(224, 161, 58, 255);
static const ImU32 kGlass = IM_COL32(5, 10, 16, 189), kLine = IM_COL32(120, 195, 240, 87);
static const uint32_t kReady[10] = { 0x266605, 0x084d1c, 0x6b7a33, 0xa8842a, 0x8c3f16, 0x7a1717, 0x2b4a6e, 0x4a4d54, 0xc9c6ba, 0x141518 };
static ImU32 faded(ImU32 c, float a) { return (c & 0x00ffffff) | ((ImU32)(((c >> 24) & 255) * std::clamp(a, 0.f, 1.f)) << 24); }
static ImU32 rgb(uint32_t c, float a = 1) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(255 * a)); }
static void PixelCb(const ImDrawList*, const ImDrawCmd*) { g_app->ctx->PSSetSamplers(0, 1, g_app->sampBlocks.GetAddressOf()); }   // (the steel pictures: every pixel sharp)
static float lin(float c) { return std::pow(std::max(c, 0.f), 2.2f); }

// ---------------------------------------------------------------- opening, closing, what he chose
bool App::HgOpen() {
        if (!hg.enabled || mechBook.mechs.empty() || projectDir.empty() || !meshModels.count(mechBook.played()->model)) return false;
        HangarApp& h = hg; h.choice = HangarChoice{}; { std::string t; if (vfsRead(SavesRoot() + "/hangar.txt", t)) h.choice.read(t); } h.pics.clear(); h.thumbs.clear(); h.thumbsDone = false; h.masks.clear(); h.painted.clear(); h.paintedOrder.clear(); h.tried = false; h.sounds.clear(); h.answers.clear(); h.ask.clear();
        h.on = titleOn = true; showSettings = false; h.solid = false; h.cam = HangarCamera{}; h.lights = HangarLights{}; h.doors = HangarDoors{}; h.deploying = h.deployed = h.doorsOpening = false; h.time = 0; h.yaw = 0.45; h.vy = h.tilt = 0; h.zoom = 1; h.spinT = h.spinV = 0; h.from = "sandbox"; h.shown.clear(); h.mount = h.paintSel = 0;
        { std::vector<std::string> fs1; for (const VfsEntry& e : vfsList(SoundsDir() + "/menu")) if (!e.dir) fs1.push_back("menu/" + e.name); SoundsInBackground(fs1, false); }
        HgShow(h.choice.def(mechBook)->name); static bool seen = false; if (seen && !titleFromEditor) { h.doors.shut = 1; h.doors.open(); HgGo(HgScreen::Title); HgSnd("hull", 0.8f, 0.8f); } else HgGo(HgScreen::Splash); seen = true; return true;
    }
void App::HgClose() { if (!hg.on) return; hg.on = false; hg.answers.clear(); hg.sounds.clear(); for (auto& kv : hg.pics) { titleOld.push_back(kv.second.ui); } for (auto& kv : hg.thumbs) titleOld.push_back(kv.second); hg.thumbs.clear(); }
void App::HgSave() { std::error_code ec; fs::create_directories(fs::u8path(SavesRoot()), ec); SafeOut f(fs::u8path(SavesRoot() + "/hangar.txt")); f << hg.choice.text(); }
void App::HgSnd(const char* name, float vol, float pitch, float in) { hg.sounds.push_back({ name, vol, pitch, in }); }
void App::HgShow(const std::string& name) {   // this mech stands on the turntable now, as he was chosen
        HangarApp& h = hg; const MechDef* d = mechBook.find(name); if (!d) return; h.shown = name; h.next.clear(); h.def = h.choice.worn(*d); h.def.scale = 16; h.def.feetIK = false;
        h.rigFor.clear(); if (!MechReady(*d, h.rig, h.clips, h.rigFor)) { h.shown.clear(); return; } h.mech.place({ 0, 0, 0 }, 3.14159265358979); const MeshModel& m = meshModels[d->model]; h.top = m.hi.y - m.lo.y + 3; h.body = PrintLine{}; for (int s = 0; s < 2; s++) { h.gun[s] = PrintLine{}; h.gunNow[s] = s < (int)h.def.sockets.size() ? h.def.sockets[s].gun : ""; }
    }
static void allLines(App::HangarApp& h, float to, float s) { h.body.go(to, s); for (PrintLine& g : h.gun) g.go(to, s); }

// ---------------------------------------------------------------- painting
ComPtr<ID3D11ShaderResourceView> App::HgPaintTex(const MeshModel& m, const std::string& mask, const uint32_t c[2]) {   // his picture in these colours (kept: the last few)
        char k[40]; snprintf(k, sizeof k, "|%06x|%06x", c[0], c[1]); const std::string key = m.name + k; auto it = hg.painted.find(key); if (it != hg.painted.end()) return it->second;
        auto mi = hg.masks.find(mask); if (mi == hg.masks.end()) { std::string b; int w = 0, h = 0; std::vector<uint8_t> px; if (vfsRead(projectDir + "/" + mask, b)) readImageMemory((const uint8_t*)b.data(), b.size(), w, h, px); if (px.empty()) LogW("The paint mask could not be read: " + mask); mi = hg.masks.emplace(mask, std::make_pair(w, std::move(px))).first; }
        ComPtr<ID3D11ShaderResourceView> v; std::vector<uint8_t> px; if (mi->second.first == m.tw && paintPicture(m.tex, mi->second.second, c, px)) { D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)m.tw; d.Height = (UINT)m.th; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; D3D11_SUBRESOURCE_DATA sd{ px.data(), (UINT)m.tw * 4, 0 };
            ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &v); }
        else if (!mi->second.second.empty()) LogW("The paint mask " + mask + " does not fit " + m.name + "'s picture (" + std::to_string(m.tw) + " x " + std::to_string(m.th) + ")");
        hg.painted[key] = v; hg.paintedOrder.push_back(key); if (hg.paintedOrder.size() > 16) { hg.painted.erase(hg.paintedOrder.front()); hg.paintedOrder.erase(hg.paintedOrder.begin()); } return v;
    }
uint32_t App::HgPaintNow(int which) { const MechDef* d = hg.choice.def(mechBook); uint32_t c[2] = { 0, 0 }; if (d) hg.choice.paintOf(*d, c); return c[which & 1]; }
std::vector<std::string> App::HgGroups() { std::vector<std::string> g = { "Ballistic", "Energy", "Explosive" }; for (const MechGun& q : mechBook.guns) if (!q.group.empty() && std::find(g.begin(), g.end(), q.group) == g.end() && g.size() < 3) g.push_back(q.group); return g; }
std::vector<const MechGun*> App::HgGuns() { std::vector<const MechGun*> v; for (const MechGun& g : mechBook.guns) if (g.group == hg.group) v.push_back(&g); return v; }

// ---------------------------------------------------------------- going from screen to screen
void App::HgGo(HgScreen s) {
        HangarApp& h = hg; const HgScreen was = h.screen; h.screen = s; h.screenT = 0; h.focus = s == HgScreen::Main ? h.from : s == HgScreen::Sandbox ? "m:" + h.shown : s == HgScreen::Credits ? "back" : ""; h.items.clear();
        const bool lit = HangarCamera::lit(s, false); if (lit != h.lights.want) { h.lights.set(lit); if (lit) for (int i = 0; i < 4; i++) HgSnd("slam", 0.34f, 1.25f + i * 0.09f, 0.12f + i * 0.17f); }
        if (s == HgScreen::Sandbox) { h.solid = true; allLines(h, (float)h.top, 1.5f); HgSnd("scan", 0.9f); h.yaw = std::remainder(h.yaw, 2 * 3.14159265358979); h.vy = -0.9; rgbToHsv(HgPaintNow(h.paintSel), h.hsv); } else if (h.solid) { h.solid = false; allLines(h, -5, 0.5f); HgSnd("scan", 0.6f, 1.25f); }
        if (s == HgScreen::Splash) HgSnd("boot", 0.9f); if (s == HgScreen::Warn) HgSnd("open", 0.7f); (void)was;
    }
void App::HgAsk(const std::string& text, std::vector<std::pair<std::string, std::function<void()>>> a) { hg.ask = text; hg.answers = std::move(a); hg.askFrom = hg.focus; hg.focus = "a:" + std::to_string(hg.answers.size() - 1); HgSnd("open"); }
void App::HgBack() {
        HangarApp& h = hg; if (!h.answers.empty()) { h.answers.clear(); h.focus = h.askFrom; HgSnd("back"); return; }
        if (h.screen == HgScreen::Sandbox || h.screen == HgScreen::Credits) { HgSnd("back"); HgGo(HgScreen::Main); } else if (h.screen == HgScreen::Main) HgDo("quit"); else if (h.screen == HgScreen::Title && !gameOnly) CloseTitle();
    }
void App::HgPickMech(const std::string& name) {
        HangarApp& h = hg; const MechDef* d = mechBook.find(name); if (!d || name == (h.next.empty() ? h.shown : h.next)) { HgSnd("tick"); return; }
        HgSnd("pick"); HgSnd("scan", 0.8f, 1.2f); h.choice.mech = name; HgSave(); h.next = name; h.mount = 0; allLines(h, -5, 0.45f); rgbToHsv(HgPaintNow(h.paintSel), h.hsv);
    }
void App::HgPickGun(const std::string& gun) {
        HangarApp& h = hg; const MechDef* d = h.choice.def(mechBook); const int s = h.mount; if (!d || s >= (int)d->sockets.size() || s > 1 || !h.next.empty()) return; if (h.choice.gunOf(*d, s) == gun) { HgSnd("tick"); return; }
        HgSnd("pick"); h.choice.setGun(*d, s, gun); HgSave(); const float y = (float)h.sock[s].y;
        if (gun.empty()) { h.gun[s].y = y + 5; h.gun[s].go(y - 7, 0.3f); HgSnd("hull", 0.6f, 1.3f); } else { h.gunNow[s] = gun; h.gun[s].y = y - 7; h.gun[s].go(y + 7, 0.7f); HgSnd("scan", 0.7f, 1.5f); }
    }
void App::HgStartGame() {   // (behind the shut doors)
        hg.deploying = true; const HangarDoors d = hg.doors; CloseTitle(); hg.doors = d; StartPlay(); hg.doorsOpening = false; hg.doorT = 0;
    }
void App::HgDo(const std::string& id) {
        HangarApp& h = hg; if (id.empty()) return; for (const HgItem& i : h.items) if (i.id == id && i.dead) { HgSnd("deny"); return; }
        const MechDef* d = h.choice.def(mechBook); auto repaint = [&] { HgSave(); if (d) { const MechDef w = h.choice.worn(*d); h.def.wear[0] = w.wear[0]; h.def.wear[1] = w.wear[1]; } rgbToHsv(HgPaintNow(h.paintSel), h.hsv); };
        if (id.rfind("a:", 0) == 0) { const size_t k = (size_t)std::atoi(id.c_str() + 2); if (k >= h.answers.size()) return; auto f = h.answers[k].second; h.answers.clear(); h.focus = h.askFrom; HgSnd(f ? "ok" : "back"); if (f) f(); return; }
        if (id == "back") HgBack();
        else if (id == "sandbox") { h.from = id; HgSnd("open"); HgGo(HgScreen::Sandbox); } else if (id == "options") { h.from = id; OpenOptions(); } else if (id == "credits") { h.from = id; HgSnd("open"); HgGo(HgScreen::Credits); }
        else if (id == "quit") { h.from = id; HgAsk(gameOnly ? "Quit to desktop?" : "Back to the editor?", { { gameOnly ? "Quit" : "Editor", [this] { if (gameOnly) PostMessageA(hwnd, WM_CLOSE, 0, 0); else CloseTitle(); } }, { "Stay", nullptr } }); }
        else if (id == "deploy") { if (h.doors.any() || !d) return; HgSnd("ok"); h.spinT = 0.9f; h.choice.mech = d->name; HgSave(); h.doors.close(); h.doors.t = -0.25f; h.doorT = 0; }
        else if (id.rfind("m:", 0) == 0) HgPickMech(id.substr(2)); else if (id.rfind("w:", 0) == 0) { h.mount = std::atoi(id.c_str() + 2); HgSnd("tab"); } else if (id.rfind("c:", 0) == 0) { h.group = id.substr(2); HgSnd("tab"); } else if (id.rfind("g:", 0) == 0) HgPickGun(id.substr(2));
        else if (id.rfind("p:", 0) == 0) { h.paintSel = std::atoi(id.c_str() + 2); HgSnd("tab"); rgbToHsv(HgPaintNow(h.paintSel), h.hsv); } else if (d && id.rfind("s:", 0) == 0) { h.choice.setPaint(*d, h.paintSel, kReady[std::atoi(id.c_str() + 2) % 10]); HgSnd("pick"); repaint(); } else if (d && id == "swap") { h.choice.swapPaint(*d); HgSnd("pick"); repaint(); } else if (d && id == "factory") { h.choice.factory(*d); HgSnd("pick"); repaint(); }
    }
void App::HgKey(WPARAM k, bool repeat) {
        HangarApp& h = hg; if (h.doors.any() && h.doors.way >= 0) return;
        if (h.screen <= HgScreen::Title && h.answers.empty()) { if (repeat) return; if (k == VK_ESCAPE && !gameOnly) { CloseTitle(); return; } if (h.screen == HgScreen::Splash) HgGo(HgScreen::Warn); else if (h.screen == HgScreen::Warn) { h.doors.shut = 1; h.doors.open(); HgSnd("slam"); HgSnd("sub"); HgSnd("hull", 0.8f, 0.8f, 0.2f); HgGo(HgScreen::Title); } else if (h.doors.shut < 0.5f) { HgSnd("ok"); HgGo(HgScreen::Main); } return; }
        int dx = 0, dy = 0; if (k == VK_UP || k == 'W') dy = -1; else if (k == VK_DOWN || k == 'S') dy = 1; else if (k == VK_LEFT || k == 'A') dx = -1; else if (k == VK_RIGHT || k == 'D') dx = 1;
        if (dx || dy) {
            const MechDef* d = h.choice.def(mechBook); auto take = [&] { h.choice.setPaint(*d, h.paintSel, hsvToRgb(h.hsv)); const MechDef w = h.choice.worn(*d); h.def.wear[0] = w.wear[0]; h.def.wear[1] = w.wear[1]; h.picking = true; };
            if (d && h.focus == "sv") { const float s = h.hsv[1] + dx * 0.05f, v = h.hsv[2] - dy * 0.06f; if (s > -0.049f && s < 1.049f && v > -0.059f && v < 1.059f) { h.hsv[1] = std::clamp(s, 0.f, 1.f); h.hsv[2] = std::clamp(v, 0.f, 1.f); take(); return; } }
            if (d && h.focus == "hue" && dy) { const float q = h.hsv[0] + dy * 0.04f; if (q > -0.039f && q < 1.039f) { h.hsv[0] = std::clamp(q, 0.f, 0.999f); take(); return; } }
            int at = -1; for (size_t i = 0; i < h.items.size(); i++) if (h.items[i].id == h.focus) at = (int)i; const int to = hangarMove(h.items, at, dx, dy); if (to >= 0 && to != at) { h.focus = h.items[to].id; HgSnd("hover", 0.5f); } return;
        }
        if (repeat) return; const bool sand = h.screen == HgScreen::Sandbox && h.answers.empty();
        if (k == VK_SPACE && sand) { h.spinT = 1.2f; HgSnd("hull", 0.35f, 1.6f); } else if (k == VK_RETURN || k == VK_SPACE) HgDo(h.focus); else if (k == VK_ESCAPE) HgBack();
        else if ((k == 'Q' || k == 'E') && sand && mechBook.mechs.size() > 1) { int at = 0; const int n = (int)mechBook.mechs.size(); const std::string now = h.next.empty() ? h.shown : h.next; for (int i = 0; i < n; i++) if (mechBook.mechs[i].name == now) at = i; HgPickMech(mechBook.mechs[(at + (k == 'E' ? 1 : n - 1)) % n].name); }
    }

// ---------------------------------------------------------------- what can be pressed, and where (1920 x 1080, as on Lorey's pictures)
void App::HgItems(bool under) {   // under: what lies behind the question
        HangarApp& h = hg; h.items.clear(); auto add = [&](const std::string& id, float x, float y, float w, float hh, bool dead = false) { h.items.push_back({ id, x, y, w, hh, dead }); };
        if (!h.answers.empty() && !under) { const float w = (728 - 12.f * (h.answers.size() - 1)) / h.answers.size(); for (size_t i = 0; i < h.answers.size(); i++) add("a:" + std::to_string(i), 596 + i * (w + 12), 531, w, 78); return; }
        if (h.screen == HgScreen::Main) { const char* n[6] = { "campaign", "online", "sandbox", "options", "credits", "quit" }; for (int i = 0; i < 6; i++) add(n[i], 96, 372 + 96.f * i, 760, 96, i < 2); }
        if (h.screen == HgScreen::Credits) add("back", 72, 15, 143, 78);
        if (h.screen != HgScreen::Sandbox) return; add("back", 72, 15, 143, 78);
        const int n = (int)mechBook.mechs.size(); int sel = 0; const MechDef* d = h.choice.def(mechBook); for (int i = 0; i < n; i++) if (d && mechBook.mechs[i].name == d->name) sel = i; const int first = std::clamp(sel - 1, 0, std::max(0, n - 3));
        for (int i = 0; i < 3; i++) { if (first + i < n) add("m:" + mechBook.mechs[first + i].name, 99, 185 + 129.f * i, 427, 117); else if (first + i == n) add("empty", 99, 185 + 129.f * i, 427, 117, true); }
        const int sockets = d ? (int)d->sockets.size() : 0; float y = 185; for (int i = 0; i < sockets; i++) add("w:" + std::to_string(i), 1356 + 239.f * (i % 2), y + 107.f * (i / 2), 227, 95, i > 1); y += 107.f * std::max(1, (sockets + 1) / 2);
        const std::vector<std::string> g = HgGroups(); for (size_t i = 0; i < g.size(); i++) add("c:" + g[i], 1356 + 157.f * i, y, 151, 54); y += 66;
        int row = 0; for (const MechGun* q : HgGuns()) { if (row > 0 && y + 104 * (row + 2) > 575) break; add("g:" + q->name, 1356, y + 104.f * row++, 465, 95); } add("g:", 1356, y + 104.f * row, 465, 95);
        if (!d || (!d->paint[0] && !d->paint[1])) { add("deploy", 735, 867, 450, 120); return; }   // (no mask made for him: nothing to paint)
        for (int i = 0; i < 2; i++) add("p:" + std::to_string(i), 1356 + 239.f * i, 645, 227, 62); add("sv", 1356, 719, 393, 150); add("hue", 1761, 719, 60, 150); for (int i = 0; i < 10; i++) add("s:" + std::to_string(i), 1356 + 47.4f * i, 881, 38, 36); add("swap", 1356, 929, 227, 62); add("factory", 1595, 929, 227, 62); add("deploy", 735, 867, 450, 120);
    }

// ---------------------------------------------------------------- every frame
void App::HgStep(float dt) {
        HangarApp& h = hg; h.time += dt; h.screenT += dt; h.lights.step(dt, settings.flashes > 0.5f); h.cam.step(h.screen, optOn, h.top - 3, h.tilt, h.zoom, dt);
        if (!h.dragging) { h.yaw += h.vy * dt; h.vy *= std::exp(-dt * 2.2); if (h.screen != HgScreen::Sandbox) h.yaw += dt * 0.16; }
        if (pad.connected && h.screen == HgScreen::Sandbox && !optOn) { float x, y; padStick(pad.rx, pad.ry, settings.padDeadzone, x, y); if (x != 0) h.vy = -x * 3; if (y != 0) h.tilt = std::clamp(h.tilt + y * 30 * dt, -9.0, 26.0); if (pad.down(PadButton::RightTrigger) && h.spinT < 0.2f) h.spinT = 0.4f; }
        if (h.shown.empty()) return;
        const bool gone = h.body.step(dt); for (int s = 0; s < 2; s++) if (h.gun[s].step(dt) && h.next.empty()) { const MechDef* d = h.choice.def(mechBook); const std::string want = d ? h.choice.gunOf(*d, s) : ""; if (want.empty()) h.gunNow[s].clear(); else if (h.solid && h.gun[s].y < h.top) { h.gun[s].y = (float)h.top; h.spinT = 1.1f; HgSnd("slam", 0.45f, 1.5f); HgSnd("settle", 0.6f, 1.2f, 0.05f); } }
        if (gone && !h.next.empty()) { HgShow(std::string(h.next)); if (h.solid) { allLines(h, (float)h.top, 1.3f); HgSnd("hull", 0.5f, 1, 0.5f); HgSnd("settle", 0.8f, 1, 1.3f); } if (h.rig.m && h.rig.m->findClip("mech_power_on") >= 0) h.mech.powerOn(0); }
        // he himself: standing, or starting up; his guns' barrels
        for (int s = 0; s < 2 && s < (int)h.def.sockets.size(); s++) h.def.sockets[s].gun = h.gunNow[s];
        MechOrders o; h.mech.feet = { 0, 0, 0 }; h.mech.heading = 3.14159265358979 - h.yaw; h.mech.step(h.def, h.rig, h.clips, mechBook, o, dt, [](V3 at, V3& v, bool& g) { g = true; v = { 0, 0, 0 }; return at; }, [](double, double, double, double& y, V3& n) { y = 0; n = { 0, 1, 0 }; return true; }); h.mech.feet = { 0, 0, 0 };
        h.spinT = std::max(0.f, h.spinT - dt); h.spinV += ((h.spinT > 0 ? 917.f : 0.f) - h.spinV) * (1 - std::exp(-dt * (h.spinT > 0 ? 4.f : 1.6f))); for (int s = 0; s < 2; s++) { h.mech.barrel[s] = std::fmod(h.mech.barrel[s] + h.spinV * dt, 360.f); if (s < (int)h.rig.socket.size() && h.rig.socket[s] >= 0) h.sock[s] = h.mech.point(h.def, h.rig, h.rig.socket[s], h.rig.m->jointRest(h.rig.socket[s])); }
        MechPose(h.mech, h.def, h.rig, h.pic);
    }
void App::HgFrame(float dt) {
        HangarApp& h = hg; dt = std::min(dt, 0.05f); HgStep(dt); h.doors.step(dt); if (h.doors.slam) { HgSnd("slam", 1.1f); HgSnd("sub"); HgSnd("settle", 1, 1, 0.1f); h.cam.quake = 1; }
        if (h.doors.shut >= 1 && h.doors.way == 0 && h.screen == HgScreen::Sandbox) { h.doorT += dt; if (h.doorT > 0.5f) { HgDoorsDraw(ImGui::GetForegroundDrawList()); HgStartGame(); return; } }
        if (h.screen == HgScreen::Splash && h.screenT > 2.7f) HgKey(VK_RETURN, false); else if (h.screen == HgScreen::Warn && h.screenT > 3.6f) HgKey(VK_RETURN, false);
        for (size_t i = 0; i < h.sounds.size();) { HgSound& s = h.sounds[i]; s.in -= dt; if (s.in > 0) { i++; continue; } SoundUse u; u.file = "menu/" + s.name + ".wav"; u.pitch = s.pitch; u.pitchVar = 0; if (vfsExists(SoundsDir() + "/" + u.file)) PlaySoundIn(SND_MENUS, u, s.vol); h.sounds.erase(h.sounds.begin() + i); }
        HgItems();
        // the mouse: on a button it picks it, on the hall it turns him
        ImGuiIO& io = ImGui::GetIO(); uik::MenuSpace m; m.s = std::min(io.DisplaySize.x / 1920, io.DisplaySize.y / 1080); m.ox = (io.DisplaySize.x - 1920 * m.s) / 2; m.oy = (io.DisplaySize.y - 1080 * m.s) / 2; const ImVec2 p = m.Inv(io.MousePos); const bool free1 = !optOn && !io.WantCaptureMouse && !(h.doors.any() && h.doors.way >= 0);
        if (free1) {
            const int at = hangarAt(h.items, p.x, p.y); if (at >= 0 && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) && h.focus != h.items[at].id && !h.dragging) { h.focus = h.items[at].id; HgSnd("hover", 0.5f); }
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { if (h.screen <= HgScreen::Title) { HgKey(VK_RETURN, false); return; } if (at >= 0) { h.focus = h.items[at].id; if (h.focus == "sv" || h.focus == "hue") HgSnd("tick"); else { const std::string id = h.focus; HgDo(id); if (!h.on) return; } } else if (h.answers.empty()) h.dragging = true; }
            const MechDef* d = h.choice.def(mechBook); if (io.MouseDown[0] && !h.dragging && d && h.screen == HgScreen::Sandbox && (h.focus == "sv" || h.focus == "hue")) {
                if (h.focus == "sv" && (h.picking || (at >= 0 && h.items[at].id == "sv"))) { h.picking = true; h.hsv[1] = std::clamp((p.x - 1359) / 387, 0.f, 1.f); h.hsv[2] = std::clamp(1 - (p.y - 722) / 144, 0.f, 1.f); } else if (h.focus == "hue" && (h.picking || (at >= 0 && h.items[at].id == "hue"))) { h.picking = true; h.hsv[0] = std::clamp((p.y - 722) / 144, 0.f, 0.999f); if (h.hsv[1] < 0.05f) h.hsv[1] = 0.6f; if (h.hsv[2] < 0.05f) h.hsv[2] = 0.4f; }
                if (h.picking) { h.choice.setPaint(*d, h.paintSel, hsvToRgb(h.hsv)); const MechDef w = h.choice.worn(*d); h.def.wear[0] = w.wear[0]; h.def.wear[1] = w.wear[1]; } }
            if (h.dragging) { h.yaw += io.MouseDelta.x * 0.008; h.vy = io.MouseDelta.x * 0.4; h.tilt = std::clamp(h.tilt + io.MouseDelta.y * 0.12, -9.0, 26.0); } if (io.MouseWheel != 0 && h.screen == HgScreen::Sandbox) h.zoom = std::clamp(h.zoom * std::exp(-io.MouseWheel * 0.1), 0.55, 1.25);
        }
        if (!io.MouseDown[0]) { h.dragging = false; if (h.picking) { h.picking = false; HgSave(); } }
        HgItems(); HgDraw(ImGui::GetBackgroundDrawList()); if (h.doors.any()) HgDoorsDraw(ImGui::GetForegroundDrawList());
    }
void App::HgDoorsPlay(float dt) {   // the game behind the doors: they wait until it is loaded, then open onto it
        HangarApp& h = hg; if (h.on || !h.deployed || !h.doors.any()) return; if (!playMode) { h.doors = HangarDoors{}; return; } h.doorT += dt;
        if (!loadingOn && !h.doorsOpening && h.doorT > 0.3f) { h.doorsOpening = true; h.doors.open(); SoundUse u; u.pitchVar = 0; u.file = "menu/seq.wav"; if (vfsExists(SoundsDir() + "/" + u.file)) PlaySoundIn(SND_MENUS, u, 1.f); u.file = "menu/hull.wav"; u.pitch = 0.8f; if (vfsExists(SoundsDir() + "/" + u.file)) PlaySoundIn(SND_MENUS, u, 0.8f); }
        h.doors.step(std::min(dt, 0.05f)); if (h.doors.any()) HgDoorsDraw(ImGui::GetForegroundDrawList());
    }

// ---------------------------------------------------------------- drawing the buttons
void App::HgFontStep() {   // (between frames)
        HangarApp& h = hg; if (h.fontTried || !h.on) return; h.fontTried = true; const char* f[4] = { "SairaSemiCondensed-Regular.ttf", "SairaSemiCondensed-Medium.ttf", "SairaSemiCondensed-SemiBold.ttf", "SairaStencilOne.ttf" };
        for (int i = 0; i < 4; i++) { std::string d; if (!vfsRead(projectDir + "/fonts/" + f[i], d) || d.empty()) continue; void* mem = IM_ALLOC(d.size()); std::memcpy(mem, d.data(), d.size()); h.font[i] = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(mem, (int)d.size(), 24.f); }
    }
const App::HgPic& App::HgPicture(const std::string& name) {   // a steel picture of the project's (ui/steel), or a plain one
        auto it = hg.pics.find(name); if (it != hg.pics.end()) return it->second; HgPic& o = hg.pics[name]; std::vector<uint8_t> px; std::string b; int w = 0, h = 0; if (vfsRead(projectDir + "/ui/steel/" + name + ".png", b)) readImageMemory((const uint8_t*)b.data(), b.size(), w, h, px);
        if (px.empty()) {
            const int k = name == "floor" ? HgFloor : name == "rib" ? HgRib : name == "hazard" ? HgHazard : name == "white" ? HgWhite : name == "plate" ? HgPlate : HgDeep; px = hangarPlainPic(k, w, h);
            if (name.rfind("btn", 0) == 0 || name.rfind("lens", 0) == 0 || name == "beam" || name == "scan") { const int W = name[0] == 'b' && name != "beam" ? 48 : name == "scan" ? 8 : 24, H = name == "beam" ? 40 : name == "scan" ? 8 : 24; std::vector<uint8_t> q((size_t)W * H * 4); const int add1 = name == "btn_hot" ? 26 : name == "btn_dead" ? -24 : name == "btn_down" ? -12 : 0;
                for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { uint8_t* t = &q[((size_t)y * W + x) * 4]; int g = 70 + add1; if (name == "beam") g = x < 2 || x > 21 ? 40 : 76; else if (x == 0 || y == 0 || x == W - 1 || y == H - 1) g = 20; else if (x == 1 || y == 1) g += 30; else if (x == W - 2 || y == H - 2) g -= 26; t[0] = t[1] = (uint8_t)g; t[2] = (uint8_t)(g + 4); t[3] = 255;
                    if (name.rfind("lens", 0) == 0 && x > 5 && x < 18 && y > 5 && y < 18) { const bool on = name == "lens_on", dead = name == "lens_dead"; t[0] = on ? 200 : dead ? 52 : 44; t[1] = on ? 236 : dead ? 34 : 58; t[2] = on ? 255 : dead ? 32 : 68; } if (name == "scan") { t[0] = t[1] = t[2] = 0; t[3] = y % 4 < 2 ? 40 : 0; } }
                px = q; w = W; h = H; }
        }
        o.w = w; o.h = h; D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; D3D11_SUBRESOURCE_DATA sd{ px.data(), (UINT)w * 4, 0 }; ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &o.ui);
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.MipLevels = 0; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS; t.Reset(); if (SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &t))) { ctx->UpdateSubresource(t.Get(), 0, nullptr, px.data(), (UINT)w * 4, 0); dev->CreateShaderResourceView(t.Get(), nullptr, &o.lit); if (o.lit) ctx->GenerateMips(o.lit.Get()); } return o;
    }

namespace {
// the pen: Lorey's measures (1920 x 1080), fitted into the window; L, R: the window's own left and right edge in them
struct Pen {
    ImDrawList* dl; uik::MenuSpace m; App* a; float L = 0, R = 1920, T = 0, B = 1080, A = 1;
    Pen(ImDrawList* d, App* app) : dl(d), a(app) { const ImVec2 D = ImGui::GetIO().DisplaySize; m.s = std::min(D.x / 1920, D.y / 1080); m.ox = (D.x - 1920 * m.s) / 2; m.oy = (D.y - 1080 * m.s) / 2; const ImVec2 q = m.Inv(ImVec2(0, 0)), e = m.Inv(D); L = q.x; T = q.y; R = e.x; B = e.y; }
    ImFont* font(int k) const { return a->hg.font[k] ? a->hg.font[k] : a->hg.font[1] ? a->hg.font[1] : a->fontBody ? a->fontBody : ImGui::GetFont(); }
    float high(int k, float css) const { return css * (a->hg.font[k] || a->hg.font[1] ? 1.574f : 1.22f) * m.s; }   // (the fonts' own line height to the size on the pictures)
    float wide(int k, float css, const std::string& s) const { return font(k)->CalcTextSizeA(high(k, css), FLT_MAX, 0, s.c_str()).x / m.s; }
    // y: the middle of the line; align 0 left, 0.5 middle, 1 right; glow: light shines round it
    void text(int k, float css, float x, float y, ImU32 c, const std::string& s, float align = 0, bool glow = false) const {
        const float h = high(k, css); ImVec2 p = m.P(x - wide(k, css, s) * align, y); p.x = std::round(p.x); p.y = std::round(p.y - h * 0.5f); ImFont* f = font(k); if (glow) for (int i = 0; i < 12; i++) { const float an = i * 0.5236f, r = (i & 1 ? 3.f : 7.f) * m.s; dl->AddText(f, h, ImVec2(p.x + std::cos(an) * r, p.y + std::sin(an) * r), faded(IM_COL32(96, 180, 235, i & 1 ? 30 : 15), A), s.c_str()); } dl->AddText(f, h, p, faded(c, A), s.c_str()); }
    void box(float x, float y, float w, float h, ImU32 c) const { dl->AddRectFilled(m.P(x, y), m.P(x + w, y + h), faded(c, A)); }
    void cell(float x, float y, float w, float h, ImU32 c) const { const ImVec2 a0 = m.P(x, y), b0 = m.P(x + w, y + h); dl->AddRectFilled(ImVec2(std::round(a0.x), std::round(a0.y)), ImVec2(std::round(b0.x), std::round(b0.y)), faded(c, A)); }   // (beside others like it: no gaps)
    void edge(float x, float y, float w, float h, ImU32 c, float t = 3) const { box(x, y, w, t, c); box(x, y + h - t, w, t, c); box(x, y + t, t, h - 2 * t, c); box(x + w - t, y + t, t, h - 2 * t, c); }
    void sharp(bool on) const { dl->AddCallback(on ? PixelCb : ImDrawCallback_ResetRenderState, nullptr); }
    void piece(const App::HgPic& p, float x, float y, float w, float h, float u0, float v0, float u1, float v1, bool mirror = false) const { if (!p.ui || w <= 0 || h <= 0) return; if (mirror) std::swap(u0, u1); const ImVec2 q0 = m.P(x, y), q1 = m.P(x + w, y + h); dl->AddImage((ImTextureID)(intptr_t)p.ui.Get(), ImVec2(std::round(q0.x), std::round(q0.y)), ImVec2(std::round(q1.x), std::round(q1.y)), ImVec2(u0, v0), ImVec2(u1, v1), faded(IM_COL32_WHITE, A)); }
    // repeats over the field: k screen pixels to one of the picture's
    void tile(const char* n, float x, float y, float w, float h, float k = 3, float ox = 0, float oy = 0, bool mirror = false) const { const App::HgPic& p = a->HgPicture(n); sharp(true); piece(p, x, y, w, h, ox / (p.w * k), oy / (p.h * k), (w + ox) / (p.w * k), (h + oy) / (p.h * k), mirror); sharp(false); }
    void nine(const char* n, float x, float y, float w, float h) const {   // border 8, three screen pixels each; edges and the middle repeat
        const App::HgPic& p = a->HgPicture(n); sharp(true); const float b = 24, W = (float)p.w, H = (float)p.h, mw = (W - 16) * 3, mh = (H - 16) * 3; auto u = [&](float q) { return q / W; }; auto v = [&](float q) { return q / H; };
        for (float yy = b; yy < h - b - 0.01f; yy += mh) { const float th = std::min(mh, h - b - yy), v1 = v(8 + th / 3); for (float xx = b; xx < w - b - 0.01f; xx += mw) { const float tw = std::min(mw, w - b - xx); piece(p, x + xx, y + yy, tw, th, u(8), v(8), u(8 + tw / 3), v1); } piece(p, x, y + yy, b, th, 0, v(8), u(8), v1); piece(p, x + w - b, y + yy, b, th, u(W - 8), v(8), 1, v1); }
        for (float xx = b; xx < w - b - 0.01f; xx += mw) { const float tw = std::min(mw, w - b - xx), u1 = u(8 + tw / 3); piece(p, x + xx, y, tw, b, u(8), 0, u1, v(8)); piece(p, x + xx, y + h - b, tw, b, u(8), v(H - 8), u1, 1); }
        piece(p, x, y, b, b, 0, 0, u(8), v(8)); piece(p, x + w - b, y, b, b, u(W - 8), 0, 1, v(8)); piece(p, x, y + h - b, b, b, 0, v(H - 8), u(8), 1); piece(p, x + w - b, y + h - b, b, b, u(W - 8), v(H - 8), 1, 1); sharp(false); }
    // a field of light: what it is, whether it is chosen, whether the focus is on it
    void field(const HgItem& i, bool sel, bool foc) const { const ImU32 fill = i.dead ? IM_COL32(20, 22, 25, 140) : sel && foc ? IM_COL32(226, 245, 255, 255) : sel ? IM_COL32(165, 220, 252, 209) : foc ? IM_COL32(110, 190, 240, 77) : IM_COL32(70, 150, 205, 33), e = i.dead ? (foc ? IM_COL32(133, 136, 142, 255) : IM_COL32(98, 101, 107, 128)) : sel && foc ? IM_COL32_WHITE : sel ? kLight : foc ? kBright : kLine; box(i.x + 3, i.y + 3, i.w - 6, i.h - 6, fill); edge(i.x, i.y, i.w, i.h, e); }
    void bars(float x, float y, float w, float h, float on, float pitch, float size, ImU32 c) const { for (float q = 0; q < w - 1; q += pitch) { const float s = std::min(size, w - q); box(x + q, y, s, h, IM_COL32(110, 180, 225, 51)); const float o = std::min(s, w * on - q); if (o > 0) box(x + q, y, o, h, c); } }
    void button(const HgItem& i, const std::string& s, bool foc, bool down, float css = 30) const { nine(down ? "btn_down" : foc ? "btn_hot" : "btn", i.x, i.y, i.w, i.h); text(2, css, i.x + i.w / 2, i.y + i.h / 2 - 3, IM_COL32(23, 24, 26, 255), s, 0.5f); text(2, css, i.x + i.w / 2, i.y + i.h / 2, foc ? IM_COL32_WHITE : kSteelText, s, 0.5f); }
    void logo(float x, float y, float css) const { const std::string s = "E1"; text(3, css, x, y + 9, IM_COL32(11, 12, 14, 255), s); text(3, css, x, y - 3, IM_COL32(201, 206, 214, 255), s); text(3, css, x, y, IM_COL32(128, 132, 139, 255), s); }   // (stands in for the logo)
};
}

// ---------------------------------------------------------------- the Options menu in this look (app_options.cpp draws with these while the menu is open)
void App::HgOptField(ImDrawList* dl, ImVec2 a, ImVec2 b, int kind, const char* label, float size, float s, float A) {   // kind: 0 a field of light, 1 the focus on it, 2 chosen, 3 dark glass
        const float t = std::max(1.f, std::round(3 * s)); a = ImVec2(std::round(a.x), std::round(a.y)); b = ImVec2(std::round(b.x), std::round(b.y)); dl->AddRectFilled(a, b, faded(kind == 3 ? kGlass : kind == 2 ? IM_COL32(165, 220, 252, 209) : kind == 1 ? IM_COL32(110, 190, 240, 77) : IM_COL32(70, 150, 205, 33), A)); const ImU32 e = faded(kind == 3 ? IM_COL32(120, 195, 240, 51) : kind == 2 ? kLight : kind == 1 ? kBright : kLine, A);
        dl->AddRectFilled(a, ImVec2(b.x, a.y + t), e); dl->AddRectFilled(ImVec2(a.x, b.y - t), b, e); dl->AddRectFilled(ImVec2(a.x, a.y + t), ImVec2(a.x + t, b.y - t), e); dl->AddRectFilled(ImVec2(b.x - t, a.y + t), ImVec2(b.x, b.y - t), e);
        if (label && *label) SpacedText(dl, size * 1.3f, ImVec2((a.x + b.x) / 2, (a.y + b.y) / 2), faded(kind == 2 ? kDark : kLight, A), label, 0);
    }
float App::HgOptHint(ImDrawList* dl, ImVec2 at, const std::string& key, const std::string& what, float s, float A) {
        const float kw = SpacedWidth(33 * s, key.c_str(), 0) + 30 * s; dl->AddRectFilled(ImVec2(at.x, at.y - 19 * s), ImVec2(at.x + kw, at.y + 20 * s), faded(IM_COL32(23, 24, 26, 255), A)); dl->AddRectFilled(ImVec2(at.x + 3 * s, at.y - 16 * s), ImVec2(at.x + kw - 3 * s, at.y + 17 * s), faded(IM_COL32(69, 72, 77, 255), A)); dl->AddRectFilled(ImVec2(at.x + 3 * s, at.y - 16 * s), ImVec2(at.x + kw - 3 * s, at.y - 13 * s), faded(IM_COL32(116, 120, 127, 255), A));
        SpacedText(dl, 33 * s, ImVec2(at.x + 15 * s, at.y), faded(IM_COL32(227, 230, 234, 255), A), key.c_str(), 0, 0); SpacedText(dl, 37 * s, ImVec2(at.x + kw + 12 * s, at.y), faded(kSteelDim, A), what.c_str(), 0, 0); return kw + 12 * s + SpacedWidth(37 * s, what.c_str(), 0);
    }
void App::HgOptBack(ImDrawList* dl, float A) {
        Pen p(dl, this); p.A = A; dl->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, faded(IM_COL32(4, 7, 11, 199), A)); p.nine("panel", p.L, 0, p.R - p.L, 108); p.text(3, 54, 72, 51, IM_COL32(19, 20, 22, 255), "Options"); p.text(3, 54, 72, 54, IM_COL32(201, 205, 211, 255), "Options"); p.tile("panel_deep", p.L, p.B - 72, p.R - p.L, 72, 3, 0, 12); p.box(p.L, p.B - 72, p.R - p.L, 3, IM_COL32(14, 15, 17, 255));
    }

void App::HgDraw(ImDrawList* dl) {
        HangarApp& h = hg; Pen p(dl, this); const bool down = ImGui::IsMouseDown(ImGuiMouseButton_Left); auto item = [&](const std::string& id) -> const HgItem* { for (const HgItem& i : h.items) if (i.id == id) return &i; return nullptr; }; auto foc = [&](const std::string& id) { return h.focus == id || (!h.answers.empty() && h.askFrom == id); };
        if (optOn) return;   // (Options lie over the hall)
        if (!h.answers.empty()) HgItems(true); p.A = std::min(1.f, h.screenT / 0.25f); const MechDef* d = h.choice.def(mechBook); const MechDef* seen = mechBook.find(h.shown);
        if (h.screen == HgScreen::Splash) {   // thrown up by a small projector
            p.A = 1; dl->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, IM_COL32(5, 6, 8, 255)); const float k = std::clamp(h.screenT / 0.4f, 0.f, 1.f), out = std::clamp((2.7f - h.screenT) / 0.3f, 0.f, 1.f); p.A = k * out; const ImU32 a = faded(IM_COL32(150, 215, 255, 5), p.A), b = faded(IM_COL32(150, 215, 255, 87), p.A);
            const float w = 480 * (0.05f + 0.95f * k); dl->PrimReserve(6, 4); const ImVec2 uv = ImGui::GetFontTexUvWhitePixel(); const ImDrawIdx q = (ImDrawIdx)dl->_VtxCurrentIdx; for (int i : { 0, 1, 2, 0, 2, 3 }) dl->PrimWriteIdx((ImDrawIdx)(q + i)); dl->PrimWriteVtx(p.m.P(960 - w, 390), uv, a); dl->PrimWriteVtx(p.m.P(960 + w, 390), uv, a); dl->PrimWriteVtx(p.m.P(980, 720), uv, b); dl->PrimWriteVtx(p.m.P(940, 720), uv, b);
            const float up = std::floor(std::clamp(h.screenT / 0.5f, 0.f, 1.f) * 9) / 9; dl->PushClipRect(p.m.P(p.L, 720 - 330 * up), p.m.P(p.R, 720)); p.text(2, 180, 960, 480, kBright, "KIRU", 0.5f, true); if (h.screenT > 0.35f) p.text(1, 42, 960, 603, kLight, "presents", 0.5f, true); dl->PopClipRect(); p.sharp(true); p.piece(HgPicture("lens_on"), 924, 720, 72, 72, 0, 0, 1, 1); p.sharp(false); return; }
        if (h.screen == HgScreen::Warn) {
            dl->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, IM_COL32(5, 6, 8, 255)); p.tile("hazard", 360, 360, 1200, 36); p.tile("hazard", 360, 656, 1200, 36); p.text(1, 42, 960, 455, IM_COL32(195, 199, 205, 255), "This game has flashing lights.", 0.5f); p.text(1, 42, 960, 514, IM_COL32(195, 199, 205, 255), "They can be turned down in Options: Flashes.", 0.5f); p.text(1, 42, 960, 598, kSteelDim, "Best with headphones.", 0.5f); return; }
        if (h.screen == HgScreen::Title) { p.logo(210, 540, 480); const float a = 0.675f + 0.325f * std::cos(h.time * 2.618f); p.text(1, 39, 216, 786, faded(kLight, a), padLast && pad.connected ? "Press any button" : "Press any key", 0, true); return; }
        auto header = [&](const char* t) { p.nine("panel", p.L, 0, p.R - p.L, 108); if (const HgItem* i = item("back")) p.button(*i, "Back", foc("back"), down && foc("back")); p.text(3, 54, 251, 51, IM_COL32(19, 20, 22, 255), t); p.text(3, 54, 251, 54, IM_COL32(201, 205, 211, 255), t); };
        std::vector<std::pair<std::string, std::string>> keys; const bool pd = padLast && pad.connected;
        if (h.screen == HgScreen::Main) {
            p.logo(210, 180, 210); p.box(96 + 72, p.T, 9, p.B - p.T, IM_COL32(0, 0, 0, 89)); p.tile("beam", 96, p.T, 72, p.B - p.T, 3, 0, p.T);
            const char* name[6] = { "Campaign", "Online", "Sandbox", "Options", "Credits", "Quit" }; for (int i = 0; i < 6 && i < (int)h.items.size(); i++) { const HgItem& q = h.items[i]; const bool f = foc(q.id);
                if (f && !q.dead) { const float x0 = 162, x1 = x0 + 620, y0 = q.y + 9, y1 = q.y + q.h - 9, x2 = x0 + 37; const ImU32 c0 = faded(IM_COL32(200, 236, 255, 242), p.A), c1 = faded(IM_COL32(140, 208, 250, 140), p.A), c2 = faded(IM_COL32(120, 195, 245, 0), p.A); const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();   // (a beam out of its projector)
                    dl->AddRectFilledMultiColor(p.m.P(x2, y0), p.m.P(x0 + 384, y1), c0, c1, c1, c0); dl->AddRectFilledMultiColor(p.m.P(x0 + 384, y0), p.m.P(x1, y1), c1, c2, c2, c1); dl->AddQuadFilled(p.m.P(x0, y0 + 33), p.m.P(x2, y0), p.m.P(x2, y1), p.m.P(x0, y1 - 33), c0); (void)uv; p.tile("scan", x0, y0, 620, y1 - y0); }
                p.sharp(true); p.piece(HgPicture(q.dead ? "lens_dead" : f ? "lens_on" : "lens_off"), 96, q.y + 12, 72, 72, 0, 0, 1, 1); p.sharp(false); const float cy = q.y + 48; if (q.dead) p.text(1, 45, 210, cy - 3, IM_COL32(8, 9, 10, 255), name[i]); p.text(1, 45, 210, cy, q.dead ? (f ? IM_COL32(133, 136, 142, 255) : kDead) : f ? kDark : kLight, name[i], 0, !q.dead && !f); if (q.dead) p.text(0, 24, 210 + p.wide(1, 45, name[i]) + 30, cy, f ? kAmber : kDead, "Not built yet"); }
            if (seen) { p.text(2, 42, 1800, 148, kBright, seen->name, 1, true); p.text(0, 27, 1800, 195, kLight, seen->kind, 1, true); } keys = { { pd ? "A" : "Enter", "Select" } };
        }
        if (h.screen == HgScreen::Credits) { dl->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, faded(IM_COL32(4, 7, 11, 199), p.A)); header("Credits"); p.text(1, 30, 960, 353, kLight, "A game by", 0.5f, true); p.text(2, 120, 960, 448, kBright, "KIRU", 0.5f, true); p.text(1, 30, 960, 603, kLight, "Typeface: Saira by Omnibus-Type, SIL Open Font License", 0.5f, true); keys = { { pd ? "B" : "Esc", "Back" } }; }
        if (h.screen == HgScreen::Sandbox && d) {
            p.box(72, 108, 484, p.B - 180, kGlass); p.box(553, 108, 3, p.B - 180, IM_COL32(120, 195, 240, 51)); p.box(1326, 108, 522, p.B - 180, kGlass); p.box(1326, 108, 3, p.B - 180, IM_COL32(120, 195, 240, 51)); p.tile("beam", 0, 108, 72, p.B - 108); p.tile("beam", 1848, 108, 72, p.B - 108, 3, 0, 0, true); if (p.L < 0) { p.box(p.L, 108, -p.L, p.B, IM_COL32(5, 6, 8, 230)); p.box(1920, 108, p.R - 1920, p.B, IM_COL32(5, 6, 8, 230)); } header("Sandbox");
            // a thin line of light from the chosen mount to the mech
            if (const HgItem* i = item("w:" + std::to_string(h.mount)); i && h.mount < 2 && h.next.empty()) { const XMVECTOR c = XMVector3TransformCoord(XMVectorSet((float)h.sock[h.mount].x, (float)h.sock[h.mount].y, (float)h.sock[h.mount].z, 1), XMLoadFloat4x4(&hgVP)); const ImVec2 D = ImGui::GetIO().DisplaySize, q = p.m.Inv(ImVec2((XMVectorGetX(c) * 0.5f + 0.5f) * D.x, (0.5f - XMVectorGetY(c) * 0.5f) * D.y)); const float x = std::round(q.x / 3) * 3, y = std::round(q.y / 3) * 3, bend = std::max(x + 30, 1206.f); const ImU32 c1 = faded(kLight, 0.75f * p.A); dl->AddLine(p.m.P(1326, 207), p.m.P(bend, 207), c1, 3 * p.m.s); dl->AddLine(p.m.P(bend, 207), p.m.P(x, y), c1, 3 * p.m.s); p.box(x - 7, y - 7, 15, 15, kBright); }
            p.text(2, 30, 99, 152, kBright, "Mech", 0, true); p.text(2, 30, 99, 607, kBright, "Data", 0, true); p.text(2, 30, 1356, 152, kBright, "Weapons", 0, true);
            for (const HgItem& i : h.items) {
                const bool f = foc(i.id);
                if (i.id == "empty") { p.field(i, false, f); p.text(2, 33, 120, i.y + 43, kDead, "Empty bay"); p.text(0, 21, 120, i.y + 85, kDead, "Your next mech goes here"); }
                else if (i.id.rfind("m:", 0) == 0) { const MechDef* q = mechBook.find(i.id.substr(2)); if (!q) continue; const bool s = q == d; p.field(i, s, f); auto t = h.thumbs.find(q->name); if (t != h.thumbs.end() && t->second) { p.sharp(true); dl->AddImage((ImTextureID)(intptr_t)t->second.Get(), p.m.P(120, i.y + 10), p.m.P(216, i.y + 106), ImVec2(0, 0), ImVec2(1, 1), faded(s ? kDark : kLight, p.A)); p.sharp(false); } p.text(2, 33, 234, i.y + 43, s ? kDark : kLight, q->name, 0, !s); p.text(0, 21, 234, i.y + 85, s ? faded(kDark, 0.85f) : faded(kLight, 0.85f), q->kind, 0, false); }
                else if (i.id.rfind("w:", 0) == 0) { const size_t k = (size_t)std::atoi(i.id.c_str() + 2); const bool s = (int)k == h.mount; const std::string g = h.choice.gunOf(*d, k); p.field(i, s, f); const ImU32 c = i.dead ? kDead : s ? kDark : kLight; p.text(0, 21, i.x + 18, i.y + 29, faded(c, 0.85f), d->sockets[k].name + " mount"); p.text(1, 24, i.x + 18, i.y + 64, c, g.empty() ? "No weapon" : g, 0, !s && !i.dead); }
                else if (i.id.rfind("c:", 0) == 0) { const bool s = i.id.substr(2) == h.group; p.field(i, s, f); p.text(1, 23, i.x + i.w / 2, i.y + 27, s ? kDark : kLight, i.id.substr(2), 0.5f, !s); }
                else if (i.id.rfind("g:", 0) == 0) { const std::string n = i.id.substr(2); const bool s = h.choice.gunOf(*d, h.mount) == n; const MechGun* g = mechBook.gun(n); p.field(i, s, f); char b[96]; snprintf(b, sizeof b, g && g->heavy ? "Heavy, %.0f shots a minute" : "%.0f shots a minute", g ? g->rpm : 0.f); p.text(1, 24, i.x + 18, i.y + 30, s ? kDark : kLight, n.empty() ? "No weapon" : n, 0, !s); p.text(0, 21, i.x + 18, i.y + 66, faded(s ? kDark : kLight, 0.85f), n.empty() ? "Mount stays empty" : b); if (n.empty() && HgGuns().empty()) { std::string q = h.group; if (!q.empty()) q[0] = (char)std::tolower(q[0]); p.text(1, 24, 1359, i.y + 123, IM_COL32(79, 143, 184, 255), "No " + q + " weapons yet."); } }
                else if (i.id.rfind("p:", 0) == 0) { const int k = i.id[2] - '0'; const bool s = h.paintSel == k; p.field(i, s, f); p.box(i.x + 15, i.y + 10, 42, 42, IM_COL32(190, 230, 252, 128)); p.box(i.x + 18, i.y + 13, 36, 36, rgb(HgPaintNow(k))); p.edge(i.x + 18, i.y + 13, 36, 36, IM_COL32(0, 0, 0, 115)); p.text(1, 24, i.x + 69, i.y + 31, s ? kDark : kLight, k ? "Second" : "Main", 0, !s); }
                else if (i.id.rfind("s:", 0) == 0) { p.box(i.x - 3, i.y - 3, i.w + 6, i.h + 6, f ? IM_COL32_WHITE : IM_COL32(150, 205, 240, 71)); p.box(i.x, i.y, i.w, i.h, rgb(kReady[std::atoi(i.id.c_str() + 2)])); p.edge(i.x, i.y, i.w, i.h, IM_COL32(0, 0, 0, 128)); }
                else if (i.id == "swap" || i.id == "factory") { p.field(i, false, f); p.text(1, 24, i.x + 18, i.y + 31, kLight, i.id == "swap" ? "Swap colours" : "Factory paint", 0, true); }
                else if (i.id == "sv") { p.edge(i.x, i.y, i.w, i.h, f ? IM_COL32_WHITE : IM_COL32(120, 195, 240, 128)); const float cw1 = (i.w - 6) / 39, ch1 = (i.h - 6) / 18; for (int y = 0; y < 18; y++) for (int x = 0; x < 39; x++) { const float q[3] = { h.hsv[0], x / 38.f, 1 - y / 17.f }; p.cell(i.x + 3 + x * cw1, i.y + 3 + y * ch1, cw1, ch1, rgb(hsvToRgb(q))); }
                    const float mx = std::round(h.hsv[1] * 38), my = std::round((1 - h.hsv[2]) * 17); dl->PushClipRect(p.m.P(i.x + 3, i.y + 3), p.m.P(i.x + i.w - 3, i.y + i.h - 3), true); p.edge(i.x + 3 + (mx - 1) * cw1, i.y + 3 + (my - 1) * ch1, 3 * cw1, 3 * ch1, h.hsv[2] > 0.55f && h.hsv[1] < 0.5f ? IM_COL32_BLACK : IM_COL32_WHITE, 8); dl->PopClipRect(); }
                else if (i.id == "hue") { p.edge(i.x, i.y, i.w, i.h, f ? IM_COL32_WHITE : IM_COL32(120, 195, 240, 128)); for (int y = 0; y < 18; y++) { const float q[3] = { y / 18.f, 1, 1 }; p.cell(i.x + 3, i.y + 3 + y * 8.f, 54, 8, rgb(hsvToRgb(q))); } const float hy = i.y + 3 + std::floor(h.hsv[0] * 17.99f) * 8; p.box(i.x + 3, hy, 54, 8, IM_COL32_WHITE); p.box(i.x + 12, hy, 36, 8, IM_COL32_BLACK); }
                else if (i.id == "deploy") { p.nine(down && f ? "btn_down" : f ? "btn_hot" : "btn", i.x, i.y, i.w, i.h); p.tile("hazard", i.x + 24, i.y + 42, 72, 36); p.tile("hazard", i.x + i.w - 96, i.y + 42, 72, 36); p.text(2, 42, 960, 911, IM_COL32(23, 24, 26, 255), "Deploy", 0.5f); p.text(2, 42, 960, 914, f ? IM_COL32_WHITE : kSteelText, "Deploy", 0.5f); p.text(1, 24, 960, 949, kSteelDim, RegionName(), 0.5f); }
            }
            if (item("p:0")) p.text(2, 30, 1356, 612, kBright, "Paint", 0, true);
            // what he can do, out of his own clips (a pixel of a mech is 0.28 m)
            auto clip = [&](const char* n, bool turn) { const MechClipInfo* c = h.clips.find(n); return c ? std::fabs(turn ? c->turn : c->speed * 0.28f * 3.6f) : 0.f; }; const float val[4] = { (float)(h.top - 3) * 0.28f, clip("mech_walk", false), clip("mech_run", false), clip("mech_turn_l", true) }, most[4] = { 12, 30, 60, 90 }; const char* nm[4] = { "Height", "Walk", "Run", "Turn" }; const char* fm[4] = { "%.1f m", "%.0f km/h", "%.0f km/h", "%.0f\xC2\xB0/s" };
            for (int i = 0; i < 4; i++) { const float y = 660 + 39.f * i; char b[40]; snprintf(b, sizeof b, fm[i], val[i]); p.text(1, 24, 99, y, kLight, nm[i], 0, true); p.bars(239, y - 8, 157, 15, std::clamp(val[i] / most[i], 0.f, 1.f), 12, 9, kLight); p.text(2, 24, 526, y, kBright, b, 1, true); }
            if (pd) keys = { { "Right stick", "Turn him" }, { "RT", "Spin the guns" }, { "LB RB", "Other mech" }, { "B", "Back" } }; else keys = { { "Drag", "Turn him" }, { "Wheel", "Closer" }, { "Space", "Spin the guns" }, { "Q E", "Other mech" }, { "Esc", "Back" } };
        }
        if (!h.answers.empty()) HgItems();
        // the bar with the keys
        p.tile("panel_deep", p.L, p.B - 72, p.R - p.L, p.B - (p.B - 72), 3, 0, 12); p.box(p.L, p.B - 72, p.R - p.L, 3, IM_COL32(14, 15, 17, 255)); float x = 48; const float ky = p.B - 34;
        for (const auto& k : keys) { const float w = p.wide(2, 21, k.first) + 30; p.box(x, ky - 19, w, 39, IM_COL32(23, 24, 26, 255)); p.box(x + 3, ky - 16, w - 6, 33, IM_COL32(69, 72, 77, 255)); p.box(x + 3, ky - 16, w - 6, 3, IM_COL32(116, 120, 127, 255)); p.text(2, 21, x + 15, ky, IM_COL32(227, 230, 234, 255), k.first); x += w + 12; p.text(1, 24, x, ky, kSteelDim, k.second); x += p.wide(1, 24, k.second) + 42; }
        if (!h.answers.empty()) { p.A = 1; dl->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, IM_COL32(3, 5, 8, 184)); p.nine("panel", 560, 390, 800, 255); p.text(1, 42, 960, 463, IM_COL32(223, 226, 231, 255), h.ask, 0.5f); for (size_t i = 0; i < h.answers.size() && i < h.items.size(); i++) if (h.items[i].id.rfind("a:", 0) == 0) p.button(h.items[i], h.answers[i].first, foc(h.items[i].id), down && foc(h.items[i].id)); }
    }
void App::HgDoorsDraw(ImDrawList* dl) {   // two steel plates that meet in the middle; shut, they carry the loading bar
        HangarApp& h = hg; Pen p(dl, this); const float half = (p.B - p.T) / 2, mid = p.T + half, off = (1 - h.doors.shut) * half * 1.02f;
        p.tile("plate", p.L, p.T - off, p.R - p.L, half); p.tile("hazard", p.L, mid - 78 - off, p.R - p.L, 72, 6); p.box(p.L, mid - 6 - off, p.R - p.L, 6, IM_COL32(12, 13, 14, 255));
        p.tile("plate", p.L, mid + off, p.R - p.L, half); p.tile("hazard", p.L, mid + 6 + off, p.R - p.L, 72, 6); p.box(p.L, mid + off, p.R - p.L, 6, IM_COL32(12, 13, 14, 255));
        if (h.on || h.doors.shut < 1) return; p.box(483, 693, 954, 204, IM_COL32(6, 12, 18, 230)); p.edge(480, 690, 960, 210, kLine); p.text(2, 48, 960, 758, kLight, RegionName(), 0.5f, true); p.bars(543, 812, 834, 24, loadingOn ? std::clamp(loadShown, 0.f, 1.f) : 1, 20, 15, kLight); p.text(0, 27, 960, 866, kLight, loadingOn ? "Loading the map" : "Ready", 0.5f, true);
    }

// ---------------------------------------------------------------- the hall, the mech as steel and as light
struct alignas(16) HangarCB { float vp[16], shadow[16], eye[4], tint[4], cut[4], lampAt[4][4], lampCol[4][4], more[4]; };
bool App::HgReady() {
        HangarApp& h = hg; if (!h.tried) { h.tried = true; h.shaders = true; h.fontTried = h.font[1] != nullptr; }
        if (!h.vs && h.shaders) {
            const std::string src = ReadShader("hangar.hlsl"); std::string err; auto V = [&](const char* e, ComPtr<ID3D11VertexShader>& o) { auto b = CompileRaw(src, e, "vs_5_0", &err); if (!b || FAILED(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &o))) h.shaders = false; }; auto P = [&](const char* e, ComPtr<ID3D11PixelShader>& o) { auto b = CompileRaw(src, e, "ps_5_0", &err); if (!b || FAILED(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &o))) h.shaders = false; };
            V("VS_Hangar", h.vs); V("VS_HangarShadow", h.vsShadow); V("VS_Holo", h.vsHolo); V("VS_Cone", h.vsCone); P("PS_Hangar", h.ps); P("PS_HangarShadow", h.psShadow); P("PS_Holo", h.psHolo); P("PS_HoloDepth", h.psHoloDepth); P("PS_Thumb", h.psThumb); P("PS_Cone", h.psCone); if (!h.shaders) { LogE("The hangar's shaders didn't build: " + err.substr(0, 400)); return false; }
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
        HangarCB cb{}; const HangarCamera& c = h.cam; const double ey = c.at.y + std::sin(h.time * 70) * c.quake * 0.6; XMMATRIX pr = XMMatrixPerspectiveFovLH(XMConvertToRadians(30), (float)h.w / h.h, 1, 900); pr.r[2] = XMVectorAdd(pr.r[2], XMVectorSet((float)c.side * 2, 0, 0, 0));   // (he stands beside the middle: the whole picture moved over)
        const XMMATRIX vp = XMMatrixLookAtLH(XMVectorSet((float)c.at.x, (float)ey, (float)c.at.z, 1), XMVectorSet((float)c.to.x, (float)c.to.y, (float)c.to.z, 1), XMVectorSet(0, 1, 0, 0)) * pr; XMStoreFloat4x4((XMFLOAT4X4*)cb.vp, vp); XMStoreFloat4x4(&hgVP, vp);
        const HangarLamp* L = hangarLamps(); XMStoreFloat4x4((XMFLOAT4X4*)cb.shadow, XMMatrixLookAtLH(XMVectorSet((float)L[0].at.x, (float)L[0].at.y, (float)L[0].at.z, 1), XMVectorSet(0, 12, 0, 1), XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovLH(1.24f, 1, 40, 190));
        cb.eye[0] = (float)c.at.x; cb.eye[1] = (float)ey; cb.eye[2] = (float)c.at.z; cb.eye[3] = h.time; const float any = h.lights.all(), un = 1 - std::clamp((h.body.y + 5) / ((float)h.top + 5), 0.f, 1.f), flash = settings.flashes; cb.cut[1] = std::clamp(flash, 0.f, 1.f); cb.cut[2] = 1.3f; cb.cut[3] = std::max(0.15f, un) * std::min(1.f, (float)c.holo * 1.5f + 0.1f);
        for (int i = 0; i < 4; i++) { cb.lampAt[i][0] = (float)L[i].at.x; cb.lampAt[i][1] = (float)L[i].at.y; cb.lampAt[i][2] = (float)L[i].at.z; cb.lampAt[i][3] = i == 0 ? 1.f : 0.f; for (int k = 0; k < 3; k++) cb.lampCol[i][k] = lin(((L[i].colour >> (16 - 8 * k)) & 255) / 255.f) * L[i].power * h.lights.on[i]; }
        cb.more[0] = 0.16f + any * 1.5f; cb.more[1] = any * 1.5f; cb.more[2] = (float)c.holo * (40 + un * 260) + un * 60; cb.more[3] = 90 + any * 260;
        auto send = [&](float cut, float r = 1, float g = 1, float b = 1, float glow = 0) { cb.cut[0] = cut; cb.tint[0] = r; cb.tint[1] = g; cb.tint[2] = b; cb.tint[3] = glow; ctx->UpdateSubresource(h.cb.Get(), 0, nullptr, &cb, 0, 0); };
        auto hall = [&](bool shadow) { UINT st = sizeof(Vtx), off = 0; static const char* name[HgPics] = { "plate", "floor", "rib", "hazard", "panel_deep", "white" };
            for (const HangarBatch& b : h.hall.batches) { if (shadow && (b.glow || b.pic == HgFloor)) continue; HgPut({ 0, 0, 0 }, b.table ? h.yaw : 0); const HgPic& p = HgPicture(name[b.pic]); ctx->PSSetShaderResources(0, 1, p.lit.GetAddressOf()); float q[3] = { b.tint[0], b.tint[1], b.tint[2] }; if (b.glow >= 1 && b.glow <= 4) for (float& z : q) z = std::pow(std::min(1.f, 0.05f + h.lights.on[b.glow - 1] * 1.5f), 1 / 2.2f); else if (b.glow == 5) { const float e = 0.35f + un * 0.9f; q[0] = std::pow(std::min(1.f, 0.65f * e), 1 / 2.2f); q[1] = std::pow(std::min(1.f, 0.86f * e), 1 / 2.2f); q[2] = std::pow(std::min(1.f, e), 1 / 2.2f); }
                send(1e6f, q[0], q[1], q[2], b.glow ? 1.f : 0.f); ctx->IASetVertexBuffers(0, 1, h.vb.GetAddressOf(), &st, &off); ctx->Draw((UINT)b.count, (UINT)b.first); } };
        auto him = [&](bool steel) { if (!h.pic.ok) return; for (int k = -1; k < 2; k++) { if (k >= 0 && !h.pic.gunOn[k]) continue; const float y = k < 0 ? h.body.y : h.gun[k].y; if (steel ? y <= -4.9f : y >= h.top) continue; send(y, 1, 1, 1, steel ? 0.07f : 0.f); HgDrawObject(k < 0 ? h.pic.at : h.pic.gunAt[k], k < 0 ? h.pic.body : h.pic.gun[k]); } };
        if (any > 0) { D3D11_VIEWPORT sv{ 0, 0, 2048, 2048, 0, 1 }; ctx->RSSetViewports(1, &sv); ctx->ClearDepthStencilView(h.shDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0); ctx->OMSetRenderTargets(0, nullptr, h.shDSV.Get()); ctx->VSSetShader(h.vsShadow.Get(), nullptr, 0); ctx->PSSetShader(h.psShadow.Get(), nullptr, 0); hall(true); him(true); }
        const float bg[4] = { 0.027f, 0.035f, 0.047f, 1 }; ctx->ClearRenderTargetView(h.msRTV.Get(), bg); ctx->ClearDepthStencilView(h.msDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0); ctx->OMSetRenderTargets(1, h.msRTV.GetAddressOf(), h.msDSV.Get()); D3D11_VIEWPORT v{ 0, 0, (float)h.w, (float)h.h, 0, 1 }; ctx->RSSetViewports(1, &v); ctx->PSSetShaderResources(1, 1, h.shSRV.GetAddressOf());
        ctx->VSSetShader(h.vs.Get(), nullptr, 0); ctx->PSSetShader(h.ps.Get(), nullptr, 0); hall(false); him(true);
        // the light above the line: first what is nearest, then the light itself, added
        ctx->VSSetShader(h.vsHolo.Get(), nullptr, 0); ctx->PSSetShader(h.psHoloDepth.Get(), nullptr, 0); ctx->OMSetBlendState(bsNoColor.Get(), nullptr, 0xFFFFFFFF); him(false); ctx->PSSetShader(h.psHolo.Get(), nullptr, 0); ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); him(false);
        send(0); HgPut({ 0, 0, 0 }, h.yaw); ctx->IASetInputLayout(nullptr); ctx->VSSetShader(h.vsCone.Get(), nullptr, 0); ctx->PSSetShader(h.psCone.Get(), nullptr, 0); ctx->Draw(96, 0); ctx->IASetInputLayout(layout.Get());
        ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->PSSetShaderResources(0, 16, none); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ComPtr<ID3D11Texture2D> bb; HR(swap->GetBuffer(0, IID_PPV_ARGS(&bb))); if (h.samples > 1) ctx->ResolveSubresource(bb.Get(), 0, h.msTex.Get(), 0, DXGI_FORMAT_R8G8B8A8_UNORM); else ctx->CopyResource(bb.Get(), h.msTex.Get()); ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr);
    }

// ---------------------------------------------------------------- the quick look: through the menu with a mech of plain boxes
std::string App::HgSelfTest(int& n) {
        const MechBook keepBook = mechBook; const bool titleWas = titleOn; const HangarChoice keepChoice = hg.choice; std::string bad, keepFile; const std::string file = SavesRoot() + "/hangar.txt"; const bool had = vfsRead(file, keepFile); std::error_code ec; fs::remove(fs::u8path(file), ec);
        MeshModel body, gun; MechDef d; MechGun g; demoMech(body, gun, d, g, mechDemo); d.name = "Demo"; d.kind = "Assault"; d.paint[0] = 0x084d1c; d.paint[1] = 0x0b580e; meshModels[body.name] = body; meshModels[gun.name] = gun; modelGpu.erase(body.name); modelGpu.erase(gun.name); mechBook = MechBook{}; mechBook.mechs.push_back(d); MechDef d2 = d; d2.name = "Demo 2"; d2.kind = "Scout"; mechBook.mechs.push_back(d2); mechBook.guns.push_back(g); mechBook.use = d.name;
        const bool fromWas = titleFromEditor; titleFromEditor = true; hg.enabled = true; const float keepFont = ImGui::GetStyle().FontScaleMain; if (!HgOpen()) { hg.enabled = false; mechBook = keepBook; return " it did not open"; }
        auto frames = [&](int k, const char* name) { for (int i = 0; i < k; i++) { titleOld.clear(); HgFontStep(); ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::GetIO().DisplaySize = ImVec2((float)cw, (float)ch); ImGui::GetIO().MousePos = ImVec2(-10, -10); ImGui::NewFrame(); if (hg.on) HgFrame(1 / 30.f); if (!menuOn) OptionsFrame(1 / 30.f); ImGui::Render(); const float black[4] = { 0, 0, 0, 1 }; ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(backRTV.Get(), black); if (hg.on) HgRender(); ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); D3D11_VIEWPORT v{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &v); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); if (i == k - 1 && name) { char p[256]; snprintf(p, sizeof p, "%s/%02d_%s.png", shotDir.c_str(), ++n, name); SaveShot(std::string(p)); Log(p); } swap->Present(0, 0); retired.clear(); } };
        frames(30, "hangar_splash"); HgKey(VK_RETURN, false); frames(10, "hangar_warning"); HgKey(VK_RETURN, false); frames(20, "hangar_doors"); frames(60, "hangar_title"); HgKey(VK_RETURN, false); frames(60, "hangar_main_menu"); if (hg.screen != HgScreen::Main) bad += " no main menu"; HgKey(VK_RETURN, false); frames(24, "hangar_printing"); frames(60, "hangar_sandbox"); if (hg.screen != HgScreen::Sandbox || hg.body.y < hg.top - 0.01 || hg.lights.all() < 1) bad += " he is not printed";
        if (!hg.shaders) bad += " its shaders"; HgDo("g:"); frames(20, nullptr); if (!hg.gunNow[0].empty() || hg.choice.worn(mechBook.mechs[0]).sockets[0].gun.size()) bad += " the mount is not empty"; HgDo("s:5"); frames(2, "hangar_empty_mount"); if (HgPaintNow(0) != 0x7a1717) bad += " the paint"; HgKey('E', false); frames(70, "hangar_other_mech"); if (hg.shown != "Demo 2") bad += " the other mech does not come"; HgBack(); frames(30, nullptr); if (hg.screen != HgScreen::Main || hg.solid) bad += " no way back"; HgDo("options"); frames(20, "hangar_options"); if (!optOn) bad += " no options"; CloseOptions(); frames(2, nullptr); HgDo("quit"); frames(3, "hangar_question"); HgKey(VK_ESCAPE, false); if (!hg.answers.empty()) bad += " the question stays";
        CloseTitle(); hg.enabled = false; hg.choice = keepChoice; hg.masks.clear(); hg.painted.clear(); hg.paintedOrder.clear(); hg.rig = MechRig{}; hg.pic = MechPicture{}; hg.mech = Mech{}; titleFromEditor = fromWas; titleOn = titleWas; mechBook = keepBook; mechDemo = MechClips{}; meshModels.erase(body.name); meshModels.erase(gun.name); modelGpu.erase(body.name); modelGpu.erase(gun.name); ImGui::GetStyle().FontScaleMain = keepFont; fs::remove(fs::u8path(file), ec); if (had) { std::ofstream f(fs::u8path(file), std::ios::binary); f << keepFile; }
        Log("the hangar: " + (bad.empty() ? std::string("title, menu, printing, paint, guns, mechs and the question work") : "FAILED:" + bad)); return bad;
    }
std::string App::HgDeployTest(int& n) {   // from the sandbox into the game: the doors shut, the map loads behind them, they open, and he is started up - with the paint and the guns that were chosen
        const MechBook keepBook = mechBook; const HangarChoice keepChoice = hg.choice; std::string bad, keepFile; const std::string file = SavesRoot() + "/hangar.txt"; const bool had = vfsRead(file, keepFile); std::error_code ec; fs::remove(fs::u8path(file), ec); const bool fromWas = titleFromEditor;
        MeshModel body, gun, cab; MechDef d; MechGun g; demoMech(body, gun, d, g, mechDemo); demoCabin(cab); d.name = "Demo"; d.cockpitModel = cab.name; d.paint[0] = 0x084d1c; d.paint[1] = 0x0b580e; for (const MeshModel* m : { &body, &gun, &cab }) { meshModels[m->name] = *m; modelGpu.erase(m->name); } mechBook = MechBook{}; mechBook.mechs.push_back(d); mechBook.guns.push_back(g); mechBook.use = d.name; mechFor.clear();
        hg.enabled = true; OpenTitle(true); const auto t0 = std::chrono::steady_clock::now(); auto frame = [&](double dt = 1 / 30.0) { FrameBody(dt); swap->Present(0, 0); retired.clear(); }; auto shot = [&](const char* name) { FrameBody(1 / 30.0); char p[256]; snprintf(p, sizeof p, "%s/%02d_%s.png", shotDir.c_str(), ++n, name); SaveShot(std::string(p)); Log(p); swap->Present(0, 0); retired.clear(); };
        if (!hg.on) bad += " the menu did not open"; else {
            HgKey(VK_RETURN, false); HgKey(VK_RETURN, false); for (int i = 0; i < 24; i++) frame(0.05); HgKey(VK_RETURN, false); HgGo(HgScreen::Sandbox); for (int i = 0; i < 34; i++) frame(0.05); HgDo("g:"); HgDo("s:5"); for (int i = 0; i < 15; i++) frame(); HgDo("deploy"); int f = 0; for (; f < 200 && !playMode; f++) frame(); if (!playMode || !hg.deployed) bad += " the game does not start";
            else { bool early = false; shot("hangar_loading"); for (f = 0; f < 4000 && hg.doors.shut > 0.7f && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 150; f++) { frame(); early |= hg.doors.shut > 0.72f && mechBoot > 0.2f; } if (loadingOn || hg.doors.shut > 0.7f) bad += " the doors stay shut"; if (early) bad += " he starts behind the doors"; shot("hangar_doors_open"); for (int i = 0; i < 40 && hg.doors.any(); i++) frame(0.05);
                if (!mechOn || mechBoot < 0 || !CockpitOn()) bad += " he is not started up"; if (mechDef.wear[0] != 0x7a1717 || !mechDef.sockets[0].gun.empty() || mechDef.sockets[1].gun != g.name) bad += " not as he was chosen"; if (mechBoot >= 0) mechBoot = std::max(mechBoot, 4.5f); for (int i = 0; i < 20 && mechBoot >= 0; i++) frame(0.05);   // (its middle was seen in the mech's own test)
                if (mechBoot >= 0) bad += " the start never ends"; shot("hangar_deployed"); }
        }
        hg.enabled = false; if (titleOn) CloseTitle(); if (playMode) StopPlay(); Capture(false); hg.doors = HangarDoors{}; hg.deployed = hg.deploying = false; hg.choice = keepChoice; hg.rig = MechRig{}; hg.pic = MechPicture{}; hg.mech = Mech{}; titleFromEditor = fromWas; mechBook = keepBook; mechDemo = MechClips{}; mechFor.clear(); mechRig = MechRig{}; cabinOk = pilotOk = false; mechCockpit = false; for (const MeshModel* m : { &body, &gun, &cab }) { meshModels.erase(m->name); modelGpu.erase(m->name); } fs::remove(fs::u8path(file), ec); if (had) { std::ofstream o(fs::u8path(file), std::ios::binary); o << keepFile; }
        Log("from the hangar into the game: " + (bad.empty() ? std::string("doors, loading, his paint and guns, and the start: all right") : "FAILED:" + bad)); return bad;
    }
